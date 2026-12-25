//@scene
layout(binding = 4) uniform sampler2D t_hdr;
in vec2 uv;
out vec4 color;
void main() {
    vec2 p = uv - .5;
    float r = dot(p, p), split = .0022 * r * (1. + 5. * FLASH) + .0012 * FLASH;
    vec3 c = vec3(textureLod(t_hdr, uv + p * split * 4., 0.).r, textureLod(t_hdr, uv, 0.).g, textureLod(t_hdr, uv - p * split * 4., 0.).b);
    vec3 bloom = vec3(0);
    float a = 6.28 * hash(gl_FragCoord.xy + 5.); vec2 d = vec2(cos(a), sin(a));
    for (int i = 2; i < 7; i++) {       // ever smaller copies, turned at random so that their blocks do not show
        vec2 e = exp2(float(i)) * .85 / size.xy;
        vec3 s = textureLod(t_hdr, uv + e * d, float(i)).rgb + textureLod(t_hdr, uv - e * d, float(i)).rgb
               + textureLod(t_hdr, uv + e * d.yx * vec2(-1, 1), float(i)).rgb + textureLod(t_hdr, uv + e * d.yx * vec2(1, -1), float(i)).rgb;
        s = min(s * .25, 4.);
        bloom += max(s - .30, 0.) * exp2(-.35 * float(i));
    }
    c += bloom * .20;
    c = mix(c, .82 + .18 * (1. - exp(-(c - .82) / .18)), step(.82, c)) ;         // roll the highlights off
    c *= 1. - r * .35;
    c = pow(max(c, 0.), vec3(1. / 2.2));
    c += (hash(gl_FragCoord.xy + fract(tm.w * 60.) * 91.) - .5) * .022;          // film grain, which also hides banding
    color = vec4(c, 1);
}
