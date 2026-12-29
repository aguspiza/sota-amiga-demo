/* body.h -- the dancer: unpacks the mesh and the dances, and simulates the hair, all at load time.
   The result is two plain arrays for the GPU: vertices, and "pose" (every bone of every dance frame),
   so that drawing any dancer at any moment is a lookup. */
#ifndef BODY_H
#define BODY_H
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
    TRACKED = 22,                       /* bones the captures have; after them, 15 per hand for the fingers */
    STORED = 52, FOLDS = 8,             /* and one helper in each big joint, see unfold() */
    BONES = STORED + FOLDS,
    GUIDES = 64, NODES = 9,             /* simulated hairs, points per hair */
    STRANDS = 22, ECHO_STRANDS = 6,     /* drawn hairs per simulated one, and in the echoes */
    STRIDE = BONES * 3 + GUIDES * NODES,/* vec4 per frame */
    /* the dance steps, in the order of tools/bake_dance.py; the last one is not captured: the pair of hands of the intro */
    TWIST = 0, STEP, TWIST2, SWAY, SALSA, SALSA2, SALSA3, CABBAGE, CHARLESTON, CHARLESTON2, KICKS, WHIRL, ARM, HANDS, CLIPS,
    HANDS_FRAMES = 300,
    LODS = 2, FPS = 30
};
#define BEAT (60.f / 133)

typedef struct { float x, y, z; } V3;
typedef struct { V3 pos, normal; uint8_t bone[4], weight[4]; } Vertex;
typedef struct { int first_vertex, first_index, indices, vertices; } Range;

static Vertex *vertices; static uint16_t *indices;
static Range lod[LODS], hair[LODS];     /* what to draw; hair vertices are (guide, node, side), see figure.glsl */
static int vertex_count, index_count;
static float (*pose)[4];                /* [frame * STRIDE + ...] */
static int clip_first[CLIPS], clip_frames[CLIPS], clip_beats[CLIPS], pose_frames;    /* every step loops: a phrase of so many beats */
static V3 *hips_path;                   /* smoothed hips per frame, for the camera */

static V3 v3(float x, float y, float z) { return (V3){ x, y, z }; }
static V3 add(V3 a, V3 b) { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3 sub(V3 a, V3 b) { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3 mul(V3 a, float s) { return v3(a.x * s, a.y * s, a.z * s); }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static V3 unit(V3 a) { return mul(a, 1 / sqrtf(dot(a, a) + 1e-20f)); }

typedef struct { V3 x, y, z; } M3;      /* rows */
static V3 turn(const M3 *m, V3 v) { return v3(dot(m->x, v), dot(m->y, v), dot(m->z, v)); }
static V3 turn_back(const M3 *m, V3 v) { return add(add(mul(m->x, v.x), mul(m->y, v.y)), mul(m->z, v.z)); }
static M3 chain(const M3 *a, const M3 *b)
{
    M3 r; const V3 *row = &a->x; V3 *out = &r.x; int i;
    for (i = 0; i < 3; i++) out[i] = add(add(mul(b->x, row[i].x), mul(b->y, row[i].y)), mul(b->z, row[i].z));
    return r;
}
static M3 from_quat(const float *q)
{
    float n = 1 / sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]), w = q[0] * n, x = q[1] * n, y = q[2] * n, z = q[3] * n;
    return (M3){ { 1 - 2 * (y * y + z * z), 2 * (x * y - w * z), 2 * (x * z + w * y) },
                 { 2 * (x * y + w * z), 1 - 2 * (x * x + z * z), 2 * (y * z - w * x) },
                 { 2 * (x * z - w * y), 2 * (y * z + w * x), 1 - 2 * (x * x + y * y) } };
}
static M3 about_axis(V3 n, float a)
{
    float s = sinf(a / 2), q[4] = { cosf(a / 2), n.x * s, n.y * s, n.z * s };
    return from_quat(q);
}
static M3 about(int axis, float a) { V3 n = { axis == 0, axis == 1, axis == 2 }; return about_axis(n, a); }

static int parent[BONES]; static V3 joint[BONES];

static int other_side(int b) { return b < 6 ? b : b < 14 ? 6 + (b - 6 + 4) % 8 : b < 22 ? 14 + (b - 14 + 4) % 8 : 22 + (b - 22 + 15) % 30; }

/* appends one part to r: positions as differences, bones and weights, indices as distance back from the newest vertex */
static const uint8_t *unpack_part(const uint8_t *p, const uint8_t *start, Range *r, int *vertices_, int *triangles)
{
    int nv = ((int *)p)[0], nt = ((int *)p)[1], next = 0, i, k; float lo[3], hi[3];
    Vertex *v = vertices + r->first_vertex + r->vertices; uint16_t *ix = indices + r->first_index + r->indices;
    memcpy(lo, p + 8, 12); memcpy(hi, p + 20, 12); p += 32;
    for (k = 0; k < 3; k++) {
        unsigned at = 0;
        for (i = 0; i < nv; i++) {
            at = (at + p[k * nv + i] + (p[(k + 3) * nv + i] << 8)) & 0xffff;
            (&v[i].pos.x)[k] = lo[k] + (hi[k] - lo[k]) * at / 8191;
        }
    }
    p += 6 * nv;
    for (k = 0; k < 4; k++) for (i = 0; i < nv; i++) { v[i].bone[k] = p[k * nv + i]; v[i].weight[k] = p[(k + 4) * nv + i] * 17; }
    p += 8 * nv;
    for (i = 0; i < nt * 3; i++) {
        int at = next - (p[i] | p[i + nt * 3] << 8);
        ix[i] = r->vertices + at;
        if (at == next) next++;
    }
    p += 6 * nt;
    r->vertices += nv; r->indices += nt * 3; *vertices_ = nv; *triangles = nt;
    return start + (p - start + 3) / 4 * 4;
}

/* Skin that is shared half and half by two bones collapses when they fold. A helper bone that turns half as much
   takes over the shared part, so elbows, knees and hips stay round. */
static const int fold[FOLDS] = { 8, 12, 15, 19, 14, 18, 7, 11 };     /* forearms, shins, thighs, upper arms */
static void unfold(Vertex *v)
{
    int f, i, a, b;
    for (f = 0; f < FOLDS; f++) {
        for (a = b = -1, i = 0; i < 4; i++) if (v->weight[i]) { if (v->bone[i] == parent[fold[f]]) a = i; if (v->bone[i] == fold[f]) b = i; }
        if (a < 0 || b < 0) continue;
        if (v->weight[a] < v->weight[b]) { i = a; a = b; b = i; }
        v->weight[a] -= v->weight[b]; v->weight[b] *= 2; v->bone[b] = STORED + f;
    }
}

static void unpack_mesh(const uint8_t *p)
{
    const uint8_t *start = p; int i, k, l;
    p += 4;
    for (i = 0; i < STORED; i++) parent[i] = *p++;
    parent[0] = -1;
    p = start + 4 + (STORED + 3) / 4 * 4;
    memcpy(joint, p, STORED * sizeof *joint); p += STORED * sizeof *joint;
    vertices = calloc(60000, sizeof *vertices); indices = malloc(200000 * sizeof *indices);
    for (l = 0; l < LODS; l++) {
        Vertex *v = vertices + vertex_count; uint16_t *ix = indices + index_count; int nv, nt;
        lod[l] = (Range){ vertex_count, index_count, 0, 0 };
        p = unpack_part(p, start, &lod[l], &nv, &nt);
        if (!l) {                       /* the fine body comes in parts: the left hand, and its mirror */
            uint16_t *left; Vertex *lv;
            p = unpack_part(p, start, &lod[l], &nv, &nt);
            left = ix + lod[l].indices - nt * 3; lv = v + lod[l].vertices - nv;
            for (i = 0; i < nt * 3; i++) ix[lod[l].indices + i] = left[i / 3 * 3 + 2 - i % 3] + nv;
            for (i = 0; i < nv; i++) {
                lv[nv + i] = lv[i]; lv[nv + i].pos.x *= -1;
                for (k = 0; k < 4; k++) lv[nv + i].bone[k] = other_side(lv[i].bone[k]);
            }
            lod[l].vertices += nv; lod[l].indices += nt * 3;
        }
        for (i = 0; i < lod[l].indices; i += 3) {
            V3 n = cross(sub(v[ix[i + 1]].pos, v[ix[i]].pos), sub(v[ix[i + 2]].pos, v[ix[i]].pos));
            for (k = 0; k < 3; k++) v[ix[i + k]].normal = add(v[ix[i + k]].normal, n);
        }
        for (i = 0; i < lod[l].vertices; i++) { v[i].normal = unit(v[i].normal); unfold(&v[i]); }
        vertex_count += lod[l].vertices; index_count += lod[l].indices;
    }
    for (l = 0; l < LODS; l++) {        /* ribbons; the crowd gets two wide strands per guide */
        int strands = l ? 2 : STRANDS, g, s, n;
        hair[l] = (Range){ vertex_count, index_count, 0, 0 };
        for (s = 0; s < strands; s++) for (g = 0; g < GUIDES; g++) for (n = 0; n < NODES; n++) for (k = 0; k < 2; k++) {
            float a = s * 2.4f + g, r = sqrtf((s + .5f) / strands), cut = 1 - .3f * ((s * 7 + g * 5) % 11) / 11.f;
            if (n && k) {
                int b = hair[l].vertices - 1;       /* this pair is b, b+1; the previous one b-2, b-1 */
                const int q[6] = { b - 2, b - 1, b, b, b - 1, b + 1 };
                for (i = 0; i < 6; i++) indices[index_count++] = q[i];
                hair[l].indices += 6;
            }
            vertices[vertex_count++] = (Vertex){ { g, n * cut, k * 2 - 1 }, { cosf(a) * r, sinf(a) * r, l ? 4 : 1 }, { 0 }, { 0 } };
            hair[l].vertices++;
        }
    }
}

/* world rotation and position of each bone, from the local rotations and the hips */
static void stand(const M3 *local, V3 hips, M3 *world, V3 *at)
{
    int b, f;
    for (b = 0; b < STORED; b++) {
        int p = parent[b];
        world[b] = p < 0 ? local[b] : chain(&world[p], &local[b]);
        at[b] = p < 0 ? hips : add(at[p], turn(&world[p], sub(joint[b], joint[p])));
    }
    for (f = 0; f < FOLDS; f++, b++) {
        const M3 *m = &local[fold[f]]; M3 half;
        V3 axis = v3(m->z.y - m->y.z, m->x.z - m->z.x, m->y.x - m->x.y);
        half = about_axis(unit(axis), .5f * atan2f(sqrtf(dot(axis, axis)), m->x.x + m->y.y + m->z.z - 1));
        world[b] = chain(&world[parent[fold[f]]], &half); at[b] = at[fold[f]]; joint[b] = joint[fold[f]];
    }
}

static void write_bones(float (*out)[4], const M3 *world, const V3 *at)
{
    int b, k;
    for (b = 0; b < BONES; b++) {
        V3 shift = sub(at[b], turn(&world[b], joint[b]));
        for (k = 0; k < 3; k++) {
            memcpy(out[b * 3 + k], &(&world[b].x)[k], 12);
            out[b * 3 + k][3] = (&shift.x)[k];
        }
    }
}

/* curl: per finger, 0 = as modelled, 1 = fist; spread opens the fingers like a fan. Every joint turns about the axis
   across its own finger, in the plane of the palm (the palm looks down in the T-pose). */
static void pose_fingers(M3 *local, int side, const float *curl, float spread)
{
    static const float reach[2][3] = { { .35f, .75f, .95f }, { 1.45f, 1.75f, 1.15f } };     /* of thumb and finger joints, in a fist */
    const V3 *root = joint + TRACKED + side * 15; float s = side ? -1 : 1; int f, k;
    for (f = 0; f < 5; f++) for (k = 0; k < 3; k++) {
        V3 along = unit(sub(root[f * 3 + 2], root[f * 3])), axis = f ? unit(cross(along, v3(0, -1, 0))) : unit(v3(.76f, .64f * s, 0));
        local[TRACKED + side * 15 + f * 3 + k] = about_axis(axis, curl[f] * reach[f > 0][k]);
        if (!k) {
            M3 open = about(1, s * spread * (f ? (f - 2.2f) * .15f : -.40f));
            local[TRACKED + side * 15 + f * 3] = chain(&open, &local[TRACKED + side * 15 + f * 3]);
        }
    }
}

/* a dancer's hand: the index leads, the others follow softly, everything breathes; round: 0..1 through the loop */
static void relax_fingers(M3 *local, int side, float round)
{
    float curl[5]; int f;
    for (f = 0; f < 5; f++) curl[f] = (f ? .02f + .065f * f : .12f) + .09f * sinf(round * 12.5664f + side * 1.3f - f * .45f);
    pose_fingers(local, side, curl, .35f + .25f * sinf(round * 6.2832f + side * 2));
}

static float ease(float a, float b, float x) { x = (x - a) / (b - a); x = x < 0 ? 0 : x > 1 ? 1 : x; return x * x * (3 - 2 * x); }

/* the intro: a fist opens; a second hand comes up beside it, thumb to thumb, and they fly like a bird.
   The arms lean on each other's side but never cross: the wings only open outwards. */
static void pose_hands(M3 *local, float t)
{
    int s, b; float curl[5], pair = ease(4.2f, 5.6f, t), fly = ease(6, 6.8f, t), wing = fly * (.5f - .5f * cosf((t - 6) * 6.5f));
    for (b = 0; b < BONES; b++) local[b] = about(0, 0);
    for (s = 0; s < 2; s++) {
        float m = s ? -1 : 1, lift = s ? pair : 1, lean = (s ? .14f : .37f - .23f * pair) - .05f * wing;
        M3 up = about(2, m * ((1.5708f + lean) * lift - .9f * (1 - lift))), face = about(0, -1.5708f);
        local[7 + s * 4] = chain(&up, &face);
        local[9 + s * 4] = about(2, m * (.12f * (1 - pair) - .10f * pair - .28f * fly - .45f * wing));
        for (b = 0; b < 5; b++)         /* the first one opens finger by finger, from the little one to the thumb */
            curl[b] = (b ? -.17f + .035f * b : 0) + .05f * sinf(t * 1.9f + s - b * .5f) + .22f * wing * (b > 0) +
                      (s ? 0 : .95f * (1 - ease(.2f + .22f * (4 - b), 1.3f + .22f * (4 - b), t)));
        pose_fingers(local, s, curl, .75f);
    }
}

/* ---- hair: verlet strings hanging from the scalp ---- */
static V3 scalp[GUIDES], scalp_dir[GUIDES], skull, groom[GUIDES][NODES];   /* groom: how it hangs on a head at rest, seen from the head */
static void comb(const M3 *world, const V3 *at, V3 (*now)[NODES], V3 (*was)[NODES], int first);

static void plant_hair(void)
{
    int g = 0, i, k;
    float top = 0;
    skull = joint[5];
    for (i = 0; i < lod[0].vertices; i++) if (vertices[i].bone[0] == 5 && vertices[i].pos.y > top) top = vertices[i].pos.y;
    skull.y = top - .105f; skull.z += .015f;
    for (i = -2; g < GUIDES; i++) {     /* one to each side of the parting, then a spiral over the skull, closer on top, minus the face */
        float t = (i + .5f) / 88, y = i < 0 ? .72f : 1 - t * (.45f + .55f * t) * 1.35f, r = sqrtf(1 - y * y), a = i < 0 ? 1.5708f + (i + 1.5f) * .1f : i * 2.39996f;
        V3 d = v3(cosf(a) * r, y, sinf(a) * r); float best = -1;
        if (d.z > 0 && y < .05f + .72f * d.z) continue;
        for (k = 0; k < lod[0].vertices; k++) {
            V3 q = sub(vertices[k].pos, skull); float c = dot(unit(q), d);
            if (vertices[k].bone[0] == 5 && c > best) { best = c; scalp[g] = vertices[k].pos; }
        }
        scalp[g] = sub(scalp[g], mul(d, .020f));    /* rooted under the skin: the cut ends stay out of sight */
        scalp_dir[g++] = d;
        if (i > 400) break;
    }
    {
        static V3 was[GUIDES][NODES]; M3 still[BONES];
        for (i = 0; i < BONES; i++) still[i] = (M3){ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        comb(still, joint, groom, was, 1);
        for (g = 0; g < GUIDES; g++) for (i = 0; i < NODES; i++) groom[g][i] = sub(groom[g][i], joint[5]);
    }
}

/* first: hang the hair on a head at rest, combed back and lying on the skull */
static void comb(const M3 *world, const V3 *at, V3 (*now)[NODES], V3 (*was)[NODES], int first)
{
    enum { SUBSTEPS = 4 };
    const float link = .047f, dt = 1.f / FPS / SUBSTEPS;
    V3 head = add(at[5], turn(&world[5], sub(skull, joint[5])));
    V3 chest = add(at[3], turn(&world[3], v3(0, .02f, .0f))), belly = add(at[1], turn(&world[1], v3(0, .04f, .01f)));
    V3 arms[2] = { at[7], at[11] }, face = add(head, turn(&world[5], v3(0, -.045f, .06f)));
    int g, n, i, s;
    for (g = 0; g < GUIDES; g++) {
        V3 root = add(at[5], turn(&world[5], sub(scalp[g], joint[5]))), from = first ? root : now[g][0], d = scalp_dir[g], out;
        float front = d.z + .35f;
        if (front < 0) front = 0;
        out = v3(d.x, -.6f, -1.2f * front);                                         /* back and down... */
        out = unit(add(unit(sub(out, mul(d, dot(out, d)))), mul(d, .3f)));          /* ...along the skin, a little lifted */
        if (first) for (n = 0; n < NODES; n++) now[g][n] = was[g][n] = add(root, mul(out, link * n));        /* held out straight, then let go */
        for (s = 1; s <= (first ? 240 : SUBSTEPS); s++) {
            float k = first ? 1 : (float)s / SUBSTEPS;
            now[g][0] = add(mul(from, 1 - k), mul(root, k));
            for (n = 1; n < NODES; n++) {
                V3 v = mul(sub(now[g][n], was[g][n]), first ? .8f : .965f);     /* the hairdo comes to rest */
                was[g][n] = now[g][n];
                now[g][n] = add(add(now[g][n], v), v3(0, -14 * dt * dt, 0));
            }
            for (i = 0; i < 5; i++) {
                if (first) now[g][1] = add(mul(now[g][1], .7f), mul(add(root, mul(out, link)), .3f));
                else for (n = 1; n < NODES; n++) {      /* the upper half keeps the hairdo, the rest swings */
                    V3 style = add(at[5], turn(&world[5], groom[g][n]));
                    now[g][n] = add(now[g][n], mul(sub(style, now[g][n]), .30f / (n * n)));
                }
                for (n = 1; n < NODES; n++) {
                    V3 d = sub(now[g][n], now[g][n - 1]); float l = sqrtf(dot(d, d)) + 1e-9f, e = (l - link) / l;
                    if (n == 1) now[g][n] = sub(now[g][n], mul(d, e));
                    else { now[g][n] = sub(now[g][n], mul(d, e * .5f)); now[g][n - 1] = add(now[g][n - 1], mul(d, e * .5f)); }
                }
                now[g][0] = add(mul(from, 1 - k), mul(root, k));
                for (n = 1; n < NODES; n++) {
                    const struct { V3 c; float r; } ball[] = { { head, .108f }, { chest, .125f }, { belly, .115f }, { arms[0], .06f }, { arms[1], .06f }, { face, .098f } };
                    int b;
                    for (b = 0; b < 6; b++) {
                        V3 d = sub(now[g][n], ball[b].c); float l = sqrtf(dot(d, d));
                        if (l < ball[b].r) now[g][n] = add(ball[b].c, mul(d, ball[b].r / (l + 1e-9f)));
                    }
                    {   /* the face stays free: what falls over it goes to its own side */
                        V3 q = turn_back(&world[5], sub(now[g][n], head)); float side = scalp_dir[g].x < 0 ? -.10f : .10f;
                        if (n > 1 && q.z > .01f && q.y < .07f && fabsf(q.x) < .10f) { q.x += (side - q.x) * .1f; now[g][n] = add(head, turn(&world[5], q)); }
                    }
                    if (now[g][n].y < .01f) now[g][n].y = .01f;
                }
            }
        }
    }
}

static void unpack_dances(const uint8_t *p)
{
    static V3 now[GUIDES][NODES], was[GUIDES][NODES];
    int count = *(int *)p, c, f, k, t, keep[CLIPS]; float step = *(float *)(p + 4);
    p += 8;
    for (c = 0; c < count; c++, p += 12) { clip_frames[c] = ((int *)p)[0]; keep[c] = ((int *)p)[1]; clip_beats[c] = ((int *)p)[2]; }
    clip_frames[HANDS] = HANDS_FRAMES; clip_beats[HANDS] = 1;
    for (c = 0; c < CLIPS; c++) { clip_first[c] = pose_frames; pose_frames += clip_frames[c] + 1; }     /* the first frame again at the end */
    pose = malloc((size_t)pose_frames * STRIDE * 16);
    hips_path = malloc(pose_frames * sizeof *hips_path);
    for (c = 0; c < CLIPS; c++) {
        enum { TRACKS = 3 + 4 * TRACKED };
        int n = clip_frames[c], all; float *coef = 0, *cosine = 0; V3 *path = hips_path + clip_first[c], a;
        if (c < count) {
            int m = keep[c] * TRACKS;
            coef = malloc(m * sizeof *coef); cosine = malloc(4 * n * sizeof *cosine);
            for (k = 0; k < m; k++) { int z = p[k] | p[m + k] << 8; coef[k] = step * (z & 1 ? -(z + 1) / 2 : z / 2); }
            p += 2 * m;
            for (k = 0; k < 4 * n; k++) cosine[k] = cosf((float)M_PI * k / (2 * n));
        }
        for (all = 0; all < 3 * n; all++) {     /* three rounds, so that the hair starts as it ended */
            float v[TRACKS] = { 0 }; M3 local[BONES], world[BONES]; V3 at[BONES], hips; float low = 1;
            float (*out)[4];
            f = all % n; out = pose + (size_t)(clip_first[c] + f) * STRIDE;
            if (c < count) {            /* inverse DCT of this one frame */
                for (k = 0; k < keep[c]; k++) {
                    float w = cosine[(2 * f + 1) * k % (4 * n)] * (k ? 1.41421356f : 1);
                    for (t = 0; t < TRACKS; t++) v[t] += w * coef[t * keep[c] + k];
                }
                for (k = 0; k < TRACKED; k++) local[k] = from_quat(v + 3 + 4 * k);
                for (k = 0; k < 2; k++) relax_fingers(local, k, (float)f / n);
                hips = mul(v3(v[0], v[1], v[2]), .25f);     /* FINE in tools/bake_dance.py */
            } else { pose_hands(local, (float)f / FPS); hips = joint[0]; }
            stand(local, hips, world, at);
            for (k = 0; k < 8; k++) { static const int feet[] = { 16, 17, 20, 21, 9, 13, 5, 0 }; if (at[feet[k]].y - .02f < low) low = at[feet[k]].y - .02f; }
            if (low < 0) { for (k = 0; k < BONES; k++) at[k].y -= low; }   /* nobody sinks into the floor */
            write_bones(out, world, at);
            comb(world, at, now, was, all == 0);
            for (k = 0; k < GUIDES * NODES; k++) { memcpy(out[BONES * 3 + k], &now[k / NODES][k % NODES], 12); out[BONES * 3 + k][3] = 0; }
            path[f] = at[0];
        }
        memcpy(pose + (size_t)(clip_first[c] + n) * STRIDE, pose + (size_t)clip_first[c] * STRIDE, STRIDE * 16);
        for (t = 0; t < 6; t++) {       /* a lazy camera, going round the loop */
            for (a = path[0], f = 0; f < 2 * n; f++) path[f % n] = a = add(mul(a, .85f), mul(path[f % n], .15f));
            for (f = 2 * n - 1; f >= 0; f--) path[f % n] = a = add(mul(a, .85f), mul(path[f % n], .15f));
        }
        path[n] = path[0];
        free(coef); free(cosine);
    }
}
#endif
