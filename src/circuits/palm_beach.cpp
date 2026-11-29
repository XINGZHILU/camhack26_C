// Palm Beach: a seaside run along the sand, with a boardwalk detour.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.94, 0.86, 0.62}, {0.9, 0.81, 0.57}}}, .asphalt = {{{0.24, 0.24, 0.26}, {0.31, 0.31, 0.33}}},
    .kerb = {{{0.98, 0.45, 0.4}, {0.98, 0.98, 0.95}}}, .wall = {{{0.98, 0.95, 0.85}, {0.15, 0.7, 0.8}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.12, 0.5, 0.92}, .sky_horizon = {0.75, 0.9, 0.98},
    .sky_ground = {0.15, 0.55, 0.75}, .sun_dir = {0.2, 0.75, 0.6}, .sun = {0.65, 0.6, 0.5},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.4, 0.42, 0.36}, .fog = {0.76, 0.84, 0.94}, .fog_density = 0.0002,
    .mist_density = 0.0012, .mist_height = 8, .sun_glow = 0.4, .weather = "", .grade = {1.02, 1, 0.97},
    .bloom = 0.6};

static Track layout() {
    return Track::spline({{-800, -150}, {-500, -350}, {0, -300}, {400, -450}, {750, -250}, {800, 100}, {500, 300},
                          {100, 250}, {-200, 400}, {-600, 350}, {-850, 150}});
}

Level palm_beach() {
    return Level{
        .index = 10, .name = "Palm Beach", .tagline = "a seaside run along the sand, with a boardwalk detour",
        .theme = THEME, .decor = "desert", .build = layout,
        .crates = {{0.04, 0, 3, 0.4}, {0.12, -5, 3, 0.4}, {0.22, -3, 4, 3}, {0.31, 3, 3, 0.4}, {0.4, 7, 3, 0.4},
                   {0.69, -7, 3, 0.4}, {0.78, 0, 4, 3}, {0.9, -3, 3, 0.4}},
        .sliders = {{0.098, 0}, {0.269, 1.5}, {0.322, 3}},
        .pads = {{0.05, 5}, {0.32, 5}, {0.78, 5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {6, 160, 200, 0.2},
        .ramps = {{0.15, 5, 26}, {0.45, 16, 140}, {0.8, 6, 30}},
        .branches = {{0.44, 0.63, {{768, -9}, {544, 81}, {391, 252}}}}};
}

}  // namespace ls::circuits
