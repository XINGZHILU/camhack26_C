// Jungle Ruins: twisting through the canopy past the old temple steps.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.16, 0.38, 0.16}, {0.13, 0.33, 0.14}}}, .asphalt = {{{0.24, 0.24, 0.26}, {0.31, 0.31, 0.33}}},
    .kerb = {{{0.8, 0.65, 0.3}, {0.25, 0.2, 0.15}}}, .wall = {{{0.55, 0.52, 0.42}, {0.35, 0.45, 0.25}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.25, 0.45, 0.55}, .sky_horizon = {0.65, 0.78, 0.7},
    .sky_ground = {0.15, 0.3, 0.15}, .sun_dir = {0.35, 0.8, -0.48}, .sun = {0.55, 0.52, 0.45},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.4, 0.42, 0.36}, .fog = {0.62, 0.74, 0.66}, .fog_density = 0.0005,
    .mist_density = 0.003, .mist_height = 12, .sun_glow = 0.4, .weather = "pollen", .grade = {0.98, 1.04, 0.95},
    .bloom = 0.5};

static Track layout() {
    return Track::spline({{0, -550}, {350, -620}, {600, -420}, {520, -180}, {300, -120}, {280, 120}, {520, 220},
                          {600, 480}, {320, 620}, {20, 480}, {-250, 620}, {-560, 480}, {-600, 200}, {-380, 40},
                          {-560, -180}, {-560, -450}, {-300, -600}});
}

Level jungle_ruins() {
    return Level{
        .index = 11, .name = "Jungle Ruins", .tagline = "twisting through the canopy past the old temple steps",
        .theme = THEME, .decor = "meadow", .build = layout,
        .crates = {{0.04, 0, 3, 0.4}, {0.11, -3, 3, 0.4}, {0.21, 3, 3, 0.4}, {0.3, 7, 3, 0.4}, {0.8, 3, 4, 3},
                   {0.91, -3, 3, 0.4}},
        .sliders = {{0.098, 0}},
        .pads = {{0.04, -5}, {0.2, 5}, {0.81, 0}},
        .ai_beta = {0.89, 0.92, 0.95},
        .hills = {9, 130, 160, 1.9},
        .ramps = {{0.35, 18, 140}, {0.6, 5, 26}, {0.9, 5, 26}},
        .branches = {{0.35, 0.51, {{525, 380}, {321, 386}, {193, 496}}},
                     {0.58, 0.77, {{-323, 560}, {-305, 320}, {-352, 128}}}}};
}

}  // namespace ls::circuits
