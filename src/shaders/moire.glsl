//@figure
Dancer dancer(int i) { Dancer d = star(); if (i == 1) d.turn = MIRROR; return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@scene
vec3 rings(vec3 rd) {
    float t = BEATS * .45;
    vec3 a = normalize(vec3(sin(t * .7) * .75, .32 + .25 * sin(t * .9), -1)), b = normalize(vec3(sin(t * .53 + 2.) * .8, .35 + .28 * cos(t * .77), -1));
    float da = acos(clamp(dot(rd, a), -1., 1.)), db = acos(clamp(dot(rd, b), -1., 1.));
    float F = 26., A = stripe(da * F - BEATS * .5), B = stripe(db * F + BEATS * .25);
    float wave = exp(-abs(da - fract(BEATS * .5) * 2.4) * 7.) * (1. - fract(BEATS * .5));
    vec3 c = VAR == 0 ? A * vec3(.52, .012, .03) + B * vec3(.03, .20, .02) + A * B * vec3(-.2, -.12, .16) + (1. - A) * (1. - B) * vec3(.05, .004, .09)
                      : A * vec3(.02, .16, .42) + B * vec3(.34, .01, .24) + A * B * vec3(.05, -.03, -.2) + (1. - A) * (1. - B) * vec3(.01, .02, .06);
    return max(c, 0.) * (.75 + 3.5 * wave) / (1. + .25 * dot(rd.xy, rd.xy));
}
vec3 skin(Figure f, vec3 rd) {
    vec3 c = hips.xyz + vec3(sin(BEATS * .5) * .9, .5 + .6 * cos(BEATS * .37), .9);
    float s = stripe(length(f.p - c) * 15. - BEATS * .5);
    vec3 hot = VAR == 0 ? vec3(1., .26, .012) : vec3(1., .06, .10), gold = VAR == 0 ? vec3(1., .66, .06) : vec3(1., .72, .5);
    float l = .28 + .85 * sat(dot(f.n, normalize(vec3(.5, .7, .8)))) + .1 * f.n.y;
    vec3 o = mix(hot * .8, gold * 1.25, s) * l;
    if (f.kind < .75) o *= .8 + .5 * sin(f.rest.x * 40.) * .3;
    return o + gold * fres(f.n, rd, 3.) * .9;
}
void main() {
    vec3 rd = ray(uv), c;
    Figure f = figure(uv);
    float t = rd.y < 0. ? -eye.y / rd.y : 1e4;
    c = rings(rd);
    if (rd.y < 0.) {                    // polished floor
        vec3 q = eye.xyz + rd * t, r = reflect(rd, vec3(0, 1, 0));
        float k = .10 + .75 * pow(1. - sat(-rd.y), 4.);
        c = mix(rings(normalize(rd * vec3(1, -1, 1))), rings(r), .0) * k * 2.;
        c *= 1. - .75 * exp(-6. * dot(q.xz - hips.xz, q.xz - hips.xz));
        if (f.d > t - .02) { c = mix(c, skin(f, rd) * k * 1.4, f.a * exp(-max(-f.p.y, 0.) * 1.1)); f.a = 0.; }
    }
    c = mix(c, skin(f, rd), f.a);
    c *= smoothstep(0., 1.2, tm.w - 25.);
    color = vec4(c + FLASH * vec3(1., .5, .1) * .6 * step(1., shot.y - 7.), 1);
}
