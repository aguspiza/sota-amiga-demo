//@figure
Dancer dancer(int i) {
    Dancer d = star(); vec2 g = vec2(i % 14, i / 14) - vec2(7, 1);
    vec2 at = g * vec2(1.35, -1.7) + vec2(mod(g.y, 2.) * .67, 0); float far = length(at);
    d.at = vec3(at.x, 0, at.y);
    if (i != 21) d.frame = at_beat(d.clip, dnc.z - far * .06);         // together, with the lag of a real crowd
    d.tint = vec4(hash1(float(i)), i == 21, 0, 1);
    return d;
}
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@scene
void colours(out vec3 a, out vec3 b, out vec3 c, out vec3 d) {      // background pair, body pair
    if (VAR == 0) { a = vec3(.80, .22, .01); b = vec3(.10, .004, .07); c = vec3(.95); d = vec3(.06, .03, .05); }
    else if (VAR == 1) { a = vec3(.02, .13, .55); b = vec3(.80, .92, 1.); c = vec3(1., .30, .01); d = vec3(.16, .01, .01); }
    else if (VAR == 2) { a = vec3(.93); b = vec3(.012, .010, .014); c = vec3(.75, .015, .02); d = vec3(.05, .0, .05); }
    else { a = vec3(.95, .60, .02); b = vec3(.42, .008, .02); c = vec3(.01, .05, .16); d = vec3(.35, .85, .95); }
}
vec3 ground(vec2 p, vec3 a, vec3 b) {
    float t = BEATS * .3; vec2 c = hips.xz + vec2(sin(t) * 3., -3. + 2. * cos(t * .7)), d = hips.xz + vec2(sin(t * .6 + 2.) * 4., -2. + 3. * sin(t * .5));
    float x = stripe(length(p - c) * 2.4 - BEATS * .5), y = stripe(length(p - d) * 2.4 + BEATS * .5);
    return mix(b, a, abs(x - y));
}
void main() {
    vec3 rd = ray(uv), a, b, k, d; colours(a, b, k, d);
    Figure f = figure(uv);
    float h = rd.y < 0. ? -eye.y / rd.y : 1e4;
    float az = atan(rd.x, -rd.z), el = rd.y;
    vec3 fog = mix(a, b, .5), c;
    vec2 s = vec2(az, el) - vec2(.3 * sin(BEATS * .2), .15 + .1 * sin(BEATS * .3)), s2 = vec2(az, el) - vec2(.4 * sin(BEATS * .17 + 2.), .25);
    c = mix(b, a, abs(stripe(length(s) * 13. - BEATS * .5) - stripe(length(s2) * 13. + BEATS * .5)));
    if (rd.y < 0.) {
        vec3 p = eye.xyz + rd * h;
        c = mix(ground(p.xz, a, b), fog, 1. - exp(-h * .045));
        vec2 g = (p.xz) / vec2(1.35, -1.7); float row = round(g.y); g.x = g.x - mod(row, 2.) * .5; vec2 o = (g - vec2(round(g.x), row)) * vec2(1.35, 1.7);
        c *= 1. - .55 * exp(-dot(o, o) * 9.) * step(-1.5, row) * step(row, 5.5);
    }
    vec3 q = f.p - vec3(0, 1, 0);
    float x = stripe(length(f.p - vec3(hips.x + sin(BEATS * .4), 1.4, hips.z + 1.)) * 11. - BEATS * .5), l = .35 + .8 * sat(dot(f.n, normalize(vec3(-.5, .8, .6))));
    vec3 body = mix(d, k, x) * l + k * fres(f.n, rd, 3.) * .6;
    if (f.tint.x > .62 && f.tint.y < .5) body = mix(k * .5, d, x) * l + a * fres(f.n, rd, 3.) * .5;
    body = mix(body, fog, 1. - exp(-max(f.d - 3., 0.) * .06));
    c = mix(c, body, f.a);
    color = vec4(c * (1. + .15 * KICK) + FLASH * .4, 1);
}
