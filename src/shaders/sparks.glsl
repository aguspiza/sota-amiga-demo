//@figure
Dancer dancer(int i) { Dancer d = star(); if (i == 1) d.turn = MIRROR; return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
// every point leaves the skin at a fixed moment of the dance and then drifts: no state, only the age
float age;
Dancer dancer(int i) {
    Dancer d = star(); float gap = 1.25, e = (floor(dnc.x / gap) - float(i)) * gap;
    age = (dnc.x - e) / 30.; d.frame = e;
    d.tint = vec4(e < 0. ? 0. : 1.);
    return d;
}
void deform(inout vec3 p, inout vec3 n, int i) {
    float e = floor(dnc.x / 1.25) - float(i); vec3 r = hash3(vec3(gl_VertexID, e, 3)), q = p * 1.7 + vec3(0, 0, e * .02);
    vec3 swirl = vec3(cloud(q.yzx * 1.3 + T * .2), cloud(q.zxy * 1.3 + 9.), cloud(q * 1.3 + 21.)) - .5;
    p += n * (.05 + .30 * r.x * r.x) * age + swirl * 1.7 * age * sqrt(age) + vec3(0, .35 * r.y - .10, 0) * age * age + (r - .5) * .04 * age;
    float life = .5 + 1.2 * r.z, k = sat(1. - age / life);
    if (r.y > .62 || k <= 0. || v_tint.x < .5) p = AWAY;
    vec3 hot = mix(vec3(.03, .12, 1.), mix(vec3(1., .25, .03), vec3(1., .85, .65), sat(k * 2.2 - 1.2)), smoothstep(.10, .55, k));
    v_tint = vec4(hot * k * (r.x > .97 ? 6. : 1.), 1);
    point = clamp(size.y * .0075 * (.5 + r.x) / length(p - eye.xyz) / size.w * .33, 1., 12.);
}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec4 v_tint;
out vec4 o;
void main() { vec2 q = gl_PointCoord * 2. - 1.; float d = dot(q, q); if (d > 1.) discard; o = vec4(v_tint.rgb * (1. - d) * .55, 1); }
//@scene
void main() {
    vec3 rd = ray(uv), t = texture(t_blend, uv).rgb, wide = soft(t_blend, uv, 5.) * .6 + soft(t_blend, uv, 6.);
    Figure f = figure(uv);
    float h = rd.y < 0. ? -eye.y / rd.y : 1e4, w = weave(gl_FragCoord.xy * .8);
    vec3 c = vec3(.002, .004, .035) * (.4 + 1.3 * w) + vec3(.0, .012, .10) * pow(1. - abs(rd.y), 5.);
    float beam = exp(-abs(dot(rd, normalize(cross(vec3(0, 1, 0), ahead.xyz)))) * 5.) * sat(rd.y * 2. + .4);
    c += vec3(.01, .03, .16) * beam;
    if (rd.y < 0.) {
        vec3 p = eye.xyz + rd * h; vec2 g = abs(fract(p.xz * 2. - .5) - .5) / fwidth(p.xz * 2.);
        float fade = exp(-h * .16), k = .08 + .6 * pow(1. - sat(-rd.y), 4.);
        c += vec3(.02, .06, .35) * (1. - sat(min(g.x, g.y))) * fade * (.35 + 1.6 * exp(-abs(length(p.xz - hips.xz) - fract(BEATS * .5) * 5.) * 3.));
        vec2 m = vec2(uv.x, uv.y + .18 * (1. - uv.y));
        c += wide * .30 * fade;
        if (f.d > h) { c = mix(c, c * .25 + vec3(1., .35, .05) * fres(f.n, rd, 2.) * .25, f.a * exp(min(f.p.y, 0.))); f.a = 0.; }
    }
    float e = fres(f.n, rd, 2.2);
    vec3 body = vec3(.004, .003, .006) + vec3(1., .30, .04) * e * .75 + vec3(1., .9, .8) * pow(e, 3.) * .8 + vec3(.05, .12, .6) * sat(f.n.y) * .10;
    c = mix(c, body, f.a);
    c += t * mix(1.5, .22, f.a) + wide * .12;
    color = vec4(c + FLASH * vec3(.3, .5, 1.) * .6, 1);
}
