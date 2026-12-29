/* harness.c -- runs the demo's own code in a hidden window, without playing or showing it.
 *   harness audio                       -> soundtrack, s16le stereo
 *   harness beats                       -> "second beat" of every row
 *   harness frames W H PIC_W t0 t1 ...  -> one bottom-up RGB24 picture per time
 *   harness mask W H PIC_W t0 t1 ...   -> one bottom-up grey picture per time: which pixels belong to a dancer
 *   harness heads W H                   -> f32 pictures of her head, 8 sides in each of 4 dances: where on the resting body (3; hair has y <= 1), light (0: nothing there)
 *   harness bones                       -> f32 position of the 22 tracked bones in every frame of every dance
 *   harness hands                       -> "second centimetres" between the two hands of the intro
 *   harness skin                        -> per dance: longest edge of any skin triangle in cm, and between which rest points
 *   harness hair                        -> f32 position of every hair point as the head sees it, in every frame of every dance
 *   harness shots                       -> "second scene variant" of every cut
 *   harness bench W H PIC_W t0 t1 ...   -> "t ms" per time, GPU included
 *   harness pace W H PIC_W              -> every shot at the size the demo would pick: "second scene width ms"
 *   harness video W H PIC_W t0 count    -> count pictures at 60 fps from t0
 *   harness words                       -> every word as drawn by Windows, 1024x256 grey each: assets/words.png, for the web page
 */
#define WinMain demo_main
#include <windows.h>
#include <stdio.h>
#define MessageBoxA(window, text, title, flags) fprintf(stderr, "FAIL %s\n", text)
#include "../src/main.c"
#undef WinMain
#include <fcntl.h>
#include <io.h>

int main(int argc, char **argv)
{
    int w, h, i, j, video, bench; HWND win; GLuint target; uint8_t *rgb; double t0 = clock_now();
    _setmode(_fileno(stdout), _O_BINARY);
    unpack_assets(); compose();
    fprintf(stderr, "sound %.2f s\n", clock_now() - t0);
    if (!strcmp(argv[1], "audio")) { fwrite(pcm, 4, show_frames, stdout); return 0; }
    if (!strcmp(argv[1], "beats")) { for (i = 0; i < nrows; i++) printf("%.3f %.3f %d %d\n", rows[i].time, row_beat[i], rows[i].pos, rows[i].row); printf("%.3f end\n", show_seconds); return 0; }
    if (!strcmp(argv[1], "bones")) {    /* f32: position of every tracked bone in every pose frame */
        int b; unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        for (i = 0; i < pose_frames; i++) for (b = 0; b < TRACKED; b++) {
            float (*m)[4] = pose + (size_t)i * STRIDE + b * 3, q[3]; int k;
            for (k = 0; k < 3; k++) q[k] = m[k][0] * joint[b].x + m[k][1] * joint[b].y + m[k][2] * joint[b].z + m[k][3];
            fwrite(q, 4, 3, stdout);
        }
        return 0;
    }
    if (!strcmp(argv[1], "hands")) {    /* the intro: room between the skins of the two hands, in cm, 10 times a second */
        int f, v, b, k; unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        for (f = 0; f < clip_frames[HANDS]; f += 3) {
            float gap[2] = { 1e9f, -1e9f };
            for (v = 0; v < lod[0].vertices; v++) {
                const Vertex *a = &vertices[v]; float x = 0;
                if (fabsf(a->pos.x) < .56f) continue;
                for (k = 0; k < 4; k++) { float *m = pose[(size_t)(clip_first[HANDS] + f) * STRIDE + a->bone[k] * 3]; b = a->weight[k]; x += b / 255.f * (m[0] * a->pos.x + m[1] * a->pos.y + m[2] * a->pos.z + m[3]); }
                if (a->pos.x > 0) { if (x < gap[0]) gap[0] = x; } else if (x > gap[1]) gap[1] = x;
            }
            printf("%.1f %.1f\n", f / (float)FPS, (gap[0] - gap[1]) * 100);
        }
        return 0;
    }
    if (!strcmp(argv[1], "skin")) {     /* skin that should have been apart shows as long, thin triangles */
        int c, f, v, k, r; V3 *at = malloc(sizeof *at * 60000);
        unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        for (c = 0; c < HANDS; c++) {
            float worst = 0; V3 p = { 0 }, q = p;
            for (f = 0; f < clip_frames[c]; f += 5) {
                for (v = 0; v < lod[0].vertices; v++) {
                    const Vertex *a = &vertices[v]; float o[3] = { 0 };
                    for (k = 0; k < 4; k++) for (r = 0; r < 3; r++) { float *m = pose[(size_t)(clip_first[c] + f) * STRIDE + a->bone[k] * 3 + r]; o[r] += a->weight[k] / 255.f * (m[0] * a->pos.x + m[1] * a->pos.y + m[2] * a->pos.z + m[3]); }
                    at[v] = (V3){ o[0], o[1], o[2] };
                }
                for (v = 0; v < lod[0].indices; v++) {
                    int i = indices[v], j = indices[v % 3 == 2 ? v - 2 : v + 1]; V3 d = sub(at[i], at[j]); float l = sqrtf(dot(d, d));
                    if (l > worst) { worst = l; p = vertices[i].pos; q = vertices[j].pos; }
                }
            }
            printf("%d %.1f  %.2f %.2f %.2f  %.2f %.2f %.2f\n", c, worst * 100, p.x, p.y, p.z, q.x, q.y, q.z);
        }
        return 0;
    }
    if (!strcmp(argv[1], "hair")) {
        unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        for (i = 0; i < pose_frames; i++) for (j = 0; j < GUIDES * NODES; j++) {
            float (*m)[4] = pose + (size_t)i * STRIDE + 5 * 3, *p = pose[(size_t)i * STRIDE + BONES * 3 + j], q[3]; int k;
            for (k = 0; k < 3; k++) q[k] = m[0][k] * (p[0] - m[0][3]) + m[1][k] * (p[1] - m[1][3]) + m[2][k] * (p[2] - m[2][3]);
            fwrite(q, 4, 3, stdout);
        }
        return 0;
    }
    if (!strcmp(argv[1], "shots")) {    /* every cut: when, which scene, which variant */
        float t, last = -1;
        pic_w = pic_h = screen_w = screen_h = 1;
        unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        for (t = 0; t < show_seconds; t += .02f) { const Shot *s = direct(t); if (u.shot[1] != last) printf("%.2f %s %d\n", t, scenes[s->scene].file, s->variant); last = u.shot[1]; }
        printf("%.2f end 0\n", show_seconds);
        return 0;
    }
    if (!strcmp(argv[1], "words")) {
        static uint8_t all[31 * 256 * 1024];
        win = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, 64, 64, 0, 0, 0, 0);
        unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        init_gl(GetDC(win), 64, 64);
        glPixelStorei(GL_PACK_ALIGNMENT, 1); glActiveTexture(GL_TEXTURE0 + T_TEXT);
        glGetTexImage(GL_TEXTURE_2D_ARRAY, 0, GL_RED, GL_UNSIGNED_BYTE, all);
        fwrite(all, 1, sizeof all, stdout);
        return 0;
    }
    if (!strcmp(argv[1], "heads")) {
        static const int dances[] = { STEP, CHARLESTON2, WHIRL, TWIST };
        static const V3 sides[] = { { 0, .9f, .75f }, { .8f, .55f, .25f }, { 0, .25f, .95f }, { .95f, .2f, 0 }, { 0, 1.2f, .15f }, { 0, .7f, -.7f }, { -.55f, .7f, .55f }, { -.6f, .5f, -.6f } };
        M3 head[4]; V3 at[4]; float *rest, *normal; int k;
        w = atoi(argv[2]); h = atoi(argv[3]); rest = malloc(w * h * 16); normal = malloc(w * h * 16);
        unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
        for (i = 0; i < 4; i++) {
            float (*m)[4] = pose + (size_t)(clip_first[dances[i]] + 20) * STRIDE + 5 * 3;
            for (k = 0; k < 3; k++) { memcpy(&head[i].x + k, m[k], 12); (&at[i].x)[k] = m[k][3]; }
        }
        win = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, w, h, 0, 0, 0, 0);
        init_gl(GetDC(win), w, h); set_picture(w, M_ADD);
        for (i = 0; i < 4; i++) for (j = 0; j < 8; j++) {
            V3 centre = add(at[i], turn(&head[i], skull)), out = turn(&head[i], unit(sides[j])), eye = add(centre, mul(out, 1.1f)), ahead = mul(out, -1);
            V3 right = unit(cross(ahead, fabsf(ahead.y) > .95f ? v3(0, 0, -1) : v3(0, 1, 0))), up = cross(right, ahead); float high = .2f, wide = high * w / h, zero[4] = { 0 };
            for (k = 0; k < 3; k++) {
                u.view[k * 4] = (&right.x)[k] / wide; u.view[k * 4 + 1] = (&up.x)[k] / high; u.view[k * 4 + 2] = (&ahead.x)[k] * 1.01f; u.view[k * 4 + 3] = (&ahead.x)[k];
                u.eye[k] = (&eye.x)[k];
            }
            u.view[12] = -dot(right, eye) / wide; u.view[13] = -dot(up, eye) / high; u.view[14] = -dot(ahead, eye) * 1.01f - .1f; u.view[15] = -dot(ahead, eye);
            u.dance[0] = 20; u.dance[1] = dances[i];
            glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u, &u); glViewport(0, 0, w, h);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE_MS]);
            for (k = 0; k < 3; k++) glClearBufferfv(GL_COLOR, k, zero);
            glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST);
            glUseProgram(figure_prog[TRAILS]); draw_dancers(0, 1, 0);       /* the plain dancer */
            resolve(F_FIGURE_MS, F_FIGURE, 3);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE]);
            glReadBuffer(GL_COLOR_ATTACHMENT0 + T_REST); glReadPixels(0, 0, w, h, GL_RGBA, GL_FLOAT, rest);
            glReadBuffer(GL_COLOR_ATTACHMENT0 + T_NORMAL); glReadPixels(0, 0, w, h, GL_RGBA, GL_FLOAT, normal);
            for (k = 0; k < w * h; k++) { float *n = normal + k * 4; rest[k * 4 + 3] = n[3] > 0 ? .3f + .7f * fabsf(dot(v3(n[0], n[1], n[2]), out)) : 0; }
            fwrite(rest, 16, w * h, stdout);
        }
        return 0;
    }
    video = !strcmp(argv[1], "video"); bench = !strcmp(argv[1], "bench"); w = atoi(argv[2]); h = atoi(argv[3]);
    t0 = clock_now();
    unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
    fprintf(stderr, "body %.2f s, %d pose frames, %d vertices\n", clock_now() - t0, pose_frames, vertex_count); t0 = clock_now();
    win = CreateWindowExA(0, "STATIC", "", WS_POPUP, 0, 0, w, h, 0, 0, 0, 0);
    init_gl(GetDC(win), w, h);
    fprintf(stderr, "gl %.2f s\n", clock_now() - t0);
    set_picture(atoi(argv[4]), M_ADD);

    glGenTextures(1, &target);          /* a hidden window has no readable pixels: draw into a texture */
    glActiveTexture(GL_TEXTURE0 + 9); glBindTexture(GL_TEXTURE_2D, target);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0);
    glGenFramebuffers(1, &out_fbo); glBindFramebuffer(GL_FRAMEBUFFER, out_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, target, 0);
    rgb = malloc(w * h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    if (!strcmp(argv[1], "pace")) {
        float t, last = -1;
        calibrate(0); fprintf(stderr, "calibrate %.2f s\n", clock_now() - t0);
        for (t = .3f; t < show_seconds - .5f; t += .1f) {
            const Shot *s = direct(t); double best = 1e9;
            if (u.shot[1] == last) continue;
            last = u.shot[1];
            set_picture(width_for(s - shots, 11.5f), scenes[s->scene].mode);
            for (j = 0; j < 4; j++) { double b; glFinish(); b = clock_now(); render(t + .3f + j / 60.f); glFinish(); b = clock_now() - b; if (b < best) best = b; }
            printf("%.1f %s %d %.1f\n", t, scenes[s->scene].file, pic_w, best * 1000);
        }
        return 0;
    }
    for (i = 5; i < argc || (video && i - 5 < atoi(argv[6])); i++) {
        float t = video ? (float)atof(argv[5]) + (i - 5) / 60.f : (float)atof(argv[i]);
        render(t);
        if (bench) {
            double best = 1e9;
            for (j = 0; j < 6; j++) { double b; glFinish(); b = clock_now(); render(t + j / 60.f); glFinish(); b = clock_now() - b; if (b < best) best = b; }
            printf("%.2f %s %.1f\n", t, scenes[direct(t)->scene].file, best * 1000);
            continue;
        }
        if (!strcmp(argv[1], "mask")) {
            glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE]); glReadBuffer(GL_COLOR_ATTACHMENT0);
            glReadPixels(0, 0, pic_w, pic_h, GL_ALPHA, GL_UNSIGNED_BYTE, rgb);
            fwrite(rgb, pic_w, pic_h, stdout);
            continue;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, out_fbo);
        glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, rgb);
        fwrite(rgb, w * h, 3, stdout);
    }
    if (glGetError()) fprintf(stderr, "GL error\n");
    return 0;
}
