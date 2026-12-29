#version 430
#ifdef GL_ES                    // the web page (../../web): WebGL2 wants precisions, and takes its bindings from the program
precision highp float; precision highp int; precision highp sampler2D; precision highp sampler2DArray;
#define AT(place)
#else
#define AT(place) layout(place)
#endif
layout(std140) uniform Show {
    mat4 VP; vec4 eye, right, up, ahead, size, tm, snd, shot, hips, dnc; ivec4 clips[16];
};
#define T tm.x          // seconds in this shot
#define BEATS tm.y      // beats of the main tune
#define SB tm.z         // beats in this shot
#define KICK snd.x
#define FLASH snd.z
#define VAR int(shot.x)
#define DONE shot.z     // 0..1 through the shot
const float PI = 3.14159265;
float sat(float x) { return clamp(x, 0., 1.); }
float hash(vec2 p) { vec3 q = fract(vec3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
float hash1(float p) { return hash(vec2(p, p * 1.7 + 3.1)); }
vec3 hash3(vec3 p) { p = fract(p * vec3(.1031, .1030, .0973)); p += dot(p, p.yxz + 33.33); return fract((p.xxy + p.yxx) * p.zyx); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p); f = f * f * (3. - 2. * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + 1.), f.x), f.y);
}
float cloud(vec3 p) {
    float z = floor(p.z), f = p.z - z; f = f * f * (3. - 2. * f);
    return mix(noise(p.xy + z * vec2(37.3, 17.1)), noise(p.xy + (z + 1.) * vec2(37.3, 17.1)), f);
}
float fbm(vec2 p) { float s = 0., a = .5; for (int i = 0; i < 4; i++) { s += a * noise(p); p = p * 2.03 + 7.7; a *= .5; } return s; }
mat2 rot(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }
