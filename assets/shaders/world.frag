#version 330 core
in vec4 v_color;
in float v_doppler;
in float v_fog;
in float v_sun;
uniform vec4 fx;
uniform vec4 fx2;
uniform vec3 fog_col;
uniform vec3 sun_col;
uniform float sun_glow;
uniform float shadow_k;       // > 0: a blob shadow, drawn black with opacity shadow_k * vertex colour
out vec4 fragColor;

// Spectral model (see relativity.shift_rgb): five log-spaced wavelength bins
// 0 = IR, 1 = R, 2 = G, 3 = B, 4 = UV, spaced by ln(1.155) so R, G, B sit on bins 1..3.
// A Doppler factor D moves light by ln(D) / BIN bins toward the blue.
const float BIN = 0.14410;
float spectrum(float k, vec3 c) {
    float ir = 0.6 * c.r, uv = 0.6 * c.b;        // assumed invisible emission
    if (k <= 0.0) return ir * exp(0.35 * k);     // tails beyond IR / UV
    if (k >= 4.0) return uv * exp(-0.35 * (k - 4.0));
    if (k < 1.0) return mix(ir, c.r, k);
    if (k < 2.0) return mix(c.r, c.g, k - 1.0);
    if (k < 3.0) return mix(c.g, c.b, k - 2.0);
    return mix(c.b, uv, k - 3.0);
}

float lum(vec3 c) { return dot(c, vec3(0.2126, 0.7152, 0.0722)); }

void main() {
    if (shadow_k > 0.0) {                          // shadows only remove light
        fragColor = vec4(0.0, 0.0, 0.0, shadow_k * v_color.r * (1.0 - v_fog));
        return;
    }
    // Air at rest in S scatters fog_col, brighter towards the sun (forward scattering).
    vec3 base = mix(v_color.rgb, fog_col + sun_col * sun_glow * v_sun, v_fog);
    vec3 col = base;
    float D = max(v_doppler, 1e-4);
    // Doppler shift and beaming are optical effects: only applied in the optical view.
    if (fx.x > 0.5 && fx.w > 0.5) {
        if (fx2.y > 0.5) {
            float s = log(D) / BIN;
            col = vec3(spectrum(1.0 - s, base), spectrum(2.0 - s, base), spectrum(3.0 - s, base));
        }
        if (fx2.z > 0.5) col *= pow(D, 4.0);         // beaming: radiance ~ D^4
        // Display mapping (not physics): keep the hue of the physical colour but show
        // its brightness *ratio* to the rest-frame colour through a cube root
        // (Stevens' brightness law), so changes of 1e-4..1e4 stay visible.
        float lb = max(lum(base), 1e-4);
        float lp = lum(col);
        if (lp > 1e-12) col *= lb * pow(lp / lb, 1.0 / 3.0) / lp;
        float m = max(max(col.r, col.g), col.b);
        if (m > 1.0) col /= m;                       // beyond display range: keep the hue
    }
    fragColor = vec4(col, v_color.a);
}
