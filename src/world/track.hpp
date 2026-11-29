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
#include <memory>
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
    double s, lateral;  // s on the main loop (mapped onto it inside a branch); lateral on the road the point is on
    int seg;            // main-loop segment (the hint for the next call)
    int route = -1;     // -1: main loop, k: branches[k]
    double bs = 0.0;    // arc length along the branch
};

class Track;
struct Branch;

class Track {
public:
    explicit Track(const std::vector<P2>& points, double width = 28.0, double wall_gap = 6.0, double step = 2.0,
                   std::string name = "track");
    static Track rounded_polygon(const std::vector<Corner>& corners);
    static Track spline(const std::vector<P2>& control);

    std::string name;
    double width, half_width, wall;  // wall: lateral distance of the barriers
    std::vector<Pad> pads;
    std::vector<Branch> branches;  // alternative routes that leave and rejoin the main loop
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
    bool near(double x, double z, double radius, double upto = -1.0) const;  // upto >= 0: only s <= upto
    Vec3 lift(Vec3 p) const { return {p.x, p.y + height(p.x, p.z), p.z}; }
    bool on_track(double x, double z, double margin = 1.5) const;
    int pad_at(double s, double lateral) const;
    // Open centripetal Catmull-Rom through `via` from main-loop s0 to s1, joining the loop tangentially.
    void add_branch(double s0, double s1, const std::vector<P2>& via, double width = 20.0);
    double wall_of(const Projection& p) const;
    double half_width_of(const Projection& p) const;
    Vec3 right_of(const Projection& p) const;
    // Point (lateral offset) and heading d ahead along the road p is on; on the main loop `take` is a bit mask
    // of the branches to turn into when their fork comes up.
    std::pair<Vec3, double> along(const Projection& p, double d, double lateral, unsigned take = 0) const;
    Projection branch_projection(int k, double x, double z) const;  // route = k, or -1 if off its length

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
    Projection project_main(double x, double z, int hint, double upto = 1e300) const;
};

struct Branch {
    double s0, s1;  // fork and merge on the main loop
    std::shared_ptr<Track> path;  // closed polyline whose first `len` units are the branch
    double len;
    std::array<double, 4> bbox;   // of the branch corridor
};

Track stadium(double straight = 1200.0, double radius = 220.0);

}  // namespace ls
