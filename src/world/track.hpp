// Closed race tracks as dense centre-line polylines (engine independent).
//
// Arc length s runs in the racing direction from the start/finish line; "lateral" is the
// signed distance to the right of the direction of travel.  Tracks are built either from a
// polygon with rounded corners (exact arcs and straights) or from a smooth closed
// Catmull-Rom spline, then resampled every `step` units.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "physics/relativity.hpp"

// <windows.h> (pulled in by Asio) defines `near` and `far` as empty macros.
#ifdef near
#undef near
#endif

namespace ls {

using P2 = std::array<double, 2>;     // (x, z)
using Corner = std::array<double, 3>; // (x, z, radius)

struct Pad {
    double s0, s1, lat0, lat1;  // boost pad: arc-length and lateral range
};

struct Projection {
    double s, lateral;
    int seg;
};

class Track {
public:
    explicit Track(const std::vector<P2>& points, double width = 28.0, double wall_gap = 6.0, double step = 2.0,
                   std::string name = "track");
    static Track rounded_polygon(const std::vector<Corner>& corners);
    static Track spline(const std::vector<P2>& control);

    std::string name;
    double width, half_width, wall;  // wall: lateral distance of the barriers
    std::vector<Pad> pads;
    std::function<double(double, double)> height = [](double, double) { return 0.0; };  // terrain
    std::function<P2(double, double)> height_grad = [](double, double) { return P2{0.0, 0.0}; };

    int n = 0;
    std::vector<double> xs, zs, dx, dz, seg_len, il2, cum, tx, tz, curv;
    double length = 0.0;
    std::array<double, 4> bbox{};  // min x, max x, min z, max z

    std::pair<P2, P2> frame(double s) const;  // centre point, unit tangent
    Vec3 point(double s, double lateral = 0.0, double y = 0.0) const;
    double heading(double s, int direction = 1) const;
    Vec3 right(double s) const;
    double curvature(double s) const;
    double max_curvature(double s, double distance) const;
    std::pair<double, double> project(double x, double z) const;
    Projection project_near(double x, double z, int hint) const;  // hint < 0: no hint
    bool near(double x, double z, double radius) const;
    Vec3 lift(Vec3 p) const { return {p.x, p.y + height(p.x, p.z), p.z}; }
    bool on_track(double x, double z, double margin = 1.5) const;
    int pad_at(double s, double lateral) const;

private:
    struct SegResult {
        double d2, t, qx, qz;
    };
    double cell_ = 25.0;
    int max_ring_ = 0;
    std::unordered_map<int64_t, std::vector<int>> grid_;
    static int64_t key(int64_t gx, int64_t gz) { return (gx << 32) ^ (gz & 0xffffffff); }
    void resample(const std::vector<P2>& raw, double step);
    void build_grid(double cell);
    std::pair<int, double> vertex(double s) const;
    SegResult seg_result(double x, double z, int i) const;
    Projection answer(double x, double z, int i, double t, double qx, double qz) const;
};

Track stadium(double straight = 1200.0, double radius = 220.0);

}  // namespace ls
