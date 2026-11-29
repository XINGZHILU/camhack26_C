// Midnight Docks: rain on the quayside, cranes and containers.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.08, 0.09, 0.11}, {0.1, 0.11, 0.13}}}, .asphalt = {{{0.1, 0.1, 0.14}, {0.14, 0.13, 0.19}}},
    .kerb = {{{0.98, 0.55, 0.05}, {0.15, 0.15, 0.18}}}, .wall = {{{0.2, 0.22, 0.26}, {0.98, 0.55, 0.05}}},
    .line = {0.98, 0.85, 0.4}, .sky_zenith = {0.01, 0.01, 0.05}, .sky_horizon = {0.12, 0.06, 0.25},
    .sky_ground = {0.04, 0.03, 0.08}, .sun_dir = {0.3, 0.55, 0.78}, .sun = {0.25, 0.28, 0.45},
    .amb_sky = {0.3, 0.3, 0.45}, .amb_ground = {0.18, 0.12, 0.25}, .fog = {0.1, 0.12, 0.18}, .fog_density = 0.0004,
    .night = true, .mist_density = 0.0025, .mist_height = 10, .sun_glow = 0.3, .weather = "rain",
    .grade = {0.95, 0.97, 1.08}, .bloom = 1.3};

static Track layout() {
    std::vector<Corner> corners{{500, -650, 70}, {800, -350, 80}, {800, 200, 70}, {450, 200, 50}, {450, 500, 60},
                                {-100, 500, 60}, {-100, 250, 45}, {-500, 250, 60}, {-700, -100, 80}, {-400, -650, 70}};
    return Track::rounded_polygon(corners);
}

Level midnight_docks() {
    return Level{
        .index = 13, .name = "Midnight Docks", .tagline = "rain on the quayside, cranes and containers",
        .theme = THEME, .decor = "city", .build = layout,
        .crates = {{0.04, 7, 3, 0.4}, {0.13, -5, 3, 0.4}, {0.25, -5, 3, 0.4}, {0.9, 0, 4, 3}},
        .sliders = {{0.884, 0}},
        .pads = {{0.05, 0}, {0.32, 5}, {0.9, 5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {3, 200, 260, 2.5},
        .ramps = {{0.3, 16, 140}, {0.55, 5, 26}, {0.8, 6, 30}},
        .branches = {{0.4, 0.58, {{374, 404}, {175, 335}, {-21, 422}}},
                     {0.64, 0.83, {{-392, 190}, {-432, -51}, {-568, -241}}}}};
}

}  // namespace ls::circuits
