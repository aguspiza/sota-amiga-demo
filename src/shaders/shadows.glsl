//@figure
Dancer dancer(int i) { Dancer d = star(); if (i == 1) d.turn = MIRROR; if (VAR == 1) d.at = AWAY; return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
// three lamps, red, green and blue: each throws the dancer on the wall and takes its own colour away
Dancer dancer(int i) { Dancer d = star(); d.tint = vec4(i == 0, i == 1, i == 2, 1); if (VAR == 1) d.at = AWAY; return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) {
    vec3 l = i == 0 ? vec3(-2.3 + sin(T), 1.9, 4.2) : i == 1 ? vec3(2.4 + sin(T * .8), 1.6, 4.2) : vec3(.3, 3.2 + .3 * sin(T * 1.2), 4.4);
    vec3 q = l + (p - l) * (-1.9 - l.z) / min(p.z - l.z, -.1);
    return vec4(q.x / 4., (q.y - 1.6) / 2.4, 0, 1);
}
//@light
in vec4 v_tint;
out vec4 o;
void main() { o = v_tint; }
//@scene
const float WALL = -1.9;
vec3 pastel(vec2 p) {                   // the blocky gradients of 1992
    float t = BEATS * .22, h = T * .12 + shot.y * 1.7;
    vec3 a = .5 + .5 * cos(vec3(0, 2.1, 4.2) + h * 3.), b = vec3(.93, 1., .90);
    a = mix(vec3(1., .95, .05), mix(vec3(.02, .95, 1.), vec3(.1, 1., .15), .5 + .5 * sin(h * 5.)), smoothstep(-1., 1., sin(h * 3. + p.x * .3)));
    float k = sat(.5 + .33 * dot(p, vec2(cos(t), sin(t))));
    return mix(b, a, k * k);
}
vec3 wall(vec2 q) {
    vec2 g = q / .30, c = floor(g), f = fract(g);
    float beat = floor(BEATS), h = hash(c + floor(BEATS * .5)), pop = step(.86, hash(c * 1.3 + beat)) * KICK;
    vec3 o = pastel((c + .5) * .30 - vec2(0, 1.4)) * (.86 + .16 * h) * (1. + .55 * pop);
    vec2 e = smoothstep(vec2(0), fwidth(g) * 1.2 + .015, min(f, 1. - f));
    float bevel = smoothstep(.10, 0., f.x) - smoothstep(.90, 1., f.x) + smoothstep(.90, 1., f.y) - smoothstep(.1, 0., f.y);
    return o * (.80 + .20 * e.x * e.y + .05 * bevel);
}
float star5(vec2 p, float r, float n, float k) { float a = atan(p.x, p.y) * n / (2. * PI); a = abs(fract(a) - .5) * 2.; return (length(p) - r * mix(1., k, a)) * .5; }
float cutout(vec2 p, int i) {           // triangle, disc, cross, star
    i &= 3;
    if (i == 0) return max(abs(p.x) * .866 + p.y * .5, -p.y) - .26;
    if (i == 1) return length(p) - .40;
    if (i == 2) return min(max(abs(p.x) - .13, abs(p.y) - .42), max(abs(p.y) - .13, abs(p.x) - .42));
    return star5(p, .5, 13., .55);
}
float shape(vec2 p, float k) {
    p *= rot(T * .9 + k);
    int w = int(SB * 2.) + int(k); float f = smoothstep(0., .5, fract(SB * 2.));
    return f == 1. ? cutout(p, w) : mix(cutout(p, w + 3), cutout(p, w), f);
}
float solids(vec3 p) {
    float d = 1e3;
    for (int i = 0; i < 3; i++) {
        vec2 c = i == 0 ? vec2(-1.05, .75) : i == 1 ? vec2(1.05, .75) : vec2(0, 1.85);
        d = min(d, max(shape(p.xy - c, float(i)), abs(p.z) - .10));
    }
    return d;
}
float lit(vec3 p, vec3 l) {
    vec3 d = l - p; float m = 1.;
    d /= -p.z;                          // reach the plane of the shapes (z = 0) at 1
    d = d / d.z * -p.z;
    return smoothstep(-.02, .06, solids(p + d));
}
void main() {
    vec3 rd = ray(uv), n = vec3(0, 0, 1), c;
    Figure f = figure(uv);
    float tw = (WALL - eye.z) / min(rd.z, -.02), tf = rd.y < 0. ? -eye.y / rd.y : 1e4, mirror = 0.;
    vec3 q = eye.xyz + rd * min(tw, tf), floor_ = q;
    if (tf < tw) { vec3 r = rd * vec3(1, -1, 1); q = q + r * ((WALL - q.z) / min(r.z, -.02)); mirror = 1.; }
    vec2 s = vec2(q.x / 4., (q.y - 1.6) / 2.4) * .5 + .5;
    vec3 shade = 1. - (textureLod(t_blend, s, 1.).rgb * .5 + textureLod(t_blend, s, 2.5).rgb * .3 + textureLod(t_blend, s, 4.).rgb * .2);
    if (VAR == 1) shade = vec3(lit(q, vec3(-2.3 + sin(T), 1.9, 4.2)), lit(q, vec3(2.4 + sin(T * .8), 1.6, 4.2)), lit(q, vec3(.3, 3.2, 4.4)));
    c = wall(q.xy) * (.13 + .87 * shade);
    if (mirror > 0.) {
        float k = .16 + .7 * pow(1. - sat(-rd.y), 3.);
        c = mix(pastel(floor_.xz) * .82, c, k);
        c *= 1. - .6 * exp(-5. * dot(floor_.xz - hips.xz, floor_.xz - hips.xz)) * float(VAR == 0);
        if (f.d > tf) { c = mix(c, vec3(.02), f.a * k * 1.2 * exp(min(f.p.y, 0.))); f.a = 0.; }
    }
    vec3 r = reflect(rd, f.n);          // black latex
    vec3 body = vec3(.006) + pastel(r.xy * 2.) * (.03 + .55 * fres(f.n, rd, 3.)) * (.35 + .65 * sat(r.y + .4));
    body += vec3(1., .2, .15) * pow(sat(dot(r, normalize(vec3(-2.3, 1.2, 3.)))), 40.) + vec3(.2, 1., .3) * pow(sat(dot(r, normalize(vec3(2.4, .9, 3.)))), 40.) + vec3(.3, .4, 1.) * pow(sat(dot(r, normalize(vec3(.3, 2.4, 3.)))), 40.);
    if (f.kind < .25) body = vec3(.004);
    else if (f.kind < .75) body = vec3(.004) + pastel(r.xy) * .05 * (1. - .6 * f.rest.y);
    c = mix(c, body, f.a);
    if (VAR == 1) {
        float t = (.25 - eye.z) / min(rd.z, -.02); float d = 1.;
        if (solids(eye.xyz + rd * t) < .35) for (int i = 0; i < 40; i++) { d = solids(eye.xyz + rd * t); t += d * .8; if (d < .002) break; }
        if (d < .01) {
            vec3 p = eye.xyz + rd * t; vec2 e = vec2(.004, 0);
            vec3 m = normalize(vec3(solids(p + e.xyy) - d, solids(p + e.yxy) - d, solids(p + e.yyx) - d));
            c = vec3(.012) + pastel(reflect(rd, m).xy * 2.) * (.05 + .6 * fres(m, rd, 2.));
        }
    }
    color = vec4(c + FLASH * .5, 1);
}
