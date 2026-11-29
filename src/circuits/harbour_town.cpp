// Harbour Town: sunny harbour streets that climb away from the quay.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.62, 0.6, 0.56}, {0.56, 0.54, 0.5}}}, .asphalt = {{{0.3, 0.3, 0.32}, {0.36, 0.36, 0.38}}},
    .kerb = {{{0.15, 0.45, 0.85}, {0.96, 0.96, 0.96}}}, .wall = {{{0.9, 0.88, 0.82}, {0.15, 0.45, 0.85}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.2, 0.42, 0.85}, .sky_horizon = {0.72, 0.84, 0.97},
    .sky_ground = {0.25, 0.45, 0.6}, .sun_dir = {0.35, 0.8, -0.48}, .sun = {0.55, 0.52, 0.45},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.4, 0.42, 0.36}, .fog = {0.78, 0.86, 0.95}, .fog_density = 0.0002,
    .mist_density = 0.0008, .mist_height = 8, .sun_glow = 0.4, .weather = "", .grade = {1.02, 1, 0.97},
    .bloom = 0.6};

static Track layout() {
    std::vector<Corner> corners{{600, -500, 70}, {600, 100, 60}, {300, 100, 45}, {300, 450, 60}, {-300, 450, 70},
                                {-300, 150, 45}, {-650, 150, 60}, {-650, -500, 80}};
    return Track::rounded_polygon(corners);
}

Level harbour_town() {
    return Level{
        .index = 5, .name = "Harbour Town", .tagline = "sunny harbour streets that climb away from the quay",
        .theme = THEME, .decor = "city", .build = layout,
        .crates = {{0.04, -5, 3, 0.4}, {0.66, 5, 3, 0.4}, {0.77, -5, 3, 0.4}, {0.85, 3, 3, 0.4}},
        .sliders = {{0.365, 0}, {0.672, 1.5}, {0.876, 3}},
        .pads = {{0.08, -5}, {0.67, -5}, {0.85, -5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {4, 200, 260, 1.7},
        .ramps = {{0.2, 24, 170}, {0.6, 5, 26}, {0.85, 6, 30}},
        .branches = {{0.12, 0.31, {{555, -422}, {474, -200}, {549, 23}}},
                     {0.4, 0.59, {{222, 404}, {0, 324}, {-222, 400}}}}};
}

}  // namespace ls::circuits
