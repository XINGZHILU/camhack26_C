// Starlight Summit: a night climb to the observatory under the stars.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.1, 0.14, 0.2}, {0.12, 0.16, 0.23}}}, .asphalt = {{{0.1, 0.1, 0.14}, {0.14, 0.13, 0.19}}},
    .kerb = {{{0.8, 0.85, 1}, {0.3, 0.35, 0.7}}}, .wall = {{{0.2, 0.22, 0.32}, {0.6, 0.7, 1}}},
    .line = {0.85, 0.9, 1}, .sky_zenith = {0.01, 0.01, 0.05}, .sky_horizon = {0.12, 0.06, 0.25},
    .sky_ground = {0.04, 0.03, 0.08}, .sun_dir = {0.3, 0.55, 0.78}, .sun = {0.25, 0.28, 0.45},
    .amb_sky = {0.3, 0.3, 0.45}, .amb_ground = {0.18, 0.12, 0.25}, .fog = {0.1, 0.12, 0.25}, .fog_density = 0.0004,
    .night = true, .mist_density = 0.0018, .mist_height = 10, .sun_glow = 0.3, .weather = "snow",
    .grade = {0.95, 0.97, 1.08}, .bloom = 1.1};

static Track layout() {
    return Track::spline({{-800, -500}, {-300, -650}, {200, -500}, {650, -650}, {850, -300}, {600, -50}, {800, 250},
                          {700, 600}, {300, 650}, {0, 400}, {-350, 600}, {-800, 450}, {-650, 100}, {-850, -200}});
}

Level starlight_summit() {
    return Level{
        .index = 14, .name = "Starlight Summit", .tagline = "a night climb to the observatory under the stars",
        .theme = THEME, .decor = "meadow", .build = layout,
        .crates = {{0.04, -5, 3, 0.4}, {0.13, -7, 3, 0.4}, {0.24, -3, 3, 0.4}, {0.35, -5, 4, 3}},
        .sliders = {{0.111, 0}, {0.155, 1.5}},
        .pads = {{0.16, 5}, {0.35, 0}, {0.93, -5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {9, 160, 200, 2.8},
        .ramps = {{0.25, 26, 170}, {0.5, 6, 28}, {0.7, 22, 160}},
        .branches = {{0.46, 0.65, {{739, 341}, {434, 341}, {176, 456}}},
                     {0.72, 0.88, {{-385, 555}, {-464, 349}, {-620, 229}}}}};
}

}  // namespace ls::circuits
