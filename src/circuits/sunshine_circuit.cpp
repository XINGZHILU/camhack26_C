// Sunshine Circuit: a classic grand prix loop with an infield shortcut.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.36, 0.62, 0.28}, {0.31, 0.55, 0.25}}}, .asphalt = {{{0.24, 0.24, 0.26}, {0.31, 0.31, 0.33}}},
    .kerb = {{{0.95, 0.2, 0.15}, {0.98, 0.98, 0.98}}}, .wall = {{{0.95, 0.85, 0.2}, {0.2, 0.45, 0.9}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.16, 0.45, 0.92}, .sky_horizon = {0.72, 0.84, 0.97},
    .sky_ground = {0.3, 0.45, 0.28}, .sun_dir = {0.35, 0.8, -0.48}, .sun = {0.55, 0.52, 0.45},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.4, 0.42, 0.36}, .fog = {0.76, 0.84, 0.94}, .fog_density = 0.0002,
    .mist_density = 0.0012, .mist_height = 8, .sun_glow = 0.4, .weather = "pollen", .grade = {1.02, 1, 0.97},
    .bloom = 0.55};

static Track layout() {
    return Track::spline({{0, -520}, {420, -520}, {580, -430}, {600, -220}, {470, -80}, {300, -40}, {240, 120},
                          {360, 280}, {380, 460}, {220, 560}, {-120, 560}, {-420, 480}, {-560, 300}, {-520, 80},
                          {-600, -160}, {-560, -380}, {-380, -500}});
}

Level sunshine_circuit() {
    return Level{
        .index = 3, .name = "Sunshine Circuit", .tagline = "a classic grand prix loop with an infield shortcut",
        .theme = THEME, .decor = "meadow", .build = layout,
        .crates = {{0.04, -5, 3, 0.4}, {0.32, -5, 3, 0.4}, {0.4, 5, 3, 0.4}, {0.49, -5, 3, 0.4}, {0.87, 5, 3, 0.4}},
        .sliders = {{0.476, 0}, {0.905, 1.5}},
        .pads = {{0.03, 5}, {0.51, 0}, {0.91, 0}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {5, 180, 240, 0.9},
        .ramps = {{0.3, 18, 150}, {0.62, 5, 26}, {0.85, 14, 130}},
        .branches = {{0.1, 0.29, {{471, -428}, {354, -278}, {349, -131}}},
                     {0.56, 0.75, {{-243, 500}, {-339, 296}, {-480, 134}}}}};
}

}  // namespace ls::circuits
