//@figure
Dancer dancer(int i) { Dancer d = star(); d.at = vec3(0); return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
Dancer dancer(int i) { Dancer d = star(); d.frame -= float(i) * 1.5; d.tint = vec4(float(i) / 20.); return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
out vec4 o;
void main() {
    float f = 1. - abs(dot(normalize(v_nor), normalize(eye.xyz - v_pos)));
    vec3 c = .5 + .5 * cos(2. * PI * (vec3(0, .33, .67) + v_tint.x * .9 + T * .05));
    o = vec4(c * c * (.06 + .70 * f * f * f) * (1. - v_tint.x) * (v_hair > .5 ? .50 : 1.), 1);
}
//@scene
void main() {
    vec2 p = (uv - .5) * vec2(size.z, 1);
    vec3 rd = ray(uv), t = texture(t_blend, uv).rgb;
    Figure f = figure(uv);
    float dim = mix(1., .32, smoothstep(.5, 1.4, T));
    vec3 c = vec3(.004, .002, .012) + t * 1.6 * dim;
    c = mix(c, vec3(.004) + vec3(.6, .7, 1.) * fres(f.n, rd, 3.) * .5 * dim + t * .3, f.a);
    float simply = word(30, p * 3.1 - vec2(0, .40)) * smoothstep(.0, .1, T), big = word(31, p * 2.35 - vec2(0, .02)) * smoothstep(.45, .5, T);
    vec3 ink = vec3(.86, 1., .95);
    c = mix(c, ink, max(simply * .0, big));
    float y = -.17;
    for (int i = 0; i < 6; i++) {
        int layer = int[6](24, 25, 26, 27, 28, 28)[i];
        if (i == 5) break;
        float at = 1.2 + .28 * float(i), a = smoothstep(at, at + .25, T);
        c = mix(c, i == 3 ? vec3(1., .5, .06) : ink, word(layer, (p - vec2(.02 * (1. - a), y)) * (i == 0 ? 6.4 : 5.0)) * a * .95);
        y -= .058;
    }
    c *= smoothstep(0., 1.2, snd.w);
    color = vec4(c + FLASH, 1);
}
