// Neon City: a night street circuit: short blocks, long boulevards.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.05, 0.05, 0.09}, {0.07, 0.06, 0.11}}}, .asphalt = {{{0.10, 0.10, 0.14}, {0.14, 0.13, 0.19}}},
    .kerb = {{{0.10, 0.95, 0.95}, {0.95, 0.15, 0.85}}}, .wall = {{{0.12, 0.12, 0.18}, {0.10, 0.90, 0.95}}},
    .line = {0.95, 0.30, 0.90}, .sky_zenith = {0.01, 0.01, 0.05}, .sky_horizon = {0.12, 0.06, 0.25},
    .sky_ground = {0.04, 0.03, 0.08}, .sun_dir = {0.30, 0.55, 0.78}, .sun = {0.25, 0.28, 0.45},
    .amb_sky = {0.30, 0.30, 0.45}, .amb_ground = {0.18, 0.12, 0.25}, .fog = {0.13, 0.07, 0.24}, .fog_density = 0.0004,
    .night = true, .mist_density = 0.0018, .mist_height = 10.0, .sun_glow = 0.3, .weather = "rain",
    .grade = {0.95, 0.97, 1.08}, .bloom = 1.3};

static Track layout() {
    const double s = 0.85;
    std::vector<Corner> corners{{500, 500, 70}, {100, 500, 50}, {100, 200, 45}, {-200, 200, 50}, {-200, 600, 60},
                                {-600, 600, 80}, {-600, -300, 80}, {-200, -300, 50}, {-200, -600, 60}, {500, -600, 70}};
    for (Corner& c : corners) c = {c[0] * s, c[1] * s, c[2]};
    return Track::rounded_polygon(corners);
}

Level neon_city() {
    return Level{
        .index = 2, .name = "Neon City", .tagline = "a night street circuit: short blocks, long boulevards",
        .theme = THEME, .decor = "city", .build = layout,
        .crates = {{0.05, -5, 3.0, 0.4}, {0.15, 4, 3.0, 0.4}, {0.33, -3, 4.0, 3.0}, {0.48, 6, 3.0, 0.4},
                   {0.55, -6, 3.0, 0.4}, {0.66, 0, 4.0, 3.0}, {0.80, 5, 3.0, 0.4}, {0.84, -4, 3.0, 0.4},
                   {0.93, 3, 3.0, 0.4}},
        .sliders = {{0.08, 1.0}, {0.52, 2.0}, {0.82, 3.5}},
        .pads = {{0.01, 0.0}, {0.47, 0.0}, {0.78, 0.0}},
        .ai_beta = {0.90, 0.935, 0.965},
        .hills = {4.0, 200.0, 260.0, 2.1},
        .ramps = {{0.04, 5.0, 26.0}, {0.55, 6.0, 30.0}, {0.86, 5.0, 26.0}}};
}

}  // namespace ls::circuits
