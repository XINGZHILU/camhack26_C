#version 330 core
uniform sampler2D tex;
uniform vec2 texel;           // size of one pixel in uv units
uniform float bloom;          // glow around bright pixels (neon, beamed light ahead)
uniform float vignette;
uniform vec3 grade;           // per-level colour grade
uniform vec3 glare_a;         // (u, v, strength): glare where the whole sky crowds ahead
uniform vec3 glare_b;         // (u, v, strength): the aberrated, beamed sun
uniform vec3 glare_col_a;
uniform vec3 glare_col_b;
uniform float aspect;
in vec2 uv;
out vec4 out_color;

void main() {
    vec3 c = texture(tex, uv).rgb;
    vec3 glow = vec3(0.0);
    for (int i = 0; i < 12; i++) {                       // two rings of taps, weighted
        float a = 6.2831853 * (float(i) + 0.5) / 12.0;
        vec2 dir = vec2(cos(a), sin(a)) * texel;
        glow += max(texture(tex, uv + dir * 5.0).rgb - 0.62, 0.0);
        glow += 0.6 * max(texture(tex, uv + dir * 13.0).rgb - 0.62, 0.0);
    }
    c += glow * (bloom / 12.0);
    // High-speed glare: a core, a wide halo and six faint rays around each glare point.
    for (int k = 0; k < 2; k++) {
        vec3 g = k == 0 ? glare_a : glare_b;
        if (g.z <= 0.0) continue;
        vec2 dv = (uv - g.xy) * vec2(aspect, 1.0);
        float r = length(dv);
        float rays = pow(abs(cos(3.0 * atan(dv.y, dv.x))), 60.0) * exp(-r / 0.35);
        float i = g.z * (1.6 * exp(-r * r / 0.0012) + 0.45 * exp(-r / 0.12) + 0.35 * rays);
        c += (k == 0 ? glare_col_a : glare_col_b) * i;
    }
    float d = length((uv - 0.5) * vec2(1.25, 1.0));
    c *= mix(1.0, smoothstep(0.95, 0.35, d), vignette);
    out_color = vec4(c * grade, 1.0);
}
