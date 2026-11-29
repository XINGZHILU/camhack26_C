// Desert Canyon: hairpins and esses: brake before the corners.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.82, 0.62, 0.38}, {0.77, 0.56, 0.33}}}, .asphalt = {{{0.27, 0.24, 0.23}, {0.34, 0.30, 0.28}}},
    .kerb = {{{0.95, 0.85, 0.20}, {0.15, 0.15, 0.15}}}, .wall = {{{0.80, 0.52, 0.30}, {0.62, 0.36, 0.22}}},
    .line = {0.98, 0.90, 0.55}, .sky_zenith = {0.28, 0.36, 0.70}, .sky_horizon = {0.98, 0.72, 0.45},
    .sky_ground = {0.72, 0.42, 0.26}, .sun_dir = {-0.60, 0.30, 0.74}, .sun = {0.75, 0.55, 0.35},
    .amb_sky = {0.55, 0.50, 0.55}, .amb_ground = {0.55, 0.40, 0.28}, .fog = {0.93, 0.70, 0.50}, .fog_density = 0.00035,
    .mist_density = 0.0016, .mist_height = 14.0, .sun_glow = 0.55, .weather = "dust", .grade = {1.06, 0.98, 0.90},
    .bloom = 0.6};

static Track layout() {
    return Track::spline({{450, -300}, {455, 250}, {390, 450}, {200, 500}, {40, 420}, {-120, 470}, {-320, 500},
                          {-450, 500}, {-489, 484}, {-505, 445}, {-489, 406}, {-450, 390}, {-340, 385}, {-250, 320},
                          {-270, 190}, {-380, 110}, {-480, 0}, {-500, -200}, {-420, -370}, {-240, -420}, {-90, -330},
                          {60, -420}, {250, -520}, {420, -480}});
}

Level desert_canyon() {
    return Level{
        .index = 1, .name = "Desert Canyon", .tagline = "hairpins and esses: brake before the corners", .theme = THEME,
        .decor = "desert", .build = layout,
        .crates = {{0.07, 5, 3.0, 0.4}, {0.12, -6, 3.0, 0.4}, {0.25, 0, 4.0, 3.0}, {0.37, -4, 3.0, 0.4},
                   {0.47, 5, 3.0, 0.4}, {0.60, -5, 4.0, 3.0}, {0.72, 3, 3.0, 0.4}, {0.86, -2, 3.0, 0.4}},
        .sliders = {{0.10, 0.5}, {0.39, 2.5}, {0.80, 4.0}},
        .pads = {{0.03, 0.0}, {0.34, 0.0}},
        .ai_beta = {0.90, 0.93, 0.96},
        .hills = {10.0, 130.0, 170.0, 1.3},
        .ramps = {{0.08, 5.0, 24.0}, {0.37, 6.0, 28.0}}};
}

}  // namespace ls::circuits
