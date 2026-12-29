//@scene
// three words at a time; each step turns the page and swaps black and white
float card(vec2 p, int n, vec2 dx, vec2 dy) {
    const int first[8] = int[8](0, 1, 2, 0, 1, 2, 6, 3), second[8] = int[8](8, 9, 10, 11, 12, 13, 14, 15), third[8] = int[8](16, 17, 17, 19, 16, 16, 18, 18);
    const int first2[8] = int[8](3, 7, 4, 3, 5, 6, 2, 3), second2[8] = int[8](15, 7, 13, 8, 10, 6, 15, 11), third2[8] = int[8](18, 19, 18, 17, 18, 17, 17, 18);
    n &= 7;
    int w[3] = int[3](first[n], second[n], third[n]);
    if (VAR != 0) w = int[3](first2[n], second2[n], third2[n]);
    float c = 0.;
    for (int l = 0; l < 3; l++) c = max(c, textureGrad(t_text, vec3((p - vec2(0, .60 - .60 * float(l))) * 1.02 / vec2(4, -1) + .5, w[l]), dx, dy).r);
    return c;
}
void main() {
    int n = int(SB);
    float f = fract(SB), hit = exp(-f * 6.), dark = float(n & 1);
    vec2 p = (uv - .5) * vec2(size.z, 1) * 2.35;
    vec2 tilt = (vec2(hash1(float(n) + shot.y), hash1(float(n) * 3.1 + shot.y)) - .5) * vec2(.34, .26);
    p *= rot((hash1(float(n) * 7.7) - .5) * .22 * (1. - .3 * f));
    p /= 1. + dot(p, tilt);
    p *= 1.06 - .10 * f + .5 * hit * hit;
    vec2 away = tilt * vec2(-1.6, -1.6) + vec2(0, -.05);
    vec3 paper = mix(vec3(.80, .98, .93), vec3(.004, .005, .008), dark), ink = dark > .5 ? vec3(.80, .98, .93) : vec3(.006, .006, .01);
    vec2 dx = dFdx(p) / vec2(4, -1), dy = dFdy(p) / vec2(4, -1);
    float front = card(p, n, dx, dy), side = 0., j = hash(gl_FragCoord.xy);
    if (front < .99) for (int i = 0; i < 40; i++) {                  // solid letters: walk back into the page
        float z = (float(i) + j) / 40., s = card(p * (1. + z * .10) + away * z * .32, n, dx, dy);
        side = max(side, s * (1. - z * .75));
    }
    vec3 accent = .5 + .5 * cos(vec3(0, 2.1, 4.2) + float(n) * 1.9 + float(VAR));
    accent *= accent;
    vec3 c = paper * (1. - .25 * dot(uv - .5, uv - .5));
    c = mix(c, mix(paper * .5, accent, .85) * (.15 + .95 * side), sat(side * 3.));
    c = mix(c, ink, front);
    color = vec4(c, 1);
}
