/* demo-512KB: "State of the Art" (Spaceballs, Amiga, 1992) danced again on a modern GPU, in one exe of at most 512 KB.
 * The two original modules are inside and are played by mod.h; everything on screen is drawn by the shaders.
 * Escape quits, otherwise it loops.
 */
#include <windows.h>
#include <mmsystem.h>
#include <compressapi.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>
#include <stdio.h>
#include "mod.h"
#include "body.h"
#include "show.h"

#define NAME "State of the Art 512K"
#define MAIN_AT 25.f                    /* second where the main tune starts */
#define END_HOLD 6.f                    /* seconds the credits stay after it */
#define MAX_SECONDS 245

/* ---- OpenGL entry points that opengl32.dll does not export ---- */
#define GL_FUNCS(X) \
    X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) \
    X(PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
    X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
    X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, glUseProgram) X(PFNGLUNIFORM1IPROC, glUniform1i) \
    X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
    X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) \
    X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
    X(PFNGLDRAWBUFFERSPROC, glDrawBuffers) X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
    X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData) \
    X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase) \
    X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) X(PFNGLVERTEXATTRIBIPOINTERPROC, glVertexAttribIPointer) \
    X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) X(PFNGLBLENDEQUATIONPROC, glBlendEquation) \
    X(PFNGLDRAWELEMENTSINSTANCEDBASEVERTEXPROC, glDrawElementsInstancedBaseVertex) X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced) \
    X(PFNGLTEXIMAGE3DPROC, glTexImage3D) X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D) X(PFNGLCLEARBUFFERFVPROC, glClearBufferfv) \
    X(PFNGLGENQUERIESPROC, glGenQueries) X(PFNGLBEGINQUERYPROC, glBeginQuery) X(PFNGLENDQUERYPROC, glEndQuery) \
    X(PFNGLGETQUERYOBJECTIVPROC, glGetQueryObjectiv) X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v) \
    X(PFNWGLSWAPINTERVALEXTPROC, wglSwapIntervalEXT)
#define DECLARE(type, name) static type name;
#define LOAD(type, name) name = (type)(void *)wglGetProcAddress(#name);
GL_FUNCS(DECLARE)

static void fail(const char *why) { MessageBoxA(0, why, NAME, MB_ICONERROR); ExitProcess(1); }

/* ---- assets ---- */
extern const uint8_t packed[], packed_end[];
__asm__(".section .rdata,\"dr\"\n.globl packed\n.globl packed_end\npacked:\n.incbin \"" DATA_BIN "\"\npacked_end:\n.byte 0\n.text\n");
static uint8_t *assets;

static uint8_t *asset(const char *name)
{
    uint8_t *e = assets + 4; int n = *(int *)assets;
    for (; n--; e += 32) if (!strcmp((char *)e, name)) return assets + *(int *)(e + 24);
    fail(name);
    return 0;
}

static void unpack_assets(void)
{
    DECOMPRESSOR_HANDLE h; SIZE_T size = *(const uint32_t *)packed;
    assets = malloc(size);
    if (!CreateDecompressor(COMPRESS_ALGORITHM_LZMS, 0, &h) ||
        !Decompress(h, (void *)(packed + 4), packed_end - packed - 4, assets, size, &size)) fail("Windows could not unpack the data");
    CloseDecompressor(h);
}

/* ---- sound: the loader tune, four hits for the title, the main tune ---- */
static int16_t pcm[MAX_SECONDS * SR][2];
static float mix[MAX_SECONDS * SR][2], loudness[MAX_SECONDS * 100];
static Row rows[MAX_ROWS]; static float row_beat[MAX_ROWS]; static int nrows;
static float show_seconds; static int show_frames;

static uint8_t *module(const char *name)
{
    uint8_t *mod = asset(name); int i, patterns = 0, end;
    for (i = 952; i < 1080; i++) if (mod[i] >= patterns) patterns = mod[i] + 1;
    end = i = 1084 + patterns * 1024;
    for (int s = 0; s < 31; s++) end += 2 * be16(mod + 20 + s * 30 + 22);
    for (i++; i < end; i++) mod[i] += mod[i - 1];       /* the packer stored differences */
    return mod;
}

static void boom(int at, float gain)
{
    double phase = 0, air = 0; int i;
    for (i = 0; i < SR * 3 / 2; i++) {
        double t = (double)i / SR, tone, noise = rand() / (double)RAND_MAX * 2 - 1;
        phase += 2 * M_PI * (38 + 150 * exp(-t * 16)) / SR;
        air += (noise - air) * (.03 + .5 * exp(-t * 30));
        tone = tanh(sin(phase) * 2.2) * exp(-t * 3.4) + air * (.9 * exp(-t * 22) + .22 * exp(-t * 4));
        mix[at + i][0] += (float)(tone * gain * (1 + .15 * sin(t * 9)));
        mix[at + i][1] += (float)(tone * gain * (1 - .15 * sin(t * 9)));
    }
}

static void compose(void)
{
    static Row intro[MAX_ROWS]; int i, n, start = (int)(MAIN_AT * SR); float beat = 0, slow = 0;
    memset(mix, 0, sizeof mix);
    mod_render(module("state_loader.mod"), mix, start, intro, &n);
    n = mod_render(module("condom_corruption.mod"), mix + start, MAX_SECONDS * SR - start - (int)(END_HOLD * SR), rows, &nrows);
    show_seconds = MAIN_AT + (float)n / SR + END_HOLD; show_frames = (int)(show_seconds * SR);
    for (i = 0; i < nrows; i++) {       /* beats, by the duration of each row against the tempo around it */
        float next = i + 1 < nrows ? rows[i + 1].time : (float)n / SR;
        row_beat[i] = beat;
        beat += (next - rows[i].time) * (rows[i].pos == 42 ? 144 : rows[i].pos == 43 ? 156 : 133) / 60;
        rows[i].time += MAIN_AT;
    }
    for (i = 0; i < 4; i++) { boom((int)((MAIN_AT - 5.6f + 1.4f * i) * SR), 1.5f); boom((int)((MAIN_AT - 5.8f + 1.4f * i) * SR), .25f); }
    boom((int)((show_seconds - END_HOLD) * SR), .9f);
    for (i = 0; i < show_frames; i++) { /* the Amiga pans hard left and right: tame it a little for headphones, soft-clip */
        float l = mix[i][0], r = mix[i][1], a = (l * .8f + r * .2f) * .62f, b = (r * .8f + l * .2f) * .62f;
        pcm[i][0] = (int16_t)(32000 * tanhf(a)); pcm[i][1] = (int16_t)(32000 * tanhf(b));
        slow += (fabsf(a + b) - slow) * .003f;
        loudness[i / 441] = slow;
    }
}

/* beats since the main tune started; before it, seconds to go (negative) */
static float beat_at(float t)
{
    int lo = 0, hi = nrows - 1;
    if (t < MAIN_AT) return t - MAIN_AT;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (rows[m].time <= t) lo = m; else hi = m - 1; }
    if (lo + 1 < nrows) return row_beat[lo] + (row_beat[lo + 1] - row_beat[lo]) * (t - rows[lo].time) / (rows[lo + 1].time - rows[lo].time);
    return row_beat[lo] + (t - rows[lo].time) / BEAT;
}

/* ---- graphics ---- */
enum { T_NORMAL, T_REST, T_TINT, T_BLEND, T_HDR, T_TEXT, TEXTURES };        /* also their binding points */
enum { F_FIGURE_MS, F_FIGURE, F_BLEND_MS, F_BLEND, F_HDR, FBOS };
enum { MS_DEPTH = T_HDR, MS_BUFFERS, SAMPLES = 4 };
static GLuint tex[TEXTURES], fbo[FBOS], ms_buffer[MS_BUFFERS], uniform_buffer, out_fbo; /* out_fbo 0 = the window */
static GLuint figure_prog[SCENES], blend_prog[SCENES], scene_prog[SCENES], post_prog;
static int screen_w, screen_h, pic_w, pic_h;
enum { SHOTS = sizeof shots / sizeof *shots };
static float cost[SHOTS];               /* measured milliseconds per million pixels */

static struct {                         /* the same block as in common.glsl */
    float view[16], eye[4], right[4], up[4], ahead[4], size[4], time[4], sound[4], shot[4], hips[4], dance[4];
    int clips[16][4];
} u;

/* A scene file has parts, each after a line "//@name". */
static char *part(const char *file, const char *name)
{
    char key[32], *text = (char *)asset(file), *end, *copy;
    sprintf(key, "//@%s\n", name);
    if (!(text = strstr(text, key))) fail(file);
    text += strlen(key); end = strstr(text, "//@");
    if (!end) end = text + strlen(text);
    copy = calloc(end - text + 1, 1);
    return memcpy(copy, text, end - text);
}

static GLuint compile(GLenum type, const char *name, const char *a, const char *b, const char *c)
{
    static char log[4096]; const char *src[] = { (char *)asset("common.glsl"), a, b, c };
    GLuint s = glCreateShader(type); GLint ok; int used = sprintf(log, "%s: ", name);
    glShaderSource(s, 4, src, 0); glCompileShader(s); glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) { glGetShaderInfoLog(s, sizeof log - used, 0, log + used); fail(log); }
    return s;
}

static GLuint link(const char *name, GLuint vert, GLuint frag)
{
    static char log[4096]; GLuint p = glCreateProgram(); GLint ok; int used = sprintf(log, "%s: ", name);
    glAttachShader(p, vert); glAttachShader(p, frag); glLinkProgram(p); glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { glGetProgramInfoLog(p, sizeof log - used, 0, log + used); fail(log); }
    return p;
}

static void progress(HDC dc, float done)
{
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDisable(GL_SCISSOR_TEST); glClearColor(0, 0, 0, 0); glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_SCISSOR_TEST); glScissor(screen_w * 3 / 8, screen_h / 2, (int)(screen_w / 4 * done), 3);
    glClearColor(.35f, .22f, .6f, 0); glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_SCISSOR_TEST); glClearColor(0, 0, 0, 0);
    if (dc) SwapBuffers(dc);
}

static void build_programs(HDC dc)
{
    const char *F = "figure.glsl", *head = part(F, "head"), *tail = part(F, "tail"), *look = part(F, "look"); int i;
    GLuint screen = compile(GL_VERTEX_SHADER, "screen", part(F, "screen"), "", ""), solid = compile(GL_FRAGMENT_SHADER, "solid", part(F, "solid"), "", "");
    post_prog = link("post", screen, compile(GL_FRAGMENT_SHADER, "post", part("post.glsl", "scene"), "", ""));
    for (i = 0; i < SCENES; i++) {
        const char *f = scenes[i].file;
        scene_prog[i] = link(f, screen, compile(GL_FRAGMENT_SHADER, f, look, part(f, "scene"), ""));
        if (scenes[i].figs) figure_prog[i] = link(f, compile(GL_VERTEX_SHADER, f, head, part(f, "figure"), tail), solid);
        if (scenes[i].kind) blend_prog[i] = link(f, compile(GL_VERTEX_SHADER, f, head, part(f, "blend"), scenes[i].kind == B_BOXES ? "" : tail),
                                                 compile(GL_FRAGMENT_SHADER, f, part(f, "light"), "", ""));
        progress(dc, .1f + .5f * (i + 1) / SCENES);
    }
}

/* GDI draws every word once, as large as fits, into its own 1024x256 layer. The order is the number used in the shaders. */
static void make_text(HDC screen)
{
    static const char *const words[] = {
        "HIGH", "DULL", "FUNNY", "REAL", "VERY", "LOTSA", "COOL", "VOTE!",                              /* 0  first line */
        "CLASS", "RIPPED", "NICE", "RAPID", "UGLY", "KRAZY", "FUNK", "RAP",                             /* 8  second */
        "GFX", "CODE", "MUSIC", "VOTE!",                                                                /* 16 third */
        "*STATE", "*OF", "*THE", "*ART",                                                                /* 20 title */
        "-SPACEBALLS  1992", "-LONE STARR   MAJOR ASSHOLE   TMB DESIGNS", "-MUSIC   TRAVOLTA   VINNIE",  /* 24 credits */
        "-DANCED AGAIN IN 512 KB", "-MOTION  CMU MOCAP     BODY  MAKEHUMAN", "*SIMPLY", "*STATE OF THE ART" /* 27 */
    };
    enum { W = 1024, H = 256, N = sizeof words / sizeof *words };
    static BITMAPINFOHEADER bih = { sizeof bih, W, -H, 1, 32, 0, 0, 0, 0, 0, 0 };
    static uint8_t grey[W * H];
    uint8_t *pixels; HDC dc = CreateCompatibleDC(screen); int i, k;
    HBITMAP bmp = CreateDIBSection(dc, (BITMAPINFO *)&bih, 0, (void **)&pixels, 0, 0);
    SelectObject(dc, bmp); SetTextColor(dc, 0xFFFFFF); SetBkMode(dc, TRANSPARENT); SetTextAlign(dc, TA_CENTER | TA_BASELINE);
    glGenTextures(1, &tex[T_TEXT]); glActiveTexture(GL_TEXTURE0 + T_TEXT); glBindTexture(GL_TEXTURE_2D_ARRAY, tex[T_TEXT]);
    glTexImage3D(GL_TEXTURE_2D_ARRAY, 0, GL_R8, W, H, N, 0, GL_RED, GL_UNSIGNED_BYTE, 0);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    for (i = 0; i < N; i++) {
        const char *s = words[i]; int title = *s == '*', small = *s == '-', h = title ? 300 : small ? 66 : 196; SIZE ext; HGDIOBJ old;
        s += title || small;
        for (old = 0; ; h -= 4) {
            HGDIOBJ font = CreateFontA(-h, 0, 0, 0, title ? 400 : small ? 700 : 900, 0, 0, 0, 0, 0, 0, ANTIALIASED_QUALITY, 0, title ? "Impact" : small ? "Bahnschrift" : "Segoe UI Black");
            HGDIOBJ previous = SelectObject(dc, font);
            if (old) DeleteObject(previous); else old = previous;
            GetTextExtentPoint32A(dc, s, (int)strlen(s), &ext);
            if (ext.cx < W - 8) break;
        }
        memset(pixels, 0, W * H * 4);
        TextOutA(dc, W / 2, H / 2 + (int)(h * (title ? .395f : .355f)), s, (int)strlen(s));
        GdiFlush();
        DeleteObject(SelectObject(dc, old));
        for (k = 0; k < W * H; k++) grey[k] = pixels[k * 4];
        glTexSubImage3D(GL_TEXTURE_2D_ARRAY, 0, 0, 0, i, W, H, 1, GL_RED, GL_UNSIGNED_BYTE, grey);
    }
    glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    DeleteDC(dc); DeleteObject(bmp);
}

/* Internal picture size; the post pass scales it to the screen. Light adds up well enough in 11 bits, at half the cost;
   ink that is multiplied many times needs 16. */
static void set_picture(int w, int mode)
{
    static int ink = -1; const GLenum light = GL_R11F_G11F_B10F;
    const GLenum format[] = { GL_RGBA16F, GL_RGBA16F, GL_RGBA8, mode == M_MULTIPLY ? GL_RGBA16F : light, light }; int i;
    if (w > screen_w) w = screen_w;
    if (w == pic_w && ink == (mode == M_MULTIPLY)) return;
    ink = mode == M_MULTIPLY;
    pic_w = w; pic_h = (int)((float)w * screen_h / screen_w + .5f);
    for (i = 0; i <= T_HDR; i++) {
        glActiveTexture(GL_TEXTURE0 + i); glBindTexture(GL_TEXTURE_2D, tex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, format[i], pic_w, pic_h, 0, GL_RGBA, GL_FLOAT, 0);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindRenderbuffer(GL_RENDERBUFFER, ms_buffer[i]);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, SAMPLES, i == MS_DEPTH ? GL_DEPTH_COMPONENT24 : format[i], pic_w, pic_h);
    }
}

static void make_targets(void)
{
    static const GLenum three[] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 }; int i;
    glGenTextures(T_TEXT, tex); glGenFramebuffers(FBOS, fbo); glGenRenderbuffers(MS_BUFFERS, ms_buffer);
    set_picture(screen_w / 2, M_ADD);
    for (i = 0; i < T_TEXT; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, i < T_BLEND ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    for (i = 0; i < 3; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE_MS]);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, three[i], GL_RENDERBUFFER, ms_buffer[i]);
        glDrawBuffers(3, three);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, three[i], GL_TEXTURE_2D, tex[i], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE_MS]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, ms_buffer[MS_DEPTH]);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_BLEND_MS]);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, ms_buffer[T_BLEND]);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_BLEND]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[T_BLEND], 0);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_HDR]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[T_HDR], 0);
}

static void upload_body(void)
{
    GLuint b[3], array; int i;
    glGenVertexArrays(1, &array); glBindVertexArray(array);
    glGenBuffers(3, b); glGenBuffers(1, &uniform_buffer);
    glBindBuffer(GL_ARRAY_BUFFER, b[0]); glBufferData(GL_ARRAY_BUFFER, vertex_count * sizeof(Vertex), vertices, GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, b[1]); glBufferData(GL_ELEMENT_ARRAY_BUFFER, index_count * 2, indices, GL_STATIC_DRAW);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, b[2]);
    glBufferData(GL_SHADER_STORAGE_BUFFER, (GLsizeiptr)pose_frames * STRIDE * 16, pose, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, 0, sizeof(Vertex), (void *)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, 0, sizeof(Vertex), (void *)12);
    glVertexAttribIPointer(2, 4, GL_UNSIGNED_BYTE, sizeof(Vertex), (void *)24);
    glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, 1, sizeof(Vertex), (void *)28);
    for (i = 0; i < 4; i++) glEnableVertexAttribArray(i);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, uniform_buffer);
    glBufferData(GL_UNIFORM_BUFFER, sizeof u, 0, GL_DYNAMIC_DRAW);
    for (i = 0; i < CLIPS; i++) { u.clips[i][0] = clip_first[i]; u.clips[i][1] = clip_frames[i]; u.clips[i][2] = clip_beats[i]; }
    free(pose);
}

static void init_gl(HDC dc, int w, int h)
{
    static PIXELFORMATDESCRIPTOR pfd = { sizeof pfd, 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER, PFD_TYPE_RGBA, 32,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    SetPixelFormat(dc, ChoosePixelFormat(dc, &pfd), &pfd);
    wglMakeCurrent(dc, wglCreateContext(dc));
    GL_FUNCS(LOAD)
    if (!glBindBufferBase || !glDrawElementsInstancedBaseVertex) fail("This demo needs OpenGL 4.3");
    screen_w = w; screen_h = h;
    progress(dc, .05f);
    build_programs(dc);
    make_text(dc); make_targets(); upload_body();
    glEnable(GL_PROGRAM_POINT_SIZE); glEnable(0x8861 /* GL_POINT_SPRITE */);
}

static float wave(float x) { return sinf(x * 6.2831853f); }

/* Fills the uniform block for second t of the show and returns the shot on screen. */
static const Shot *direct(float t)
{
    float beat = beat_at(t), next, in_beats, in_seconds, pulse, frame, a, dist, f, near_ = .05f, far_ = 80, aspect = (float)screen_w / screen_h, kick;
    int n = SHOTS - 1, i, c; const Shot *s; const View *v; V3 target, eye, right, up, ahead, h0;
    while (n && shots[n].beat > beat) n--;
    s = &shots[n]; v = &views[s->view];
    next = n + 1 < SHOTS ? shots[n + 1].beat : beat_at(show_seconds);
    in_beats = beat - s->beat;
    if (beat < 0) { in_seconds = in_beats; in_beats /= .48f; } else in_seconds = in_beats * BEAT;   /* the loader runs at 125 BPM */
    pulse = beat < 0 ? t / .48f : beat - (beat >= OFFBEAT ? .5f : 0);       /* whole numbers are where the foot taps */
    c = s->clip;
    frame = c == HANDS ? in_seconds * FPS : pulse * clip_frames[c] / clip_beats[c];     /* the dance goes on through the cuts */
    f = fmodf(frame, clip_frames[c]); i = (int)f; f -= i;
    h0 = add(mul(hips_path[clip_first[c] + i], 1 - f), mul(hips_path[clip_first[c] + i + 1], f));

    kick = expf(-4.5f * (pulse - floorf(pulse)));
    a = (v->yaw + v->spin * in_seconds) * .0174533f; dist = v->dist + v->dolly * in_seconds;
    target = v3(h0.x, v->target, h0.z);
    if (v->target < 1.4f) target.y += (h0.y - .82f) * .6f;            /* follow jumps and floor work */
    eye = add(v3(h0.x, v->height + .03f * wave(t * .13f), h0.z), v3(sinf(a) * dist, 0, cosf(a) * dist));
    ahead = unit(sub(target, eye)); right = unit(cross(ahead, v3(.012f * wave(t * .11f), 1, 0))); up = cross(right, ahead);
    f = v->fov * (1 - .02f * kick);
    for (i = 0; i < 3; i++) {
        float x = (&right.x)[i] / (f * aspect), y = (&up.x)[i] / f, w = (&ahead.x)[i];
        u.view[i * 4] = x; u.view[i * 4 + 1] = y; u.view[i * 4 + 2] = w * (far_ + near_) / (far_ - near_); u.view[i * 4 + 3] = w;
        u.eye[i] = (&eye.x)[i]; u.right[i] = (&right.x)[i] * f * aspect; u.up[i] = (&up.x)[i] * f; u.ahead[i] = w;
        u.hips[i] = (&h0.x)[i];
    }
    u.view[12] = -dot(right, eye) / (f * aspect); u.view[13] = -dot(up, eye) / f; u.view[15] = -dot(ahead, eye);
    u.view[14] = u.view[15] * (far_ + near_) / (far_ - near_) - 2 * far_ * near_ / (far_ - near_);
    u.size[0] = pic_w; u.size[1] = pic_h; u.size[2] = aspect; u.size[3] = f;
    u.time[0] = in_seconds; u.time[1] = pulse; u.time[2] = in_beats; u.time[3] = t;
    i = (int)(t * 100); u.sound[0] = kick; u.sound[1] = loudness[i < MAX_SECONDS * 100 ? i : 0]; u.sound[2] = expf(-in_seconds * 9); u.sound[3] = show_seconds - t;
    u.shot[0] = s->variant; u.shot[1] = n; u.shot[2] = (beat - s->beat) / (next - s->beat); u.shot[3] = next - beat;
    u.dance[0] = frame; u.dance[1] = c; u.dance[2] = pulse;
    return s;
}

static void draw_dancers(int l, int n, int echo)        /* echoes never show the inside of the body and need less hair */
{
    const Range *r[] = { &lod[l], &hair[l] }; int i;
    for (i = 0; i < 2; i++) {
        glUniform1i(0, i);              /* "part" in figure.glsl: body or hair */
        if (echo && !i) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
        glDrawElementsInstancedBaseVertex(GL_TRIANGLES, echo && i ? r[i]->indices / STRANDS * ECHO_STRANDS : r[i]->indices, GL_UNSIGNED_SHORT, (void *)(size_t)(r[i]->first_index * 2), n, r[i]->first_vertex);
    }
}

static void resolve(int from, int to, int attachments)
{
    int i;
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo[from]); glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo[to]);
    for (i = 0; i < attachments; i++) {
        glReadBuffer(GL_COLOR_ATTACHMENT0 + i); glDrawBuffer(GL_COLOR_ATTACHMENT0 + i);
        glBlitFramebuffer(0, 0, pic_w, pic_h, 0, 0, pic_w, pic_h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
}

static void render(float t)
{
    static const float zero[4], one[] = { 1, 1, 1, 1 }; int i, n = direct(t)->scene; const Scene *s = &scenes[n];
    set_picture(pic_w, s->mode);
    glBindBuffer(GL_UNIFORM_BUFFER, uniform_buffer); glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof u, &u);
    glViewport(0, 0, pic_w, pic_h);
    if (s->figs) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_FIGURE_MS]);
        for (i = 0; i < 3; i++) glClearBufferfv(GL_COLOR, i, zero);
        glClear(GL_DEPTH_BUFFER_BIT); glEnable(GL_DEPTH_TEST);
        glEnable(GL_CLIP_DISTANCE0); glEnable(GL_CLIP_DISTANCE0 + 1);
        glUseProgram(figure_prog[n]);
        draw_dancers(s->lod, s->figs, 0);
        glDisable(GL_CLIP_DISTANCE0); glDisable(GL_CLIP_DISTANCE0 + 1); glDisable(GL_DEPTH_TEST);
        resolve(F_FIGURE_MS, F_FIGURE, 3);
    }
    if (s->kind) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_BLEND_MS]);
        glClearBufferfv(GL_COLOR, 0, s->clear ? one : zero);
        glEnable(GL_BLEND); glBlendEquation(s->mode == M_MAX ? GL_MAX : GL_FUNC_ADD);
        glBlendFunc(s->mode == M_MULTIPLY ? GL_DST_COLOR : GL_ONE, s->mode == M_MULTIPLY ? GL_ZERO : GL_ONE);
        glUseProgram(blend_prog[n]);
        if (s->kind == B_BODY) draw_dancers(s->lod, s->blends, 1);
        else if (s->kind == B_BOXES) glDrawArraysInstanced(GL_TRIANGLES, 0, 36, s->blends);
        else { glUniform1i(0, 0); glDrawArraysInstanced(GL_POINTS, lod[0].first_vertex, lod[0].vertices, s->blends); }
        glDisable(GL_BLEND);
        resolve(F_BLEND_MS, F_BLEND, 1);
        glActiveTexture(GL_TEXTURE0 + T_BLEND); glGenerateMipmap(GL_TEXTURE_2D);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fbo[F_HDR]);
    glUseProgram(scene_prog[n]); glDrawArrays(GL_TRIANGLES, 0, 3);
    glActiveTexture(GL_TEXTURE0 + T_HDR); glGenerateMipmap(GL_TEXTURE_2D);
    glBindFramebuffer(GL_FRAMEBUFFER, out_fbo); glViewport(0, 0, screen_w, screen_h);
    glUseProgram(post_prog); glDrawArrays(GL_TRIANGLES, 0, 3);
}

/* ---- the show ---- */
static double clock_now(void)
{
    LARGE_INTEGER c, f;
    QueryPerformanceCounter(&c); QueryPerformanceFrequency(&f);
    return (double)c.QuadPart / f.QuadPart;
}

/* The widest picture that should take "budget" ms in this shot. */
static int width_for(int shot, float budget)
{
    float w = sqrtf(budget / cost[shot] * 1e6f * screen_w / screen_h); int step = screen_w / 20;
    int n = (int)(w / step);
    return (n < 8 ? 8 : n > 20 ? 20 : n) * step;
}

/* Time every shot, once its scene is warm (drivers finish compiling on first use). */
static void calibrate(HDC dc)
{
    int i, k, lo = 0, warm = 0;
    for (i = 0; i < SHOTS; i++) {
        float t = MAIN_AT + shots[i].beat + .3f, ms = 1e9f; int tries = warm >> shots[i].scene & 1 ? 2 : 4;
        if (shots[i].beat >= 0) { while (lo + 1 < nrows && row_beat[lo] <= shots[i].beat) lo++; t = rows[lo].time + .3f; }
        for (k = 0; k < tries; k++) {
            double start; glFinish(); start = clock_now(); render(t); glFinish(); start = (clock_now() - start) * 1000;
            if (start < ms) ms = (float)start;
        }
        cost[i] = ms / (pic_w * pic_h * 1e-6f); warm |= 1 << shots[i].scene;
        if (i % 8 == 0 && dc) progress(dc, .6f + .4f * i / SHOTS);
    }
}

/* The picture may only change size on a cut, where nobody can see it. The GPU timer keeps the costs up to date. */
static void adapt(const Shot *s)
{
    enum { Q = 4 }; static GLuint query[Q]; static int asked, was_w[Q], was_shot[Q]; static const Shot *last;
    int i; GLint ready;
    if (!query[0]) glGenQueries(Q, query);
    if (asked) glEndQuery(GL_TIME_ELAPSED);
    for (i = asked - Q + 1; i < asked; i++) if (i >= 0 && was_w[i % Q]) {
        GLuint64 ns;
        glGetQueryObjectiv(query[i % Q], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready) continue;
        glGetQueryObjectui64v(query[i % Q], GL_QUERY_RESULT, &ns);
        cost[was_shot[i % Q]] += (ns * 1e-6f / ((float)was_w[i % Q] * was_w[i % Q] * screen_h / screen_w * 1e-6f) - cost[was_shot[i % Q]]) * .05f;
        was_w[i % Q] = 0;
    }
    if (s != last) set_picture(width_for(s - shots, 11.5f), scenes[s->scene].mode);
    last = s;
    was_w[asked % Q] = pic_w; was_shot[asked % Q] = s - shots;
    glBeginQuery(GL_TIME_ELAPSED, query[asked++ % Q]);
}

/* Show position in seconds. The sound starts up to 1/4 s after waveOutWrite, so time follows the audio device; its position
 * moves in coarse steps, so the precise clock carries it and the measured lag is only averaged in. */
static float seconds(HWAVEOUT out)
{
    static double lag; MMTIME played = { .wType = TIME_BYTES }; double now = clock_now();
    if (out) {
        double behind;
        waveOutGetPosition(out, &played, sizeof played);
        behind = now - played.u.cb / (4.0 * SR);
        lag = played.u.cb > SR ? lag + (behind - lag) * .05 : behind;       /* exact during the first 1/4 s */
    } else if (!lag) lag = now;
    now -= lag;
    return (float)(now - floor(now / show_seconds) * show_seconds);
}

static DWORD WINAPI prepare(LPVOID unused)
{
    (void)unused;
    compose();
    return 0;
}

static LRESULT CALLBACK wnd_proc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if (m == WM_KEYDOWN && wp == VK_ESCAPE) DestroyWindow(w);
    if (m == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(w, m, wp, lp);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE before, LPSTR line, int show)
{
    static WNDCLASSA wc = { .lpfnWndProc = wnd_proc, .lpszClassName = "SOTA512" };
    static WAVEFORMATEX wf = { 1, 2, SR, SR * 4, 4, 16, 0 }; static WAVEHDR song;
    HWAVEOUT out = 0; HANDLE composer; HWND win; HDC dc; MSG m; int w, h;
    (void)inst; (void)before; (void)line; (void)show;
    SetProcessDPIAware();
    w = GetSystemMetrics(SM_CXSCREEN); h = GetSystemMetrics(SM_CYSCREEN);
    wc.hbrBackground = GetStockObject(BLACK_BRUSH);
    RegisterClassA(&wc);
    win = CreateWindowExA(0, "SOTA512", NAME, WS_POPUP | WS_VISIBLE, 0, 0, w, h, 0, 0, 0, 0);
    ShowCursor(0);
    dc = GetDC(win);
    unpack_assets();
    composer = CreateThread(0, 0, prepare, 0, 0, 0);
    unpack_mesh(asset("body.bin")); plant_hair(); unpack_dances(asset("dance.bin"));
    init_gl(dc, w, h);
    WaitForSingleObject(composer, INFINITE);
    calibrate(dc);
    progress(dc, 1);
    wglSwapIntervalEXT(1);

    song = (WAVEHDR){ (char *)pcm, show_frames * 4, 0, 0, WHDR_BEGINLOOP | WHDR_ENDLOOP, 0xFFFFFFFF, 0, 0 };
    if (waveOutOpen(&out, WAVE_MAPPER, &wf, 0, 0, 0) == 0) {
        waveOutPrepareHeader(out, &song, sizeof song);
        waveOutWrite(out, &song, sizeof song);
    }
    for (;;) {
        float t;
        while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) {
            if (m.message == WM_QUIT) ExitProcess(0);
            DispatchMessageA(&m);
        }
        t = seconds(out);
        adapt(direct(t));
        render(t);
        SwapBuffers(dc);
    }
}
