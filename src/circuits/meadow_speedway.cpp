// Meadow Speedway: long straights: the place to reach 0.99c.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.33, 0.56, 0.27}, {0.29, 0.50, 0.24}}}, .asphalt = {{{0.24, 0.24, 0.26}, {0.31, 0.31, 0.33}}},
    .kerb = {{{0.88, 0.13, 0.10}, {0.96, 0.96, 0.96}}}, .wall = {{{0.85, 0.85, 0.88}, {0.80, 0.18, 0.15}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.20, 0.42, 0.85}, .sky_horizon = {0.72, 0.84, 0.97},
    .sky_ground = {0.30, 0.45, 0.28}, .sun_dir = {0.35, 0.80, -0.48}, .sun = {0.55, 0.52, 0.45},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.40, 0.42, 0.36}, .fog = {0.76, 0.84, 0.94}, .fog_density = 0.0002,
    .mist_density = 0.0012, .mist_height = 8.0, .sun_glow = 0.4, .weather = "pollen", .grade = {1.02, 1.0, 0.97},
    .bloom = 0.5};

Level meadow_speedway() {
    return Level{
        .index = 0, .name = "Meadow Speedway", .tagline = "long straights: the place to reach 0.99c", .theme = THEME,
        .decor = "meadow", .build = [] { return stadium(); },
        .crates = {{0.04, -4, 3.0, 0.4}, {0.09, 6, 3.0, 0.4}, {0.13, -8, 3.0, 0.4}, {0.21, -2, 4.0, 3.0},
                   {0.36, 5, 3.0, 0.4}, {0.42, -7, 3.0, 0.4}, {0.50, 2, 4.0, 3.0}, {0.62, 6, 3.0, 0.4},
                   {0.70, -3, 3.0, 0.4}, {0.83, 4, 4.0, 3.0}, {0.90, -6, 3.0, 0.4}},
        .sliders = {{0.065, 0.0}, {0.29, 1.5}, {0.55, 3.0}, {0.77, 4.5}},
        .pads = {{0.02, 5.0}, {0.44, -5.0}, {0.58, 5.0}, {0.88, -5.0}},
        .hills = {7.0, 160.0, 220.0, 0.4},
        .ramps = {{0.10, 5.0, 26.0}, {0.50, 6.0, 30.0}, {0.75, 4.0, 24.0}}};
}

}  // namespace ls::circuits
