// Dune Raceway: fast sweepers over the dunes, a short cut through the oasis.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.9, 0.75, 0.48}, {0.86, 0.7, 0.43}}}, .asphalt = {{{0.27, 0.24, 0.23}, {0.34, 0.3, 0.28}}},
    .kerb = {{{0.9, 0.3, 0.1}, {0.98, 0.95, 0.85}}}, .wall = {{{0.8, 0.52, 0.3}, {0.62, 0.36, 0.22}}},
    .line = {0.98, 0.9, 0.55}, .sky_zenith = {0.28, 0.36, 0.7}, .sky_horizon = {0.98, 0.85, 0.6},
    .sky_ground = {0.72, 0.42, 0.26}, .sun_dir = {0.5, 0.6, 0.6}, .sun = {0.75, 0.55, 0.35},
    .amb_sky = {0.55, 0.5, 0.55}, .amb_ground = {0.55, 0.4, 0.28}, .fog = {0.93, 0.7, 0.5}, .fog_density = 0.00035,
    .mist_density = 0.0016, .mist_height = 14, .sun_glow = 0.55, .weather = "dust", .grade = {1.06, 0.98, 0.9},
    .bloom = 0.6};

static Track layout() {
    return Track::spline({{-680, -240}, {-480, -480}, {-80, -440}, {240, -520}, {600, -400}, {680, -80}, {480, 80},
                          {200, -40}, {-40, 10}, {-150, 140}, {-40, 270}, {200, 320}, {520, 280}, {640, 480},
                          {240, 560}, {-240, 480}, {-640, 400}, {-560, 80}});
}

Level dune_raceway() {
    return Level{
        .index = 7, .name = "Dune Raceway", .tagline = "fast sweepers over the dunes, a short cut through the oasis",
        .theme = THEME, .decor = "desert", .build = layout,
        .crates = {{0.04, 7, 4, 3}, {0.38, 0, 3, 0.4}, {0.47, 5, 3, 0.4}, {0.54, -3, 3, 0.4}, {0.64, 0, 3, 0.4},
                   {0.72, 5, 4, 3}},
        .sliders = {{0.624, 0}},
        .pads = {{0.03, 0}, {0.49, -5}, {0.67, 5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {12, 140, 160, 2.2},
        .ramps = {{0.25, 20, 150}, {0.5, 6, 28}, {0.75, 18, 140}},
        .branches = {{0.15, 0.34, {{162, -450}, {308, -212}, {576, -59}}},
                     {0.75, 0.94, {{-2, 508}, {-230, 315}, {-507, 177}}}}};
}

}  // namespace ls::circuits
