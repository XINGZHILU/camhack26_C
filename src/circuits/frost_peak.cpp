// Frost Peak: a long climb through the snow, then the plunge back down.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.9, 0.92, 0.96}, {0.84, 0.87, 0.92}}}, .asphalt = {{{0.22, 0.23, 0.27}, {0.29, 0.3, 0.34}}},
    .kerb = {{{0.2, 0.45, 0.9}, {0.97, 0.97, 0.99}}}, .wall = {{{0.75, 0.82, 0.92}, {0.2, 0.45, 0.9}}},
    .line = {0.97, 0.97, 0.97}, .sky_zenith = {0.35, 0.5, 0.78}, .sky_horizon = {0.85, 0.9, 0.96},
    .sky_ground = {0.8, 0.84, 0.9}, .sun_dir = {0.35, 0.8, -0.48}, .sun = {0.55, 0.55, 0.58},
    .amb_sky = {0.62, 0.66, 0.74}, .amb_ground = {0.62, 0.65, 0.7}, .fog = {0.86, 0.9, 0.96}, .fog_density = 0.0004,
    .mist_density = 0.002, .mist_height = 8, .sun_glow = 0.4, .weather = "snow", .grade = {0.97, 1, 1.05},
    .bloom = 0.5};

static Track layout() {
    return Track::spline({{-600, -440}, {-160, -480}, {240, -360}, {600, -440}, {680, -200}, {400, -120},
                          {120, -160}, {-80, 0}, {120, 160}, {440, 120}, {680, 240}, {600, 520}, {200, 520},
                          {-160, 400}, {-520, 520}, {-680, 240}, {-520, 0}, {-680, -240}});
}

Level frost_peak() {
    return Level{
        .index = 8, .name = "Frost Peak", .tagline = "a long climb through the snow, then the plunge back down",
        .theme = THEME, .decor = "meadow", .build = layout,
        .crates = {{0.04, 3, 3, 0.4}, {0.16, 0, 3, 0.4}, {0.25, 3, 3, 0.4}, {0.37, 7, 3, 0.4}, {0.67, 3, 4, 3}},
        .sliders = {{0.221, 0}, {0.241, 1.5}, {0.274, 3}},
        .pads = {{0.17, 5}, {0.34, 5}, {0.65, -5}},
        .ai_beta = {0.9, 0.93, 0.96},
        .hills = {8, 170, 200, 1.1},
        .ramps = {{0.3, 28, 180}, {0.45, 5, 26}, {0.7, 20, 150}},
        .branches = {{0.47, 0.6, {{352, 180}, {430, 330}, {612, 398}}},
                     {0.73, 0.92, {{-210, 351}, {-324, 179}, {-469, 42}}}}};
}

}  // namespace ls::circuits
