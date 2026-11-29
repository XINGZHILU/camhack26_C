// Skyline Night: downtown blocks under the towers, two ways round.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.05, 0.05, 0.09}, {0.07, 0.06, 0.11}}}, .asphalt = {{{0.1, 0.1, 0.14}, {0.14, 0.13, 0.19}}},
    .kerb = {{{0.98, 0.75, 0.1}, {0.2, 0.4, 0.98}}}, .wall = {{{0.14, 0.13, 0.2}, {0.98, 0.75, 0.1}}},
    .line = {0.98, 0.8, 0.3}, .sky_zenith = {0.01, 0.01, 0.05}, .sky_horizon = {0.12, 0.06, 0.25},
    .sky_ground = {0.04, 0.03, 0.08}, .sun_dir = {0.3, 0.55, 0.78}, .sun = {0.25, 0.28, 0.45},
    .amb_sky = {0.3, 0.3, 0.45}, .amb_ground = {0.18, 0.12, 0.25}, .fog = {0.13, 0.07, 0.24}, .fog_density = 0.0004,
    .night = true, .mist_density = 0.0018, .mist_height = 10, .sun_glow = 0.3, .weather = "",
    .grade = {0.95, 0.97, 1.08}, .bloom = 1.3};

static Track layout() {
    std::vector<Corner> corners{{595, -510, 80}, {595, 510, 80}, {85, 510, 60}, {85, 212, 50}, {-212, 212, 50},
                                {-212, 510, 60}, {-595, 510, 80}, {-595, -170, 70}, {-255, -170, 50}, {-255, -510, 60}};
    return Track::rounded_polygon(corners);
}

Level skyline_night() {
    return Level{
        .index = 12, .name = "Skyline Night", .tagline = "downtown blocks under the towers, two ways round",
        .theme = THEME, .decor = "city", .build = layout,
        .crates = {{0.04, -7, 3, 0.4}, {0.15, 5, 3, 0.4}, {0.43, -3, 3, 0.4}, {0.52, -3, 3, 0.4}, {0.88, 7, 3, 0.4}},
        .sliders = {{0.483, 0}},
        .pads = {{0.05, 0}, {0.43, 5}, {0.87, 5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {4, 200, 260, 0.7},
        .ramps = {{0.1, 20, 160}, {0.45, 6, 30}, {0.75, 5, 26}},
        .branches = {{0.19, 0.38, {{558, 104}, {382, 255}, {269, 463}}},
                     {0.62, 0.81, {{-543, 431}, {-452, 170}, {-517, -94}}}}};
}

}  // namespace ls::circuits
