// What a circuit is made of: its look (Theme), its layout, obstacles and pads (Level), and
// the terrain under it.  Pure data plus track geometry; render/scenery.cpp turns a level
// into meshes.
#pragma once

#include <array>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "world/track.hpp"

namespace ls {

using Colour = std::array<double, 3>;
using Colours = std::array<Colour, 2>;

struct Theme {
    Colours ground;       // two alternating ground-tile colours
    Colours asphalt;      // two alternating asphalt bands (a ruler for contraction)
    Colours kerb;         // two kerb colours
    Colours wall;         // two barrier colours
    Colour line;          // lane markings
    Colour sky_zenith;
    Colour sky_horizon;
    Colour sky_ground;    // far terrain painted on the lower sky dome
    Colour sun_dir;       // direction towards the sun (or moon)
    Colour sun;           // direct light colour
    Colour amb_sky;       // ambient light from above
    Colour amb_ground;    // ambient light from below
    Colour fog;
    double fog_density;   // per unit of light-travel distance
    bool night = false;   // stars, moon, glowing markings and windows
    double mist_density = 0.0;   // extra ground mist: density at height 0 ...
    double mist_height = 10.0;   // ... falling off as exp(-height / mist_height)
    double sun_glow = 0.5;       // fog brightening when looking towards the sun
    std::string weather;         // particles in the air: "pollen", "dust", "rain", "snow" or "embers"
    Colour grade{1.0, 1.0, 1.0}; // colour grade of the final image
    double bloom = 0.6;          // glow around bright pixels (post-processing)
};

struct CrateSpec {
    double frac, lateral, size, mass;  // lap fraction, lateral, size, mass
};
struct SliderSpec {
    double frac, phase;
};
struct PadSpec {
    double frac, lateral;
};
struct Hills {
    double amp, lx, lz, phase;  // rolling terrain: amplitude, wavelengths x / z, phase
};
struct Ramp {
    double frac, height, radius;  // jump ramp
};

struct BranchSpec {
    double frac0, frac1;   // leaves the main loop at this lap fraction, rejoins at that one
    std::vector<P2> via;   // control points of the alternative route
    double width = 20.0;
};

struct Level {
    int index;
    std::string name;
    std::string tagline;
    Theme theme;
    std::string decor;                 // scenery style: "meadow", "desert" or "city"
    std::function<Track()> build;
    std::vector<CrateSpec> crates;
    std::vector<SliderSpec> sliders;
    std::vector<PadSpec> pads;         // boost pads
    std::array<double, 3> ai_beta{0.93, 0.955, 0.975};  // AI racers' top speeds (fractions of c)
    Hills hills{0.0, 200.0, 200.0, 0.0};
    std::vector<Ramp> ramps;
    std::vector<BranchSpec> branches;

    // Built on first use: the layout plus boost pads and terrain.
    const Track& track() const;
    mutable std::shared_ptr<Track> track_;  // cache (public so Level stays an aggregate)
};

// Height of the ground (and its gradient) at (x, z): rolling hills plus smooth bumps on the track.
void apply_terrain(Track& track, Hills hills, const std::vector<Ramp>& ramps);

}  // namespace ls
