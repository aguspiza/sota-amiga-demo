//@figure
Dancer dancer(int i) { return star(); }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
Dancer dancer(int i) { Dancer d = star(); d.frame -= float(i) * 3.2; d.tint = vec4(1. - float(i) / 8.); return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
layout(binding = 0) uniform sampler2D t_normal;
layout(binding = 1) uniform sampler2D t_rest;
out vec4 o;
void main() {                           // one thin pen line, and fainter ones where it has been
    vec2 q = gl_FragCoord.xy / size.xy; float a = texture(t_normal, q).a;
    if (v_tint.x > .95 && a > .9 && length(eye.xyz - v_pos) > texture(t_rest, q).w / a + .03) { o = vec4(1); return; }      // hidden
    if (v_hair > .5 && abs(v_rest.z) < 2.) { o = vec4(1. - (v_tint.x > .95 ? .16 : .036) * (1. - v_rest.y)); return; }
    float w = abs(dot(normalize(v_nor), normalize(eye.xyz - v_pos))), g = max(fwidth(w), .004);
    o = vec4(mix(vec3(1), vec3(.05, .10, .16), (1. - smoothstep(.8, 2.6, w / g)) * v_tint.x * (v_tint.x > .95 ? 1. : .35)), 1);
}
//@scene
vec3 sky(vec2 p) {
    p = (p - .5) * vec2(size.z, 1);
    float t = T * .22 + shot.y * 2.;
    vec2 g = floor(p * 11.) / 11.;      // the coarse gradient blocks of the original, softened
    p = mix(p, g, .55);
    p += .12 * vec2(sin(p.y * 4. + t * 2.), cos(p.x * 4. - t));
    vec3 a = VAR == 0 ? vec3(1., .93, .03) : VAR == 1 ? vec3(.02, .92, 1.) : vec3(.10, 1., .16), b = VAR == 0 ? vec3(1., .45, .35) : VAR == 1 ? vec3(.45, .35, 1.) : vec3(.05, .85, .95);
    float k = smoothstep(-.7, .8, dot(p, vec2(cos(t), sin(t)))), m = smoothstep(.1, .9, dot(p, vec2(cos(t * 1.3 + 2.), sin(t * 1.3 + 2.))) + .2);
    return mix(mix(vec3(.90, 1., .95), a, k * k), b, m * m * .55);
}
void main() {
    vec3 rd = ray(uv), c = sky(uv);
    Figure f = figure(uv);
    vec3 n = vec3(dot(f.n, normalize(right.xyz)), dot(f.n, normalize(up.xyz)), sat(-dot(f.n, rd)));
    float e = 1. - n.z, thick = n.z * n.z;
    vec2 b = n.xy * (.16 + .30 * e);
    vec3 g = vec3(sky(uv - b * .92).r, sky(uv - b).g, sky(uv - b * 1.10).b);
    vec3 film = .5 + .5 * cos(2. * PI * (vec3(0, .33, .67) + e * 1.7 + f.p.y * .55 + cloud(f.p * 2.5 + T * .3) * .8));
    g *= mix(vec3(1), vec3(.80, .93, .97), thick);
    g = mix(g, g * (.55 + .75 * film), .30 + .45 * e);
    g *= 1. - .45 * pow(e, 3.);
    vec3 r = reflect(rd, f.n), l1 = normalize(vec3(-.5, .8, .5)), l2 = normalize(vec3(.8, .3, .5));
    g += pow(sat(dot(r, l1)), 60.) * 1.6 + smoothstep(.90, .93, dot(r, l2)) * .35 + film * pow(e, 4.) * .5;
    if (f.kind < .75) g = mix(g, sky(uv - b * .5) * (.35 + .55 * film), .55);
    vec2 s = uv - vec2(.012, -.016); float shadow = 0.;
    for (int i = 0; i < 9; i++) shadow += texture(t_normal, s + (vec2(i % 3, i / 3) - 1.) * .008).a;
    c *= 1. - .035 * shadow;
    c = mix(c, g, f.a);
    c *= texture(t_blend, uv).rgb;
    color = vec4(c + FLASH * .25, 1);
}
