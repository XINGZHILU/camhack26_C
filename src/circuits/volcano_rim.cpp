// Volcano Rim: round the crater on black rock, embers in the air.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.18, 0.15, 0.14}, {0.24, 0.18, 0.15}}}, .asphalt = {{{0.12, 0.11, 0.11}, {0.17, 0.15, 0.14}}},
    .kerb = {{{0.95, 0.35, 0.05}, {0.15, 0.12, 0.1}}}, .wall = {{{0.3, 0.22, 0.2}, {0.9, 0.3, 0.05}}},
    .line = {1, 0.6, 0.2}, .sky_zenith = {0.12, 0.06, 0.06}, .sky_horizon = {0.6, 0.22, 0.1},
    .sky_ground = {0.2, 0.08, 0.05}, .sun_dir = {-0.6, 0.3, 0.74}, .sun = {0.65, 0.35, 0.2},
    .amb_sky = {0.4, 0.28, 0.25}, .amb_ground = {0.45, 0.2, 0.1}, .fog = {0.45, 0.18, 0.1}, .fog_density = 0.0005,
    .mist_density = 0.0016, .mist_height = 14, .sun_glow = 0.55, .weather = "embers", .grade = {1.08, 0.96, 0.9},
    .bloom = 1};

static Track layout() {
    return Track::spline({{0, -650}, {400, -560}, {620, -300}, {650, 50}, {480, 330}, {500, 560}, {200, 650},
                          {-150, 520}, {-450, 600}, {-650, 350}, {-600, 0}, {-680, -300}, {-400, -560}});
}

Level volcano_rim() {
    return Level{
        .index = 9, .name = "Volcano Rim", .tagline = "round the crater on black rock, embers in the air",
        .theme = THEME, .decor = "desert", .build = layout,
        .crates = {{0.04, -3, 3, 0.4}, {0.12, 3, 3, 0.4}, {0.2, 0, 3, 0.4}, {0.76, 0, 3, 0.4}, {0.86, 5, 4, 3},
                   {0.95, 3, 3, 0.4}},
        .sliders = {{0.764, 0}, {0.816, 1.5}},
        .pads = {{0.02, 0}, {0.26, -5}, {0.93, -5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {10, 120, 150, 0.6},
        .ramps = {{0.2, 20, 150}, {0.5, 6, 28}, {0.65, 24, 160}},
        .branches = {{0.32, 0.51, {{408, 406}, {207, 432}, {42, 541}}},
                     {0.57, 0.73, {{-430, 543}, {-468, 336}, {-594, 204}}}}};
}

}  // namespace ls::circuits
