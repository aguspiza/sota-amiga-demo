//@figure
// variants: 0 red and 1 blue slabs, 2 spikes, 3 melting
const float H = .076;
float jag(float k) { return (fract(k * .5) < .25 ? 1. : -1.) * (.45 + .9 * hash1(k + floor(BEATS * 2.) * 7.)); }
Dancer dancer(int i) { Dancer d = star(); if (i > 0 && VAR > 1) d.at = AWAY; return d; }
void deform(inout vec3 p, inout vec3 n, int i) {
    float beat = fract(BEATS), punch = exp(-beat * 3.);
    vec3 c = hips.xyz + vec3(0, .15, 0);
    if (VAR < 2) {
        float k = float(i), y = p.y;
        clip = vec2(y - k * H, (k + .80) * H - y);
        p += normalize(right.xyz) * jag(k) * (.022 + .085 * punch) + normalize(right.xyz) * .05 * sin(k * .7 + T * 5.) * punch;
        p.xz = hips.xz + rot(sin(k * .35 + T * 2.) * .30 * punch) * (p.xz - hips.xz);
    } else if (VAR == 2) {
        if (part == 1) return;                                  // needles: single points of the skin pulled out, new ones on every beat
        float s = max(hash3(v_rest * 400. + floor(BEATS) * 7.).x - .94, 0.) / .06;
        p += n * s * (abs(v_rest.x) > .5 ? .3 : 1.) * (.03 + .42 * punch);
    } else {
        float m = 1.12 - 1.12 * cos(DONE * 2. * PI);               // the limbs are drawn in first, then the rest swells into a drop
        m = smoothstep(0., 1., m - .9 * (1. - sat(length(p - c) / .9)));
        vec3 d = normalize(p - c + 1e-4), r = d * (.46 + .06 * sin(d.y * 5. + T * 7.) + .05 * sin(d.x * 4. - T * 6.));
        if (part == 1) r *= .97;
        p = mix(p, c + r, m); n = normalize(mix(n, d, m));
    }
}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
Dancer dancer(int i) { Dancer d = star(); d.frame -= float(i + 1) * 1.6; d.tint = vec4(1. - float(i) / 8.); if (VAR == 3) d.at = AWAY; return d; }
void deform(inout vec3 p, inout vec3 n, int i) {
    if (VAR > 1) return;
    float k = floor(p.y / .076), s = (fract(k * .5) < .25 ? 1. : -1.) * (.45 + .9 * hash1(k + floor(BEATS * 2.) * 7.));
    p += normalize(right.xyz) * s * (.03 + .06 * exp(-fract(BEATS) * 3.)) * (1. + .22 * float(i));
}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
out vec4 o;
void main() {
    float f = 1. - abs(dot(normalize(v_nor), normalize(eye.xyz - v_pos)));
    vec3 c = VAR == 0 || VAR == 2 ? mix(vec3(1., .10, .01), vec3(1., .72, .05), v_tint.x) : mix(vec3(.01, .06, .8), vec3(.25, .75, 1.), v_tint.x);
    o = vec4(c * (.04 + .44 * f * f) * v_tint.x * (v_hair > .5 ? .50 : 1.), 1);
}
//@scene
void main() {
    vec3 rd = ray(uv), t = texture(t_blend, uv).rgb, c, body;
    Figure f = figure(uv);
    bool red = VAR == 0 || VAR == 2;
    float w = weave(gl_FragCoord.xy * (1080. / size.y) * .8), v = dot(uv - .5, uv - .5), e = fres(f.n, rd, 2.), l = sat(dot(f.n, normalize(vec3(-.4, .7, .7))));
    vec3 deep = red ? vec3(.17, .008, .004) : vec3(.004, .01, .15), hot = red ? vec3(1., .42, .03) : vec3(.05, .42, 1.);
    c = deep * (.15 + 1.3 * w * w) * (1.35 - 1.6 * v) * (1. + .8 * KICK);
    float h = rd.y < 0. ? -eye.y / rd.y : 1e4;
    if (rd.y < 0.) { vec3 p = eye.xyz + rd * h; c *= 1. - .55 * exp(-3. * dot(p.xz - hips.xz, p.xz - hips.xz)); c += deep * 1.6 * exp(-abs(length(p.xz - hips.xz) - fract(BEATS) * 4.) * 5.) * exp(-h * .2); }
    c += t * 1.3 * (.35 + 1.2 * w);
    if (red) body = vec3(.006, .002, .002) + hot * e * .85 + vec3(1., .8, .3) * pow(e, 4.) * .6;
    else body = vec3(.62, .70, .78) * (.22 + .85 * l) * (.55 + .85 * w) * (1. - .6 * trim(f)) + hot * e * .9;
    if (f.kind < .25) body = hot * (1.5 + 1.2 * KICK) + (red ? vec3(.5, .4, .1) : vec3(.3, .5, .4)) * w;       // glowing cuts
    c = mix(c, body, f.a);
    color = vec4(c + FLASH * hot * .6, 1);
}
