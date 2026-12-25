/* show.h -- the script: which scene, dancer and camera at which beat of the music.
   Cuts sit on the pattern boundaries of the module, where the 1992 demo had them. */
#ifndef SHOW_H
#define SHOW_H

enum { HAND_SCENE, TITLE, MOIRE, WORDS, TRAILS, SHADOWS, SAND, OPART, SPARKS, SLABS, BEAMS, NEON, GLASS, CROWD, CREDITS, SCENES };

/* figs: dancers in the G-buffer. blends: instances of the second, blended pass (kind: B_*, mode: M_*). */
enum { B_NONE, B_BODY, B_POINTS, B_BOXES };
enum { M_ADD, M_MULTIPLY, M_MAX };
typedef struct { const char *file; int figs, lod, kind, blends, mode; float clear; } Scene;
static const Scene scenes[SCENES] = {
    [HAND_SCENE] = { "hands.glsl",   2, 0, B_NONE,   0,  0, 0 },
    [TITLE]      = { "title.glsl",   0, 0, B_NONE,   0,  0, 0 },
    [MOIRE]      = { "moire.glsl",   2, 0, B_NONE,   0,  0, 0 },
    [WORDS]      = { "words.glsl",   0, 0, B_NONE,   0,  0, 0 },
    [TRAILS]     = { "trails.glsl",  1, 0, B_BODY,   26, M_ADD, 0 },
    [SHADOWS]    = { "shadows.glsl", 2, 0, B_BODY,   3,  M_MAX, 0 },
    [SAND]       = { "sand.glsl",    1, 0, B_BODY,   9,  M_MAX, 0 },
    [OPART]      = { "opart.glsl",   6, 0, B_NONE,   0,  0, 0 },
    [SPARKS]     = { "sparks.glsl",  2, 0, B_POINTS, 40, M_ADD, 0 },
    [SLABS]      = { "slabs.glsl",   30, 0, B_BODY,  8,  M_ADD, 0 },
    [BEAMS]      = { "beams.glsl",   1, 0, B_BOXES,  180, M_ADD, 0 },
    [NEON]       = { "neon.glsl",    0, 0, B_BODY,   24, M_ADD, 0 },
    [GLASS]      = { "glass.glsl",   1, 0, B_BODY,   8,  M_MULTIPLY, 1 },
    [CROWD]      = { "crowd.glsl",   98, 1, B_NONE,  0,  0, 0 },
    [CREDITS]    = { "credits.glsl", 1, 0, B_BODY,   20, M_ADD, 0 },
};

/* cameras: degrees around the dancer, height looked at, distance, camera height, field of view (tan of half),
   degrees per second, metres per second */
enum { FULL, FULL_L, FULL_R, LOW, HIGH, TORSO, TORSO_L, BUST, FACE, SIDE, WIDE, BACK, HAND_CAM, DUO, HIPS_VIEW, VIEWS };
typedef struct { float yaw, target, dist, height, fov, spin, dolly; } View;
static const View views[VIEWS] = {
    [FULL]    = {   0, .92f, 3.2f, 1.05f, .33f,   6,  .02f },
    [FULL_L]  = { -32, .90f, 3.05f,  .70f, .34f,  14,  .03f },
    [FULL_R]  = {  35, .95f, 3.3f, 1.30f, .32f, -14, -.05f },
    [LOW]     = {  15, .95f, 2.7f,  .18f, .46f,  12,  .00f },
    [HIGH]    = { -20, .80f, 3.6f, 2.60f, .36f,  16,  .00f },
    [TORSO]   = {   8, 1.18f, 2.3f, 1.20f, .30f, -10, -.06f },
    [TORSO_L] = { -40, 1.15f, 2.1f, 1.00f, .32f,  18,  .04f },
    [BUST]    = {  20, 1.32f, 1.6f, 1.36f, .28f,  -9, -.03f },
    [FACE]    = {  62, 1.42f, 1.25f, 1.42f, .25f,  -8,  .00f },
    [SIDE]    = {  88, 1.00f, 3.0f, 1.00f, .33f, -12,  .00f },
    [WIDE]    = {   0, 1.00f, 5.2f, 1.10f, .34f,   7, -.08f },
    [BACK]    = { 160, 1.00f, 3.3f, 1.20f, .33f,  14,  .00f },
    [HAND_CAM]= {   0, 1.80f, 1.5f, 1.84f, .135f,  0,  .03f },
    [DUO]     = {   0, 1.00f, 4.6f,  .95f, .32f,  10, -.05f },
    [HIPS_VIEW] = { -15, 1.00f, 2.0f,  .95f, .30f,  14,  .05f },
};

/* beat: when it starts (intro: seconds before the main tune, negative). The dance itself follows the music, not the shot:
   the same clip in the next shot simply goes on. */
typedef struct { float beat; unsigned char scene, variant, clip, view; } Shot;
enum { OFFBEAT = 230 };         /* the row count of position 27 shifts the music by half a beat from here on */
#include "shots.h"
#endif
