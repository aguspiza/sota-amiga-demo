//@figure
Dancer dancer(int i) { return star(); }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
// a long exposure: the same dancer at 26 past moments
Dancer dancer(int i) { Dancer d = star(); d.frame -= float(i) * .85; d.tint = vec4(float(i) / 25.); return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
out vec4 o;
void main() {
    float f = 1. - abs(dot(normalize(v_nor), normalize(eye.xyz - v_pos))), age = v_tint.x;
    float a = (.07 + .84 * f * f * f) * (1. - age) * (v_hair > .5 ? .60 : 1.);
    // the comp reads this as ink (1 - light) on white, or as light on black
    o = vec4(VAR == 0 ? mix(vec3(.55, 1.7, 3.2), vec3(.03, .55, 2.4), sqrt(age)) * a : mix(vec3(.30, .95, 1.), vec3(.01, .09, .85), sqrt(age)) * a, 1);
}
//@scene
void main() {
    vec3 rd = ray(uv), t = texture(t_blend, uv).rgb, c;
    Figure f = figure(uv);
    float l = sat(dot(f.n, normalize(vec3(-.4, .8, .6)))), e = fres(f.n, rd, 3.), v = dot(uv - .5, uv - .5);
    if (VAR == 0) {
        c = vec3(1.) - v * vec3(.10, .16, .22);
        c = mix(c, vec3(.030, .004, .002) + vec3(.035, .006, .002) * l + vec3(1., .28, .04) * e * .5, f.a);
        c *= exp(-t * mix(1.5, .25, f.a));
    } else {
        c = vec3(.002, .006, .02) + vec3(.0, .02, .07) * exp(-v * 9.);
        c = mix(c, vec3(.30, .72, .82) * (.40 + .22 * l) * (1. - .55 * trim(f)) + vec3(.3, .6, 1.) * e * .7, f.a);
        c += t * mix(1.9, .16, f.a);
    }
    color = vec4(c + FLASH * (VAR == 0 ? .0 : .35), 1);
}
