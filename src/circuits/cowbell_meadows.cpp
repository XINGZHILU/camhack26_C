// Cowbell Meadows: rolling farmland: crest the hills, split round the barns.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.42, 0.62, 0.25}, {0.37, 0.56, 0.22}}}, .asphalt = {{{0.24, 0.24, 0.26}, {0.31, 0.31, 0.33}}},
    .kerb = {{{0.55, 0.35, 0.2}, {0.95, 0.92, 0.85}}}, .wall = {{{0.6, 0.4, 0.25}, {0.92, 0.9, 0.85}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.2, 0.42, 0.85}, .sky_horizon = {0.8, 0.88, 0.96},
    .sky_ground = {0.3, 0.45, 0.28}, .sun_dir = {-0.4, 0.7, 0.55}, .sun = {0.55, 0.52, 0.45},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.4, 0.42, 0.36}, .fog = {0.76, 0.84, 0.94}, .fog_density = 0.0002,
    .mist_density = 0.0012, .mist_height = 8, .sun_glow = 0.4, .weather = "pollen", .grade = {1.04, 1.01, 0.94},
    .bloom = 0.5};

static Track layout() {
    return Track::spline({{-600, -300}, {-200, -450}, {200, -380}, {520, -480}, {700, -250}, {620, 50}, {700, 330},
                          {500, 520}, {150, 450}, {-100, 560}, {-450, 520}, {-650, 250}, {-520, 0}});
}

Level cowbell_meadows() {
    return Level{
        .index = 4, .name = "Cowbell Meadows", .tagline = "rolling farmland: crest the hills, split round the barns",
        .theme = THEME, .decor = "meadow", .build = layout,
        .crates = {{0.04, 7, 3, 0.4}, {0.13, 5, 4, 3}, {0.5, -3, 3, 0.4}, {0.62, -3, 4, 3}},
        .sliders = {{0.13, 0}, {0.133, 1.5}, {0.519, 3}},
        .pads = {{0.13, 0}, {0.51, 5}, {0.66, 5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {14, 150, 190, 0.3},
        .ramps = {{0.15, 22, 160}, {0.55, 20, 150}, {0.8, 5, 26}},
        .branches = {{0.22, 0.41, {{407, -381}, {462, -194}, {596, -86}}},
                     {0.74, 0.93, {{-371, 500}, {-401, 276}, {-497, 93}}}}};
}

}  // namespace ls::circuits
