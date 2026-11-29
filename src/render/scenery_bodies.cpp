// Themed obstacles, weather, sky and the small meshes of moving bodies and effects.
#include <algorithm>
#include <cmath>
#include <map>

#include "render/scenery.hpp"

namespace ls::render {

void lumpy(MeshBuilder& b, Vec3 centre, double r, const std::vector<RGB3>& palette, std::mt19937_64& rng, Vec3 scale,
           int seg, int rings);

// kind: "crate" (light, pushable), "heavy" (heavy, pushable) or "slider" (infinitely heavy,
// sliding across the track); style: the level decor.
MeshBuilder obstacle_mesh(const std::string& kind, const std::string& style, Vec3 size3) {
    MeshBuilder b;
    std::mt19937_64 rng(std::hash<std::string>{}(kind + "/" + style) & 0xffff);
    double s = size3.x;
    const RGBA dark8 = rgba({0.08, 0.08, 0.08});
    if (style == "meadow") {
        if (kind == "crate") {  // round hay bale lying on its side
            b.wheel({0, s / 2, 0}, s / 2, s, rgba({0.86, 0.72, 0.35}), rgba({0.78, 0.62, 0.28}), 16);
            for (double x : {-s / 4, s / 4}) b.wheel({x, s / 2, 0}, s / 2 + 0.03, 0.12, rgba({0.55, 0.35, 0.18}), rgba({0.55, 0.35, 0.18}), 16);
        } else if (kind == "heavy") {  // mossy granite boulder
            lumpy(b, {0, s * 0.42, 0}, s * 0.55, {{0.55, 0.55, 0.55}, {0.45, 0.46, 0.48}, {0.35, 0.5, 0.25}}, rng, {1.0, 0.8, 1.0}, 12, 8);
        } else {  // farm tractor
            RGBA green = rgba({0.15, 0.55, 0.2}), yellow = rgba({0.95, 0.8, 0.1}), win = rgba({0.2, 0.3, 0.35});
            b.box({0, 1.2, 0.6}, {1.6, 1.1, 2.6}, green, 3);
            b.box({0, 2.2, -0.8}, {1.9, 1.6, 1.6}, {green, green, green, green, win, win}, 3);
            b.box({0, 3.05, -0.8}, {2.1, 0.12, 1.8}, yellow, 2);
            b.cylinder({0.5, 1.7, 1.4}, 0.12, 1.2, rgba({0.15, 0.15, 0.15}), 6);
            for (double x : {-1.25, 1.25}) {
                b.wheel({x, 1.15, -0.9}, 1.15, 0.6, dark8, yellow, 14);
                b.wheel({x * 0.85, 0.6, 1.5}, 0.6, 0.4, dark8, yellow, 10);
            }
        }
    } else if (style == "desert") {
        if (kind == "crate") {  // rusty oil drum
            RGBA top = rgba({0.4, 0.15, 0.1});
            b.cylinder({0, 0, 0}, s * 0.4, s * 0.9, rgba({0.62, 0.22, 0.12}), 14, &top);
            for (double y : {s * 0.3, s * 0.6}) b.cylinder({0, y, 0}, s * 0.41, 0.15, rgba({0.25, 0.1, 0.06}), 14, nullptr, s * 0.41);
            b.box({0, s * 0.45, s * 0.405}, {0.8, 0.8, 0.02}, rgba({0.95, 0.8, 0.1}), 1);  // hazard label
        } else if (kind == "heavy") {  // sandstone boulder with layered bands
            const RGB3 bands[3] = {{0.78, 0.45, 0.26}, {0.86, 0.58, 0.36}, {0.70, 0.36, 0.22}};
            b.sphere({0, s * 0.4, 0}, s * 0.58, [&](int, int j) { return rgba(tint(bands[j % 3], uniform(rng, 0.9, 1.05))); },
                     11, 7, false, {1.1, 0.75, 0.95});
        } else {  // mine cart with ore
            RGBA wood = rgba({0.45, 0.28, 0.15}), iron = rgba({0.3, 0.3, 0.32});
            b.box({0, 1.4, 0}, {2.6, 1.3, 3.4}, {wood, wood, rgba({0.2, 0.15, 0.1}), wood, wood, wood}, 3);
            b.box({0, 2.1, 0}, {2.8, 0.15, 3.6}, iron, 2);
            lumpy(b, {0, 2.1, 0}, 1.2, {{0.75, 0.6, 0.2}, {0.5, 0.45, 0.4}}, rng, {1.0, 0.45, 1.3}, 9, 5);
            for (double x : {-1.2, 1.2})
                for (double z : {-1.1, 1.1}) b.wheel({x, 0.55, z}, 0.55, 0.3, iron, rgba({0.55, 0.55, 0.58}), 10);
        }
    } else {
        if (kind == "crate") {  // traffic cone with reflective bands
            RGBA band = rgba({0.95, 0.95, 1.0}, GLOW);
            b.box({0, 0.15, 0}, {s * 0.85, 0.3, s * 0.85}, rgba({0.1, 0.1, 0.1}), 2);
            b.cylinder({0, 0.3, 0}, s * 0.38, s * 0.95, rgba({1.0, 0.45, 0.05}, GLOW), 12, nullptr, s * 0.06);
            for (auto [y0, y1] : {std::pair{0.32, 0.42}, std::pair{0.58, 0.66}})
                b.cylinder({0, 0.3 + s * 0.95 * y0, 0}, s * 0.38 * (1 - y0) + 0.08, s * 0.95 * (y1 - y0), band, 12, nullptr,
                           s * 0.38 * (1 - y1) + 0.08);
        } else if (kind == "heavy") {  // concrete road block with a neon strip
            b.box({0, s * 0.3, 0}, {s, s * 0.6, s * 0.7}, rgba({0.55, 0.55, 0.58}), 3);
            b.box({0, s * 0.62, 0}, {s * 0.7, s * 0.06, s * 0.45}, rgba({0.45, 0.45, 0.48}), 2);
            for (int z : {-1, 1}) b.box({0, s * 0.42, z * s * 0.351}, {s * 0.9, s * 0.08, 0.02}, rgba({1.0, 0.2, 0.6}, GLOW), 4);
        } else {  // hover taxi with neon underglow
            RGBA body = rgba({0.95, 0.75, 0.1}), glass = rgba({0.1, 0.15, 0.25});
            b.sphere({0, 1.6, 0}, 2.0, [&](int, int j) { return j < 4 ? body : glass; }, 16, 8, false, {1.0, 0.45, 1.5});
            b.cylinder({0, 0.9, 0}, 2.1, 0.2, rgba({0.1, 1.0, 0.95}, GLOW), 20, nullptr, 2.1);
            b.disc({0, 0.4, 0}, {0, 1, 0}, {1, 0, 0}, 2.4, rgba({0.05, 0.6, 0.6}, GLOW), 20);
            b.box({0, 2.45, 0}, {0.9, 0.3, 0.5}, rgba({1.0, 0.95, 0.6}, GLOW), 1);  // taxi sign
        }
    }
    return b;
}

struct WeatherSpec { int count; Vec3 vel; double hs, ha; RGB3 col; bool streak; };
static const std::map<std::string, WeatherSpec> WEATHER = {
    {"pollen", {900, {1.2, 0.25, 0.6}, 0.09, 0.09, {1.0, 0.95, 0.75}, false}},
    {"dust", {1400, {14.0, 0.6, 5.0}, 0.35, 0.22, {0.85, 0.68, 0.48}, false}},
    {"rain", {2600, {2.0, -38.0, 1.0}, 0.03, 0.9, {0.55, 0.62, 0.8}, true}},
    {"snow", {2200, {1.5, -4.0, 0.8}, 0.12, 0.12, {0.95, 0.97, 1.0}, false}},
    {"embers", {800, {0.8, 3.0, 0.5}, 0.08, 0.08, {1.0, 0.45, 0.1}, false}},
};
static constexpr double WEATHER_BOX = 120.0;

// Particles drifting with the air (at rest relative to the wind, not the car).  The shader
// moves and wraps them around the observer and treats them like any other moving body,
// so at speed rain and dust appear to come from ahead: aberration.
std::optional<StaticPart> weather_part(const Theme& theme, unsigned seed) {
    auto it = WEATHER.find(theme.weather);
    if (it == WEATHER.end()) return std::nullopt;
    const WeatherSpec& w = it->second;
    std::mt19937_64 rng(seed);
    StaticPart part;
    MeshBuilder& b = part.mesh;
    double height = w.streak ? 40.0 : 14.0;  // the shader wraps y over this band, so any start in it is fine
    for (int n = 0; n < w.count; ++n) {
        Vec3 c{uniform(rng, 0, WEATHER_BOX), uniform(rng, 0.0, height), uniform(rng, 0, WEATHER_BOX)};
        uint32_t k = uint32_t(b.count());
        RGBA col = rgba(tint(w.col, uniform(rng, 0.7, 1.1)), GLOW);
        for (auto [sx, sy] : {std::pair{-w.hs, -w.ha}, {w.hs, -w.ha}, {w.hs, w.ha}, {-w.hs, w.ha}})
            b.vert(c, {sx, sy, w.streak ? 1.0 : 0.0}, col);
        b.t.insert(b.t.end(), {k, k + 1, k + 2, k, k + 2, k + 3});
    }
    part.particle_box = WEATHER_BOX;
    part.particle_height = height;
    part.air_velocity = w.vel;
    return part;
}

// Sky dome with a smooth vertical gradient, a glow around the sun and a hazy horizon
// (per-vertex colours on a fine dome), plus the sun / moon disc and stars at night.
MeshBuilder sky_mesh(const Theme& theme, std::mt19937_64& rng) {
    MeshBuilder sky;
    Vec3 sd = vnorm(Vec3{theme.sun_dir[0], theme.sun_dir[1], theme.sun_dir[2]});
    const int seg = 64, rings = 32;
    const double R = 6000.0;
    for (int j = 0; j <= rings; ++j) {
        double th = M_PI * j / rings - M_PI / 2;
        for (int i = 0; i <= seg; ++i) {
            double ph = 2 * M_PI * i / seg;
            Vec3 d{std::cos(th) * std::cos(ph), std::sin(th), std::cos(th) * std::sin(ph)};
            double el = d.y;
            RGB3 col;
            for (int m = 0; m < 3; ++m) {
                if (el < 0.0) {  // far terrain below the horizon, hazy near it
                    col[m] = theme.sky_ground[m] + (theme.fog[m] - theme.sky_ground[m]) * std::exp(el * 12.0);
                } else {
                    double f = std::pow(std::min(1.0, el / 0.45), 0.6);
                    double c = theme.sky_horizon[m] + (theme.sky_zenith[m] - theme.sky_horizon[m]) * f;
                    col[m] = c + (theme.fog[m] - c) * std::exp(-el * 9.0) * 0.6;
                }
            }
            double ang = std::acos(std::clamp(vdot(d, sd), -1.0, 1.0));
            double halo = theme.sun_glow * (0.9 * std::exp(-ang / 0.08) + 0.35 * std::exp(-ang / 0.45));
            for (int m = 0; m < 3; ++m) col[m] = std::min(1.0, col[m] + theme.sun[m] * halo);
            sky.vert(vscale(d, R), vscale(d, -1), rgba(col, SKY));
        }
    }
    for (int j = 0; j < rings; ++j)
        for (int i = 0; i < seg; ++i) {
            uint32_t k = j * (seg + 1) + i;
            sky.t.insert(sky.t.end(), {k, k + 1, k + seg + 2, k, k + seg + 2, k + seg + 1});
        }
    Vec3 up = std::abs(sd.y) < 0.9 ? Vec3{0, 1, 0} : Vec3{1, 0, 0};
    RGB3 disc_col = theme.night ? RGB3{0.95, 0.95, 0.85} : tint(theme.sun, 1.8);
    sky.disc(vscale(sd, 5800.0), vscale(sd, -1), up, theme.night ? 160.0 : 230.0, rgba(disc_col, SKY));
    if (theme.night)  // stars: the "starbow" appears at high speed
        for (int n = 0; n < 1400; ++n) {
            double z = uniform(rng, 0.05, 1.0), a = uniform(rng, 0, 2 * M_PI), r = std::sqrt(1 - z * z);
            Vec3 d{r * std::cos(a), z, r * std::sin(a)};
            double size = uniform(rng, 6.0, 16.0);
            sky.disc(vscale(d, 5700.0), vscale(d, -1), z < 0.95 ? Vec3{0, 1, 0} : Vec3{1, 0, 0}, size,
                     rgba(tint({0.9, 0.92, 1.0}, uniform(rng, 0.6, 1.1)), SKY), 4);
        }
    return sky;
}

MeshBuilder clock_hand_mesh(bool night) {
    MeshBuilder b;
    b.box({0, 1.1, -0.05}, {0.22, 2.7, 0.06}, rgba({0.85, 0.1, 0.1}, night ? GLOW : LIT), 4);
    b.box({0, 0, -0.06}, {0.5, 0.5, 0.08}, rgba(BLACK), 1);
    return b;
}

// Power-up orb: a glowing faceted gem in a ring.
MeshBuilder pickup_mesh() {
    MeshBuilder b;
    b.sphere({0, 0, 0}, 1.1, [](int i, int j) { return rgba((i + j) % 2 ? RGB3{0.55, 1.0, 0.95} : RGB3{0.95, 0.45, 1.0}, GLOW); }, 6, 4);
    b.wheel({0, 0, 0}, 1.7, 0.18, rgba({1.0, 0.95, 0.5}, GLOW), rgba({1.0, 0.95, 0.5}, GLOW), 16);
    return b;
}

// Photon Blast pulse: a short streak of light (drawn moving at 0.995 c).
MeshBuilder photon_mesh() {
    MeshBuilder b;
    b.box({0, 0, 0}, {0.35, 0.35, 7.0}, rgba({0.85, 0.9, 1.0}, GLOW), 6);
    b.box({0, 0, 0}, {0.9, 0.9, 2.0}, rgba({0.6, 0.7, 1.0}, GLOW), 2);
    return b;
}

// A unit disc of concentric rings: in the xy plane (flash) or the xz plane (shadow).
static MeshBuilder ring_disc(int rings, int seg, bool ground, const std::function<RGBA(double)>& col_at) {
    MeshBuilder b;
    Vec3 nrm = ground ? Vec3{0, 1, 0} : Vec3{0, 0, -1};
    b.vert({0, 0, 0}, nrm, col_at(0.0));
    for (int j = 1; j <= rings; ++j)
        for (int i = 0; i < seg; ++i) {
            double a = 2 * M_PI * i / seg, r = double(j) / rings;
            Vec3 p = ground ? Vec3{std::cos(a) * r, 0, std::sin(a) * r} : Vec3{std::cos(a) * r, std::sin(a) * r, 0};
            b.vert(p, nrm, col_at(r));
        }
    for (int i = 0; i < seg; ++i) b.t.insert(b.t.end(), {0u, uint32_t(1 + i), uint32_t(1 + (i + 1) % seg)});
    for (int j = 1; j < rings; ++j) {
        uint32_t a0 = 1 + (j - 1) * seg, b0 = 1 + j * seg;
        for (int i = 0; i < seg; ++i) {
            uint32_t i1 = (i + 1) % seg;
            b.t.insert(b.t.end(), {a0 + i, b0 + i, b0 + i1, a0 + i, b0 + i1, a0 + i1});
        }
    }
    return b;
}

// Crash flash: a camera-facing disc of light, bright in the middle and fading to black at
// the rim (it is drawn additively, so black adds nothing).
MeshBuilder flash_mesh() {
    return ring_disc(4, 20, false, [](double r) {
        if (r == 0.0) return rgba({1.0, 0.95, 0.8}, GLOW);
        double k = (1.0 - r) * (1.0 - r);
        return rgba({k, 0.92 * k, 0.75 * k}, GLOW);
    });
}

// Rapidity shard: a small glowing crystal.
MeshBuilder shard_mesh() {
    MeshBuilder b;
    b.cylinder({0, -0.9, 0}, 0.0001, 0.9, rgba({0.4, 0.9, 1.0}, GLOW), 4, nullptr, 0.55);
    b.cylinder({0, 0.0, 0}, 0.55, 0.9, rgba({0.75, 1.0, 1.0}, GLOW), 4, nullptr, 0.0001);
    return b;
}

// Unit blob-shadow disc in the ground plane.  Vertex colour = opacity (dark core, soft
// rim); see `shadow_k` in the shader.  The game tilts it to the terrain under a body.
MeshBuilder shadow_mesh(int rings, int seg) {
    return ring_disc(rings, seg, true, [](double r) {
        double k = std::pow(std::min(1.0, (1.0 - r) / 0.55), 1.5);
        return RGBA{k, k, k, GLOW};
    });
}

}  // namespace ls::render
