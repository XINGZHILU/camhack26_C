#version 330 core
uniform mat4 u_model;
uniform mat4 u_viewproj;
uniform vec4 u_colour_scale;
in vec4 a_pos;
in vec3 a_normal;
in vec4 a_colour;

uniform vec3 obs_pos;
uniform vec3 obs_vel;
uniform float light_c;
uniform vec4 fx;
uniform vec4 fx2;
uniform vec3 obj_vel;
uniform float obj_dt;
uniform vec3 sun_dir;
uniform vec3 sun_col;
uniform vec3 amb_sky;
uniform vec3 amb_ground;
uniform float fog_k;
uniform float mist_k;
uniform float mist_h;
uniform float particle_box;   // > 0: this mesh is a field of weather particles of that size
uniform float particle_height; // vertical extent of that field (wrapped separately from x / z)
uniform float world_time;

out vec4 v_color;
out float v_doppler;
out float v_fog;
out float v_sun;

// gamma = 1 / sqrt(1 - u^2 / c^2)
float gamma_of(vec3 u) { return inversesqrt(max(1.0 - dot(u, u) / (light_c * light_c), 1e-8)); }

// Length contraction: divide the component of x along u by gamma(u).
vec3 contract(vec3 x, vec3 u) {
    float uu = dot(u, u);
    if (uu < 1e-8) return x;
    return x + (1.0 / gamma_of(u) - 1.0) * dot(x, u) / uu * u;
}

// Light delay: world-time offset dt < 0 of the emission event, |d + w dt| = -c dt.
float retarded_dt(vec3 d, vec3 w) {
    float c2 = light_c * light_c;
    float dw = dot(d, w);
    float k = c2 - dot(w, w);
    return (dw - sqrt(dw * dw + k * dot(d, d))) / k;
}

// Fog along a light ray of length L from height h1 to the eye at h0: a uniform haze
// plus ground mist with density mist_k exp(-y / mist_h), integrated analytically.
float fog_amount(float L, float h0, float h1) {
    h0 = max(h0, 0.0);
    h1 = max(h1, 0.0);
    float dh = h1 - h0;
    float m = abs(dh) < 1e-3 ? exp(-h0 / mist_h) : mist_h * (exp(-h0 / mist_h) - exp(-h1 / mist_h)) / dh;
    return 1.0 - exp(-(fog_k + mist_k * m) * L);
}

void main() {
    vec3 world = (u_model * a_pos).xyz;
    if (particle_box > 0.0) {
        // Weather: each particle drifts with the air (velocity obj_vel) and the field is
        // wrapped around the observer.  The vertex holds the particle's starting point,
        // the normal its corner offset (x: sideways, y: along the motion or up).
        // Horizontally the field is a b x b square centred on the observer; vertically a band
        // of height h from a little below the observer, so falling rain (or rising pollen)
        // re-enters at the other end of the band and the field stays evenly filled.
        float b = particle_box, h = particle_height, floor_y = -0.15 * h;
        vec3 r = a_pos.xyz + obj_vel * world_time - obs_pos;
        r.xz = mod(r.xz + 0.5 * b, b) - 0.5 * b;
        r.y = floor_y + mod(r.y - floor_y, h);
        vec3 c = obs_pos + r;
        vec3 to = vec3(c.x - obs_pos.x, 0.0, c.z - obs_pos.z);
        vec3 side = normalize(vec3(to.z, 0.0, -to.x) + vec3(1e-4, 0.0, 0.0));
        vec3 along = a_normal.z > 0.5 ? normalize(obj_vel) : vec3(0.0, 1.0, 0.0);
        world = c + side * a_normal.x + along * a_normal.y;
    }
    vec3 nrm = normalize(mat3(u_model) * a_normal);
    float flag = a_colour.a;
    vec3 light = vec3(1.0);
    if (flag > 0.75)        // hemispheric ambient + sun (lit in the world frame)
        light = mix(amb_ground, amb_sky, 0.5 + 0.5 * nrm.y) + sun_col * max(dot(nrm, sun_dir), 0.0);
    vec3 pos = world;
    float D = 1.0;
    float dist = length(world - obs_pos);
    if (fx.x > 0.5) {
        vec3 w = obj_vel;
        vec3 v = obs_vel;
        float c2 = light_c * light_c;
        // Moving bodies are Lorentz-contracted along their own velocity in S.
        if (fx.y > 0.5 && particle_box <= 0.0)
            world = u_model[3].xyz + contract(world - u_model[3].xyz, w);
        // Separation at the observer's world time (motion linearised about the anchor).
        vec3 d = world - obs_pos - w * obj_dt;
        float t_ret = retarded_dt(d, w);
        vec3 x_ret = d + w * t_ret;                 // emission event seen now
        dist = length(x_ret);                        // light-travel distance through the air
        vec3 rel;
        if (fx.w > 0.5) {
            // OPTICAL view: Lorentz-boost the light-cone event into the observer's frame,
            //   x' = x + [(gamma - 1)(v.x)/v^2 - gamma t] v
            // which produces aberration and Terrell-Penrose rotation.
            float vv = dot(v, v);
            rel = x_ret;
            if (fx2.x > 0.5 && vv > 1e-8) {
                float g = gamma_of(v);
                rel = x_ret + ((g - 1.0) * dot(v, x_ret) / vv - g * t_ret) * v;
            }
        } else {
            // MEASURED view: event on the observer's simultaneity slice t' = 0,
            //   dt = (v.d / c^2) / (1 - v.w / c^2),  then x'_par = x_par / gamma.
            float dt = fx.z > 0.5 ? (dot(v, d) / c2) / (1.0 - dot(v, w) / c2) : 0.0;
            rel = d + w * dt;
            if (fx.y > 0.5) rel = contract(rel, v);
        }
        pos = obs_pos + rel;
        // Doppler factor of the received light, n = photon direction (source -> observer):
        //   D = gamma_v (1 - v.n / c) / (gamma_w (1 - w.n / c))
        float len = length(x_ret);
        if (len > 1e-4) {
            vec3 n = -x_ret / len;
            D = gamma_of(v) * (1.0 - dot(v, n) / light_c) / (gamma_of(w) * (1.0 - dot(w, n) / light_c));
        }
    }
    gl_Position = u_viewproj * vec4(pos, 1.0);
    v_color = vec4(a_colour.rgb * u_colour_scale.rgb * light, 1.0);
    v_fog = flag > 0.35 ? fog_amount(dist, obs_pos.y, world.y) : 0.0;
    v_sun = pow(max(dot(normalize(world - obs_pos + vec3(0.0, 1e-4, 0.0)), sun_dir), 0.0), 6.0);
    v_doppler = D;
}
