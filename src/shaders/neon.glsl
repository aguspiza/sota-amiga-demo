//@blend
Dancer dancer(int i) {
    Dancer d = star(); bool under = i >= 12; int k = i % 12;
    if (VAR == 0) { d.frame -= float(k) * 1.9; d.tint = vec4(1. - float(k) / 12.); }
    else {
        int who = k / 4; float s = float(who) - 1.;
        d.at = vec3(s * 1.7, 0, -abs(s) * .5); d.frame -= float(k % 4) * 2.2;
        d.tint = vec4(1. - float(k % 4) / 4.);
    }
    if (under) { d.turn = d.turn * MIRROR; d.tint *= .38; }
    d.tint.w = float(k);
    return d;
}
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
out vec4 o;
void main() {
    float w = abs(dot(normalize(v_nor), normalize(eye.xyz - v_pos))), g = max(fwidth(w), .004);
    float line = 1. - smoothstep(.6, 2.4, w / g);                   // the outline, a constant number of pixels wide
    line = max(line * 1.5, .6 * pow(1. - w, 5.));
    float y = v_rest.y * 26. - BEATS * 2., scan = (1. - smoothstep(.0, 1.4, abs(fract(y) - .5) / fwidth(y))) * exp(-abs(fract(v_rest.y * .5 - BEATS * .25) - .5) * 9.);
    if (v_hair > .5) { line = .070 * (1. - .6 * v_rest.y); scan = 0.; }
    float lead = v_tint.w < .5 || (VAR == 1 && mod(v_tint.w, 4.) < .5) ? 1. : 0.;
    vec3 c = mix(vec3(.75, .035, .06), vec3(1., .55, .10), v_tint.x * v_tint.x);
    o = vec4(c * (line * (.12 + 1.5 * lead) * v_tint.x + scan * lead * .8), 1);
}
//@scene
void main() {
    vec3 rd = ray(uv);
    float w = weave(gl_FragCoord.xy * (1080. / size.y) * .8), h = rd.y < 0. ? -eye.y / rd.y : 1e4, v = dot(uv - .5, uv - .5);
    vec3 c = vec3(.055, .002, .014) * (.25 + 1.5 * w * w) * (1.3 - 1.8 * v);
    vec2 q = uv;
    if (rd.y < 0.) {
        vec3 p = eye.xyz + rd * h;
        float r = noise(p.xz * vec2(9, 5) + T * .6) + .5 * noise(p.xz * 23. - T);
        float wet = smoothstep(.35, .75, fbm(p.xz * .9));
        q += vec2(r - .75, (r - .75) * .4) * .013 * wet * smoothstep(0., .35, .6 - uv.y);
        c = c * .45 + vec3(.5, .15, .04) * soft(t_blend, vec2(uv.x, uv.y + .1), 6.).r * (.4 + wet);
    }
    vec3 t = texture(t_blend, q).rgb, glow = soft(t_blend, q, 3.) * .5 + soft(t_blend, q, 5.) * .7;
    c += t * 1.6 + glow * .9;
    vec2 s = uv * vec2(size.z, 1) * 26.; float col = floor(s.x), fall = fract(s.y * .06 + T * (.25 + .4 * hash1(col)) + hash1(col * 3.));
    c += vec3(1., .5, .12) * step(.80, hash1(col * 7. + 1.)) * smoothstep(.10, .0, abs(fract(s.x) - .5)) * smoothstep(.96, 1., fall) * .8;
    color = vec4(c * (1. + .35 * KICK) + FLASH * vec3(1., .5, .2) * .5, 1);
}
