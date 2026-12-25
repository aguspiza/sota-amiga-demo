//@scene
void main() {
    vec2 p = (uv - .5) * vec2(size.z, 1);
    if (VAR == 4) {                     // the cross flash before the slabs
        vec2 q = p + (vec2(noise(vec2(T * 40., 1)), noise(vec2(3, T * 40.))) - .5) * .02;
        float g = smoothstep(0., 1., DONE), w = weave(gl_FragCoord.xy * .7);
        float star = pow(abs(q.x) * size.y * .02 + .02, .55) * pow(abs(q.y) * size.y * .02 + .02, .55);
        float open = smoothstep(.0, .1, star - g * g * 2.6);
        vec3 c = mix(vec3(.004, .006, .06), vec3(.75, .85, .95) * (.25 + w), open);
        c += vec3(.12, .35, 1.4) * exp(-abs(star - g * g * 2.6) * 6.) * 1.2 + vec3(.5, .8, 1.5) * .012 / (abs(q.y) + .004) * (1. - g) + vec3(.5, .8, 1.5) * .008 / (abs(q.x) + .004) * (1. - g);
        color = vec4(c + FLASH, 1);
        return;
    }
    float hit = exp(-T * 7.), fade = exp(-T * 1.5) * smoothstep(1.4, 1.05, T);
    p += (vec2(hash1(floor(T * 60.)), hash1(floor(T * 60.) + 9.)) - .5) * .05 * hit;
    p /= 1. + .6 * hit + .05 * T;
    vec2 fill = VAR == 0 ? vec2(1.66, .93) : VAR == 1 ? vec2(.80, .93) : VAR == 2 ? vec2(1.06, .93) : vec2(1.22, 1.16);
    vec2 q = p * fill + vec2(0, .01);
    vec2 split = vec2(.012 * hit + .0015, 0);
    vec3 t = vec3(word(20 + VAR, (q + split)), word(20 + VAR, q), word(20 + VAR, q - split));
    float rays = 0., j = hash(gl_FragCoord.xy + snd.w);
    for (int i = 0; i < 28; i++) rays += textureLod(t_text, vec3(q * (1. - (float(i) + j) / 28. * .75) / vec2(4, -1) + .5, 20 + VAR), 2.).r * (1. - float(i) / 28.);
    rays /= 14.;
    vec3 mint = vec3(.62, .95, .82), c;
    if (VAR == 3) {                     // ART is cut out of a lit plate, inside a frame, as it was
        vec2 b = abs(p) - vec2(.80, .435); float box = max(b.x, b.y), line = smoothstep(.006, .003, abs(box) - .006);
        c = mint * (1. - .97 * max(t, line)) * (1. + hit) * smoothstep(1.4, 1.15, T);
    } else {
        c = mint * t * (1. + hit) + mix(vec3(.25, .12, .9), mint, .35) * rays * .8;
        c *= fade * 1.4;
    }
    color = vec4(c, 1);
}
