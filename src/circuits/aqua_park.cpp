// Aqua Park: poolside promenades between the slides and fountains.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.3, 0.7, 0.72}, {0.26, 0.62, 0.66}}}, .asphalt = {{{0.24, 0.24, 0.26}, {0.31, 0.31, 0.33}}},
    .kerb = {{{0.98, 0.55, 0.1}, {0.2, 0.75, 0.95}}}, .wall = {{{0.98, 0.98, 0.98}, {0.1, 0.6, 0.9}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.1, 0.48, 0.9}, .sky_horizon = {0.72, 0.84, 0.97},
    .sky_ground = {0.2, 0.55, 0.65}, .sun_dir = {0.35, 0.8, -0.48}, .sun = {0.55, 0.52, 0.45},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.4, 0.42, 0.36}, .fog = {0.7, 0.88, 0.95}, .fog_density = 0.0002,
    .mist_density = 0.0012, .mist_height = 8, .sun_glow = 0.4, .weather = "", .grade = {0.98, 1.02, 1.05},
    .bloom = 0.5};

static Track layout() {
    return Track::spline({{0, -450}, {450, -450}, {600, -250}, {450, -50}, {600, 150}, {500, 420}, {200, 500},
                          {0, 300}, {-200, 500}, {-500, 420}, {-600, 150}, {-450, -50}, {-600, -250}, {-450, -450}});
}

Level aqua_park() {
    return Level{
        .index = 6, .name = "Aqua Park", .tagline = "poolside promenades between the slides and fountains",
        .theme = THEME, .decor = "meadow", .build = layout,
        .crates = {{0.04, -5, 3, 0.4}, {0.14, -3, 3, 0.4}, {0.8, -3, 3, 0.4}, {0.91, -5, 3, 0.4}},
        .sliders = {{0.088, 0}, {0.482, 1.5}, {0.804, 3}},
        .pads = {{0.05, 5}, {0.48, 5}, {0.75, -5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {3, 200, 200, 0},
        .ramps = {{0.1, 5, 26}, {0.4, 16, 140}, {0.7, 6, 28}},
        .branches = {{0.24, 0.43, {{482, 107}, {340, 250}, {308, 455}}},
                     {0.52, 0.71, {{-171, 382}, {-333, 255}, {-541, 253}}}}};
}

}  // namespace ls::circuits
