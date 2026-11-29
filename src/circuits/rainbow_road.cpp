// Rainbow Road: a ribbon of light through deep space: mind the edges.
#include "circuits/circuits.hpp"

namespace ls::circuits {

static const Theme THEME{
    .ground = {{{0.02, 0.02, 0.05}, {0.03, 0.02, 0.07}}}, .asphalt = {{{0.2, 0.1, 0.35}, {0.1, 0.25, 0.4}}},
    .kerb = {{{1, 0.25, 0.25}, {0.25, 0.6, 1}}}, .wall = {{{0.95, 0.85, 0.2}, {0.3, 0.95, 0.4}}}, .line = {1, 1, 1},
    .sky_zenith = {0, 0, 0.02}, .sky_horizon = {0.05, 0.02, 0.12}, .sky_ground = {0.01, 0.01, 0.03},
    .sun_dir = {0.3, 0.55, 0.78}, .sun = {0.25, 0.28, 0.45}, .amb_sky = {0.3, 0.3, 0.45},
    .amb_ground = {0.18, 0.12, 0.25}, .fog = {0.04, 0.02, 0.1}, .fog_density = 0.0002, .night = true,
    .mist_density = 0, .mist_height = 10, .sun_glow = 0.3, .weather = "", .grade = {0.95, 0.97, 1.08}, .bloom = 1.6};

static Track layout() {
    return Track::spline({{0, -595}, {552, -578}, {722, -340}, {595, -128}, {298, -85}, {212, 128}, {425, 298},
                          {680, 382}, {595, 595}, {255, 638}, {-85, 510}, {-340, 638}, {-638, 510}, {-722, 212},
                          {-510, 0}, {-722, -255}, {-552, -552}});
}

Level rainbow_road() {
    return Level{
        .index = 15, .name = "Rainbow Road", .tagline = "a ribbon of light through deep space: mind the edges",
        .theme = THEME, .decor = "space", .build = layout,
        .crates = {{0.04, -7, 4, 3}, {0.36, -7, 4, 3}, {0.47, -7, 3, 0.4}, {0.81, -5, 4, 3}, {0.93, -5, 3, 0.4}},
        .sliders = {{0.48, 0}, {0.88, 1.5}},
        .pads = {{0.37, 0}, {0.52, 5}, {0.84, -5}},
        .ai_beta = {0.89, 0.92, 0.95},
        .hills = {6, 180, 220, 1.4},
        .ramps = {{0.2, 22, 160}, {0.4, 6, 30}, {0.7, 24, 170}},
        .branches = {{0.1, 0.25, {{590, -467}, {430, -330}, {373, -170}}},
                     {0.6, 0.78, {{-389, 582}, {-399, 308}, {-486, 100}}}}};
}

}  // namespace ls::circuits
