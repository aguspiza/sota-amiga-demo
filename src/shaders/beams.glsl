//@figure
Dancer dancer(int i) { return star(); }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
// a frame of twelve beams, drawn at fifteen moments, each moment one colour of the spectrum
out vec3 v_col, v_uvw;
void main() {
    int b = gl_InstanceID / 15, s = gl_InstanceID % 15, a = b / 4, face = gl_VertexID / 6, q = gl_VertexID % 6;
    const vec2 corner[6] = vec2[6](vec2(-1, -1), vec2(1, -1), vec2(1, 1), vec2(-1, -1), vec2(1, 1), vec2(-1, 1));
    vec3 n = vec3(0), p; float z = (face & 1) == 0 ? 1. : -1., k = float(s) / 14.;
    int f = face / 2; n[f] = z; p[f] = z; p[(f + 1) % 3] = corner[q].x; p[(f + 2) % 3] = corner[q].y;
    v_uvw = p;
    vec3 half_ = vec3(.13); half_[a] = 1.75;
    p *= half_;
    p[(a + 1) % 3] += (b & 1) == 0 ? .95 : -.95; p[(a + 2) % 3] += (b & 2) == 0 ? .95 : -.95;
    float t = BEATS * .42 - k * (.10 + .10 * KICK), u = t * .73 + 1.;
    p.xy = rot(t) * p.xy; p.yz = rot(u) * p.yz; p.xz = rot(t * .5) * p.xz;
    n.xy = rot(t) * n.xy; n.yz = rot(u) * n.yz; n.xz = rot(t * .5) * n.xz;
    p += vec3(hips.x, 1.05, hips.z);
    vec3 A = VAR == 0 ? vec3(0, 1, .05) : VAR == 1 ? vec3(1, .02, .05) : vec3(1, .03, 0), B = VAR == 0 ? vec3(0, .05, 1) : VAR == 1 ? vec3(.05, 0, 1) : vec3(.05, 1, 0);
    vec3 spread = max(A * (1. - k) * 2. - A * step(.5, k) * 0., 0.) + B * k * 2.;
    v_col = spread * (.12 + .95 * pow(abs(dot(n, normalize(vec3(.4, .7, .6)))), 1.5)) / 15.;
    gl_Position = VP * vec4(p, 1);
}
//@light
in vec3 v_col, v_uvw;
out vec4 o;
void main() {
    vec3 a = abs(v_uvw); float m = max(min(a.x, a.y), max(min(a.y, a.z), min(a.x, a.z)));
    o = vec4(v_col * (.42 + 1.6 * smoothstep(.90, 1., m)), 1);
}
//@scene
void main() {
    vec3 rd = ray(uv), t = texture(t_blend, uv).rgb;
    Figure f = figure(uv);
    float v = dot(uv - .5, uv - .5);
    vec3 tone = VAR == 0 ? vec3(.0, .5, .5) : VAR == 1 ? vec3(.5, .0, .35) : vec3(.5, .3, .0), c = tone * .05 * exp(-v * 7.);
    vec3 r = reflect(rd, f.n), sv = vec3(dot(f.n, normalize(right.xyz)), dot(f.n, normalize(up.xyz)), 0);
    vec3 body = vec3(.004) + texture(t_blend, uv + sv.xy * .22).rgb * .35 * (1. - .7 * trim(f)) + tone * fres(f.n, rd, 2.5) * 1.6;      // chrome: it bends the beams behind it
    c = mix(c + t * .85, body + t * .18, f.a);
    c += FLASH * 1.2;
    c *= smoothstep(0., .4, shot.w);
    color = vec4(c, 1);
}
