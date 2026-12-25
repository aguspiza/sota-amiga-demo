//@figure
Dancer dancer(int i) {
    Dancer d = star(); int k = i / 2;
    if (k > 0) {
        float s = k == 1 ? 1. : -1.;
        d.at = vec3(s * 1.55, 0, -1.25); d.turn = yaw(-s * .25);       // the backing dancers move as one with her
        d.tint.x = 0.;
    }
    if ((i & 1) == 1) d.turn = d.turn * MIRROR;
    return d;
}
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@scene
const vec3 LO = vec3(-4.2, 0, -3.6), HI = vec3(4.2, 4.4, 7.);
void shells(vec3 p, float f, out float a, out float b) {             // two sets of spheres cut every surface: that is the moire
    float t = BEATS * .32 + shot.y;
    vec3 c = vec3(sin(t) * 2.4, 2. + 1.4 * sin(t * 1.3), -3.4 + 1.2 * sin(t * .5)), d = vec3(sin(t * .8 + 2.5) * 2.8, 1.8 + 1.2 * cos(t * .9), -3.2);
    a = stripe(length(p - c) * f - BEATS * .5); b = stripe(length(p - d) * f + BEATS * .5);
}
vec3 back(vec3 p) {
    float a, b; shells(p, 5.2, a, b);
    float dots = 1. - (1. - a) * (1. - b), lines = a * b, m = mix(dots, lines, .5 + .5 * sin(BEATS * PI / 8.));
    vec3 paper = VAR == 0 ? vec3(1., .82, .03) : VAR == 1 ? vec3(.004, .01, .52) : VAR == 2 ? vec3(.98) : vec3(.01),
         ink = VAR == 0 ? vec3(.012, .006, .02) : VAR == 1 ? vec3(.0, .0, .035) : VAR == 2 ? vec3(.008) : vec3(.95, .97, 1.);
    if (VAR == 1) m = 1. - m;
    vec3 c = mix(ink, paper, VAR == 3 ? 1. - m : m);
    vec3 e = min(p - LO, HI - p); float edge = min(min(max(e.x, e.y), max(e.y, e.z)), max(e.x, e.z));     // corners get dark
    return c * (.30 + .70 * smoothstep(0., 1.3, edge));
}
vec3 skin(Figure f, vec3 rd) {
    float a, b; shells(f.p, 17., a, b); b = a;
    vec3 dark = VAR == 0 ? vec3(.10, .008, .03) : VAR == 1 ? vec3(.42, .006, .006) : VAR == 2 ? .5 * (.5 + .5 * cos(vec3(0, 2, 4) + shot.y * 1.3)) * vec3(.3, .16, .3) : vec3(.55, .02, .03),
         light = VAR == 0 ? vec3(.02, .24, .34) : VAR == 1 ? vec3(1., .22, .11) : VAR == 2 ? vec3(.012, .012, .02) : vec3(1., .45, .05);
    if (f.tint.x < .5 && VAR < 2) { vec3 x = dark; dark = light * .45; light = x * 2.2 + .02; }
    float s = mix(a * b, 1. - (1. - a) * (1. - b), .5), l = .38 + .75 * sat(dot(f.n, normalize(vec3(-.5, .8, .7))));
    return mix(dark, light, s) * l * 1.15 + light * fres(f.n, rd, 3.) * .7 + .10 * pow(sat(dot(reflect(rd, f.n), normalize(vec3(-.5, .8, .7)))), 18.);
}
void main() {
    vec3 rd = ray(uv), t3 = (mix(LO, HI, step(0., rd)) - eye.xyz) / rd;
    float t = min(t3.x, min(t3.y, t3.z));
    vec3 p = eye.xyz + rd * t, c = back(p);
    Figure f = figure(uv);
    if (p.y < .01) {
        vec3 r = rd * vec3(1, -1, 1), u3 = (mix(LO, HI, step(0., r)) - p) / r;
        float k = .15 + .65 * pow(1. - sat(-rd.y), 3.);
        c = mix(c, back(p + r * min(u3.x, min(u3.y, u3.z))), k);
        float under = min(min(length(p.xz - hips.xz), length(p.xz - hips.xz * .0 - vec2(1.55, -1.25)) + .1), length(p.xz - vec2(-1.55, -1.25)) + .1);
        c *= 1. - .6 * exp(-under * under * 7.);
        if (f.d > t) { c = mix(c, skin(f, rd), f.a * k * exp(min(f.p.y, 0.) * .8)); f.a = 0.; }
    }
    c = mix(c, skin(f, rd), f.a);
    color = vec4(c * (1. + .12 * KICK) + FLASH * .35, 1);
}
