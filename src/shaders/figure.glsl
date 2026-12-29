// Everything that turns the pose table into dancers. main.c glues: common, head, <scene's figure or blend>, tail.
//@head
layout(location = 0) in vec3 a_pos;     // hair: guide, node, side of the ribbon
layout(location = 1) in vec3 a_nor;     // hair: offset from the guide (2), width
layout(location = 2) in uvec4 a_bone;
layout(location = 3) in vec4 a_weight;
AT(location = 0) uniform int part;  // 0 body, 1 hair
out vec3 v_pos, v_nor, v_rest;
out vec4 v_tint;
out float v_hair;
struct Dancer { int clip; float frame; mat3 turn; vec3 at; vec4 tint; };
const int BONES = 60, NODES = 9, STRIDE = 60 * 3 + 64 * 9;
#ifdef GL_ES                            // one row of the texture per frame
uniform sampler2D t_pose;
vec4 pose(int frame, int i) { return texelFetch(t_pose, ivec2(i, frame), 0); }
#else
layout(std430, binding = 0) readonly buffer Pose { vec4 poses[]; };
vec4 pose(int frame, int i) { return poses[frame * STRIDE + i]; }
#endif
#if defined(GL_ES) && !defined(GL_ANGLE_clip_cull_distance)
#define CUT_PIXELS                      // no clip planes: the pixels outside are thrown away
out vec2 v_clip;
#endif
float point = 1.;                       // what a scene's deform() may set
vec2 clip = vec2(1);
mat3 yaw(float a) { float c = cos(a), s = sin(a); return mat3(c, 0, -s, 0, 1, 0, s, 0, c); }
const mat3 MIRROR = mat3(1, 0, 0, 0, -1, 0, 0, 0, 1);
const vec3 AWAY = vec3(0, -1e4, 0);
const int SALSA2 = 5;                   // the dance steps are numbered in body.h
Dancer star() { return Dancer(int(dnc.y), dnc.x, mat3(1), vec3(0), vec4(1)); }
float at_beat(int c, float b) { return b * float(clips[c].y) / float(clips[c].z); }     // dance frame at a beat of the music
//@tail
void main() {
    Dancer d = dancer(gl_InstanceID);
    d.frame = mod(d.frame, float(clips[d.clip].y));             // every step is a loop
    float k = fract(d.frame);
    int a = clips[d.clip].x + int(d.frame), b = a + 1;
    vec3 p, n;
    v_hair = float(part);
    if (part == 0) {
        mat3x4 m = mat3x4(0);
        for (int i = 0; i < 4; i++) {
            int o = int(a_bone[i]) * 3;
            for (int r = 0; r < 3; r++) m[r] += a_weight[i] * mix(pose(a, o + r), pose(b, o + r), k);
        }
        p = vec4(a_pos, 1) * m; n = vec4(a_nor, 0) * m;
        v_rest = a_pos;
        p = d.turn * p + d.at; n = normalize(d.turn * n);
    } else {
        int o = BONES * 3 + int(a_pos.x) * NODES, i = int(a_pos.y);
        float f = fract(a_pos.y), g = 1. - f;                           // a B-spline through the simulated nodes
        vec4 w = vec4(g * g * g, 4. - 6. * f * f + 3. * f * f * f, 4. - 6. * g * g + 3. * g * g * g, f * f * f) / 6.,
             dw = vec4(-g * g, 3. * f * f - 4. * f, 4. * g - 3. * g * g, f * f);
        vec3 along = vec3(1e-5); p = vec3(0);
        for (int c = 0; c < 4; c++) {
            int at = o + clamp(i + c - 1, 0, NODES - 1); vec3 q = mix(pose(a, at).xyz, pose(b, at).xyz, k);
            p += w[c] * q; along += dw[c] * q;
        }
        along = normalize(along);
        vec3 u = normalize(cross(along, vec3(.31, .2, 1))), v = cross(along, u);
        float s = a_pos.y / float(NODES - 1);
        p += (u * a_nor.x + v * a_nor.y) * (.030 - .010 * s + .006 * sin(s * 11. + a_nor.x * 9.) * s);
        p = d.turn * p + d.at; along = d.turn * along;
        vec3 side = normalize(cross(along, p - eye.xyz));
        p += side * a_pos.z * a_nor.z * .0036 * (1.05 - s * s);
        n = normalize(normalize(eye.xyz - p) + side * a_pos.z * .8 + vec3(0, .4, 0) * (1. - s));
        v_rest = vec3(a_pos.x, s, a_pos.z);
    }
    v_tint = d.tint;
    deform(p, n, gl_InstanceID);
    v_pos = p; v_nor = n;
    gl_Position = project(p, gl_InstanceID);
    gl_PointSize = point;
#ifdef CUT_PIXELS
    v_clip = clip;
#else
    gl_ClipDistance[0] = clip.x; gl_ClipDistance[1] = clip.y;
#endif
}
//@solid
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
layout(location = 0) out vec4 o_normal;
layout(location = 1) out vec4 o_rest;
layout(location = 2) out vec4 o_tint;
#if defined(GL_ES) && !defined(GL_ANGLE_clip_cull_distance)
#define CUT_PIXELS
in vec2 v_clip;
#endif
void main() {
#ifdef CUT_PIXELS
    if (min(v_clip.x, v_clip.y) < 0.) discard;
#endif
    vec3 n = normalize(v_nor), v = eye.xyz - v_pos;
    vec3 skull = normalize(v_rest - vec3(0, 1.506, .056));      // the scalp is hair too
    float kind = v_hair > .5 || (v_rest.y > 1.5 && skull.y > .1 + .86 * max(skull.z, 0.)) ? .5 : 1.;
    if (v_hair < .5 && !gl_FrontFacing && dot(n, v) < 0.) { kind = 0.; n = vec3(0, 1, 0); }     // the inside: a cut
    o_normal = vec4(n, 1); o_rest = vec4(v_rest, length(v)); o_tint = vec4(v_tint.rgb, kind);
}
//@screen
out vec2 uv;
void main() { uv = vec2(gl_VertexID << 1 & 2, gl_VertexID & 2); gl_Position = vec4(uv * 2. - 1., 0, 1); }
//@look
AT(binding = 0) uniform sampler2D t_normal;
AT(binding = 1) uniform sampler2D t_rest;
AT(binding = 2) uniform sampler2D t_tint;
AT(binding = 3) uniform sampler2D t_blend;
AT(binding = 5) uniform sampler2DArray t_text;
in vec2 uv;
out vec4 color;
struct Figure { float a; vec3 n, rest, p, tint; float d, kind; };     // kind: 1 skin, .5 hair, 0 cut
vec3 ray(vec2 q) { q = q * 2. - 1.; return normalize(ahead.xyz + right.xyz * q.x + up.xyz * q.y); }
Figure figure(vec2 q) {
    vec4 a = texture(t_normal, q), b = texture(t_rest, q), c = texture(t_tint, q);
    float k = 1. / max(a.a, .002);
    Figure f;
    f.a = a.a; f.n = a.a > .002 ? normalize(a.xyz + 1e-6) : vec3(0, 0, 1); f.rest = b.xyz * k; f.d = b.w * k; f.p = eye.xyz + ray(q) * f.d;
    f.tint = c.rgb * k; f.kind = c.a * k;
    return f;
}
float stripe(float x) {                 // black and white bars of period 1, filtered to the size of a pixel
    float w = max(fwidth(x), 1e-4);
    return .5 - .5 * (abs(fract(x - .5 * w) - .5) - abs(fract(x + .5 * w) - .5)) / w;
}
float word(int layer, vec2 p) {         // p: -2..2 by -.5...5
    p = p / vec2(4, -1) + .5;
    return textureGrad(t_text, vec3(p, layer), dFdx(p), dFdy(p)).r;
}
float fres(vec3 n, vec3 rd, float k) { return pow(1. - sat(abs(dot(n, rd))), k); }
float trim(Figure f) {                 // boots, gloves and collar of the leotard
    float x = abs(f.rest.x), y = f.rest.y, w = .004;
    return f.kind < .75 ? 0. : max(max(smoothstep(w, -w, y - .37), smoothstep(-w, w, x - .47)), smoothstep(w, -w, abs(y - 1.345 - .25 * max(x - .02, 0.)) - .012) * step(x, .2));
}
vec3 soft(sampler2D s, vec2 q, float l) {  // a blurred copy without its blocks
    vec2 e = exp2(l) * .8 / size.xy; float a = 6.28 * hash(gl_FragCoord.xy + l); e *= 1.; vec2 r = vec2(cos(a), sin(a));
    return (textureLod(s, q + e * r, l).rgb + textureLod(s, q - e * r, l).rgb + textureLod(s, q + e * r.yx * vec2(-1, 1), l).rgb + textureLod(s, q + e * r.yx * vec2(1, -1), l).rgb) * .25;
}
float weave(vec2 p) {                   // the burlap of the 1992 backgrounds
    return noise(p * vec2(.9, .07)) * .5 + noise(p * vec2(.07, .9) + 40.) * .5 + (hash(floor(p)) - .5) * .25;
}
