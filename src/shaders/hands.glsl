//@figure
Dancer dancer(int i) {
    Dancer d = star();
    if (VAR == 0) { if (i == 1) d.at = AWAY; }
    else {
        float s = i == 0 ? 1. : -1., meet = smoothstep(0., .5, DONE) - smoothstep(.75, 1., DONE);
        if (VAR == 1) {
            d.turn = yaw(s * 1.15 - .5 * T * .25);
            d.at = vec3(-s * (.95 - .45 * meet), 0, s * .12);
            if (i == 1) { d.clip = SALSA2; d.frame = at_beat(d.clip, dnc.z); }
        } else {
            d.at = vec3(-s * .5, 0, -s * .3) ;
            if (i == 1) d.turn = yaw(-.7);
        }
    }
    return d;
}
void deform(inout vec3 p, inout vec3 n, int i) {
    if (VAR == 0) clip.x = part == 0 ? abs(a_pos.x) - .24 : -1.;     // only the arms rise into the picture
}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@scene
float glow(vec2 q, vec2 l) { q = (q - l) * vec2(size.z, 1); return .42 * exp(-dot(q, q) * 3.4) + .6 * exp(-dot(q, q) * 16.); }
float dust(vec2 p) {                    // round motes, some out of focus
    vec2 c = floor(p); float s = 0.;
    for (int i = 0; i < 9; i++) {
        vec2 o = c + vec2(i % 3, i / 3) - 1.; float h = hash(o + 5.), r = mix(.03, .16, h * h * h);
        vec2 q = p - o - .5 - .45 * sin(T * (.3 + .5 * h) + vec2(h * 40., h * 77.));
        s += step(.55, h) * smoothstep(r, r * .5, length(q)) * (.012 / (r * r + .004)) * .16;
    }
    return s;
}
void main() {
    vec3 rd = ray(uv);
    Figure f = figure(uv);
    vec2 light = vec2(.5 + .16 * sin(T * .35 + shot.x), .58 + .06 * sin(T * .5));
    float shafts = 0., j = hash(gl_FragCoord.xy + snd.w);
    for (int i = 0; i < 32; i++) {
        vec2 q = mix(uv, light, (float(i) + j) / 32. * .9);
        shafts += (1. - texture(t_normal, q).a) * glow(q, light) * (1. - float(i) / 40.);
    }
    shafts /= 24.;
    float smoke = .55 + .9 * fbm(uv * vec2(size.z, 1) * 3.2 + vec2(T * .12, -T * .07)) * fbm(uv * 5. - T * .1);
    vec3 violet = vec3(.24, .09, .78), c = vec3(.006, .002, .02) + violet * shafts * smoke * .95 + vec3(.6, .45, 1) * pow(glow(uv, light), 3.) * .35;
    vec3 to = normalize(vec3((light - uv) * vec2(size.z, 1), .0) + 1e-4);
    vec3 nv = vec3(dot(f.n, normalize(right.xyz)), dot(f.n, normalize(up.xyz)), -dot(f.n, ahead.xyz));
    float edge = pow(1. - sat(abs(nv.z)), VAR == 0 ? 3. : 7.);                     // against the light: a silhouette with a bright rim
    vec3 body = violet * .006 + mix(violet, vec3(.75, .6, 1), .5) * edge * (.10 + 1.3 * sat(dot(nv, to)));
    body += vec3(.9, .16, .35) * edge * edge * .12;                  // light through the skin
    body += violet * shafts * .07;
    c = mix(c, body, f.a);
    vec2 g = uv * vec2(size.z, 1);
    c += vec3(.5, .4, 1) * (dust(g * 9. + vec2(T * .12, T * .05)) + .7 * dust(g * 17. - vec2(T * .1, -T * .12))) * shafts * (1. - .5 * f.a);
    c *= 1.12 - 1.1 * dot(uv - .5, uv - .5);
    c *= smoothstep(0., VAR == 0 ? .1 : .5, T) * smoothstep(0., VAR == 2 ? 1.2 : .25, shot.w);
    if (VAR == 0) c = mix(c, vec3(mix(.0, 1.3, f.a)), exp(-T * 2.2)); // 1992 opened on a white hand
    color = vec4(c, 1);
}
