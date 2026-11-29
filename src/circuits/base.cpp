#include "circuits/base.hpp"

#include <cmath>

namespace ls {

const Track& Level::track() const {
    if (!track_) {
        auto t = std::make_shared<Track>(build());
        t->name = name;
        for (const PadSpec& p : pads) {
            double s = pymod(p.frac * t->length, t->length);
            t->pads.push_back({s, s + 14.0, p.lateral - 3.5, p.lateral + 3.5});
        }
        for (const BranchSpec& b : branches) t->add_branch(b.frac0 * t->length, b.frac1 * t->length, b.via, b.width);
        apply_terrain(*t, hills, ramps);
        track_ = t;
    }
    return *track_;
}

// A bump of height H and radius r has crest curvature 2H/r^2, so it throws a car into the air
// once its proper speed exceeds r sqrt(g / 2H) (about 0.5c on these ramps).
void apply_terrain(Track& track, Hills hills, const std::vector<Ramp>& ramps) {
    struct Spot {
        double x, z, h, r;
    };
    std::vector<Spot> spots;
    for (const Ramp& rp : ramps) {
        Vec3 p = track.point(rp.frac * track.length);
        spots.push_back({p.x, p.z, rp.height, rp.radius});
    }
    double amp = hills.amp, lx = hills.lx, lz = hills.lz, ph = hills.phase;
    track.height = [=](double x, double z) {
        double y = amp * (std::sin(x / lx + ph) * std::sin(z / lz) + 0.4 * std::sin((x + z) / (0.6 * lx) + 2.0 * ph));
        for (const Spot& s : spots) {
            double d2 = (x - s.x) * (x - s.x) + (z - s.z) * (z - s.z);
            if (d2 < 9.0 * s.r * s.r) y += s.h * std::exp(-d2 / (s.r * s.r));
        }
        return y;
    };
    track.height_grad = [=](double x, double z) {
        double k = 0.4 * amp / (0.6 * lx) * std::cos((x + z) / (0.6 * lx) + 2.0 * ph);
        double gx = amp / lx * std::cos(x / lx + ph) * std::sin(z / lz) + k;
        double gz = amp / lz * std::sin(x / lx + ph) * std::cos(z / lz) + k;
        for (const Spot& s : spots) {
            double d2 = (x - s.x) * (x - s.x) + (z - s.z) * (z - s.z);
            if (d2 < 9.0 * s.r * s.r) {
                double e = -2.0 * s.h / (s.r * s.r) * std::exp(-d2 / (s.r * s.r));
                gx += e * (x - s.x);
                gz += e * (z - s.z);
            }
        }
        return P2{gx, gz};
    };
}

}  // namespace ls
