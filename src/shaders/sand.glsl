//@figure
Dancer dancer(int i) { return star(); }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@blend
Dancer dancer(int i) { Dancer d = star(); d.frame -= float(i) * 2.3; d.tint = vec4(1. - float(i) * .1); return d; }
void deform(inout vec3 p, inout vec3 n, int i) {}
vec4 project(vec3 p, int i) { return VP * vec4(p, 1); }
//@light
in vec3 v_pos, v_nor, v_rest;
in vec4 v_tint;
in float v_hair;
out vec4 o;
void main() { o = vec4(v_tint.x * (.55 + .45 * abs(dot(normalize(v_nor), normalize(eye.xyz - v_pos))))); }
//@scene
// the dancer pressed into raked sand, with the last movements still in it
float height(vec2 q) {
    vec2 p = (q - .5) * vec2(size.z, 1);
    float h = textureLod(t_blend, q, 1.).r * .5 + textureLod(t_blend, q, 3.).r * .6 + textureLod(t_blend, q, 5.).r * .5;
    vec2 c = vec2(.12 * sin(T * .5), .02 + .06 * cos(T * .4));
    float r = length(p - c), wave = r * 9. - BEATS * .5;
    h += .16 * smoothstep(.75, 1., sin(wave * PI) * .5 + .5) * (1. - .7 * sat(h)) + .05 * sin(r * 130.) * (1. - sat(h * 1.2)) * smoothstep(.9, .2, r);
    h += .22 * exp(-abs(r - fract(BEATS * .25) * 1.3) * 22.) * (1. - fract(BEATS * .25));
    return h * .055 + fbm(p * 26.) * .004;
}
void main() {
    vec2 e = 1.6 / size.xy;
    float h = height(uv), g = hash(gl_FragCoord.xy), g2 = hash(floor(gl_FragCoord.xy * .5) + 7.);
    vec3 n = normalize(vec3(height(uv - vec2(e.x, 0)) - height(uv + vec2(e.x, 0)), height(uv - vec2(0, e.y)) - height(uv + vec2(0, e.y)), e.y * 1.5));
    n = normalize(n + (vec3(g, g2, .5) - .5) * vec3(.55, .55, 0));
    vec3 l = normalize(vec3(-.75, .55 + .2 * sin(T * .6), .42));
    float d = sat(dot(n, l)), s = pow(sat(dot(n, normalize(l + vec3(0, 0, 1)))), 24.);
    float echo = textureLod(t_blend, uv, 1.).r;
    Figure f = figure(uv);
    vec3 sand = mix(vec3(.36, .60, .42), vec3(.13, .27, .19), sat(echo * 1.25)) * (.72 + .5 * g2);
    vec3 c = sand * (.12 + 1.15 * d) + vec3(.8, 1., .8) * s * step(.93, g) * .9;
    float m = .5 + .5 * dot(f.n, normalize(vec3(-.5, .7, .6)));
    vec3 red = vec3(.115, .006, .004) * (.35 + 1.6 * m * m) * (.6 + .8 * g2) + vec3(.8, .10, .05) * fres(f.n, ray(uv), 2.5) * .35 * (.5 + g);
    red += vec3(1., .5, .4) * step(.985, g) * m * .5;
    c = mix(c, red, f.a * .97);
    c *= 1. - .7 * dot(uv - .5, uv - .5);
    color = vec4(c + FLASH * .4, 1);
}
