#include "world/track.hpp"

#include <algorithm>
#include <cmath>

namespace ls {
namespace {

P2 unit(double x, double z) {
    double n = std::hypot(x, z);
    return n > 0.0 ? P2{x / n, z / n} : P2{0.0, 1.0};
}

double wrap(double a) { return pymod(a + M_PI, 2.0 * M_PI) - M_PI; }
double dist(P2 a, P2 b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

void line(P2 a, P2 b, std::vector<P2>& out) {
    int m = std::max(1, int(dist(a, b) / 0.5));
    for (int i = 0; i < m; ++i) out.push_back({a[0] + (b[0] - a[0]) * i / m, a[1] + (b[1] - a[1]) * i / m});
}

// Centripetal Catmull-Rom point between p1 and p2 (no cusps or self-loops).
P2 catmull(P2 p0, P2 p1, P2 p2, P2 p3, double u) {
    double t1 = std::sqrt(dist(p0, p1));
    double t2 = t1 + std::sqrt(dist(p1, p2));
    double t3 = t2 + std::sqrt(dist(p2, p3));
    double t = t1 + u * (t2 - t1);
    auto lerp = [t](P2 a, P2 b, double ta, double tb) {
        return P2{((tb - t) * a[0] + (t - ta) * b[0]) / (tb - ta), ((tb - t) * a[1] + (t - ta) * b[1]) / (tb - ta)};
    };
    P2 a1 = lerp(p0, p1, 0.0, t1), a2 = lerp(p1, p2, t1, t2), a3 = lerp(p2, p3, t2, t3);
    P2 b1 = lerp(a1, a2, 0.0, t2), b2 = lerp(a2, a3, t1, t3);
    return lerp(b1, b2, t1, t2);
}

}  // namespace

Track::Track(const std::vector<P2>& points, double width_, double wall_gap, double step, std::string name_)
    : name(std::move(name_)), width(width_), half_width(width_ / 2.0), wall(width_ / 2.0 + wall_gap) {
    resample(points, step);
    build_grid(25.0);
}

// corners: (x, z, radius) in racing order.  Each corner becomes a circular arc tangent to
// both edges; s = 0 is the middle of the edge last -> first.
Track Track::rounded_polygon(const std::vector<Corner>& corners) {
    int n = int(corners.size());
    struct Arc {
        P2 a, centre;
        double r, turn;
        P2 b;
    };
    std::vector<Arc> arcs;
    for (int k = 0; k < n; ++k) {
        const Corner &p = corners[(k + n - 1) % n], &c = corners[k], &q = corners[(k + 1) % n];
        double x = c[0], z = c[1], r = c[2];
        P2 d1 = unit(x - p[0], z - p[1]), d2 = unit(q[0] - x, q[1] - z);
        double turn = std::atan2(d1[0] * d2[1] - d1[1] * d2[0], d1[0] * d2[0] + d1[1] * d2[1]);
        double t = r * std::tan(std::abs(turn) / 2.0);
        P2 a{x - d1[0] * t, z - d1[1] * t};
        double side = turn > 0 ? 1.0 : -1.0;  // centre on the inside of the turn
        P2 centre{a[0] - d1[1] * r * side, a[1] + d1[0] * r * side};
        arcs.push_back({a, centre, r, turn, {x + d2[0] * t, z + d2[1] * t}});
    }
    P2 start{(corners[n - 1][0] + corners[0][0]) / 2.0, (corners[n - 1][1] + corners[0][1]) / 2.0};
    std::vector<P2> pts;
    P2 prev = start;
    for (const Arc& arc : arcs) {
        line(prev, arc.a, pts);
        double a0 = std::atan2(arc.a[1] - arc.centre[1], arc.a[0] - arc.centre[0]);
        int m = std::max(2, int(std::abs(arc.turn) * arc.r / 0.5));
        for (int i = 0; i < m; ++i) {
            double ang = a0 + arc.turn * i / m;
            pts.push_back({arc.centre[0] + arc.r * std::cos(ang), arc.centre[1] + arc.r * std::sin(ang)});
        }
        prev = arc.b;
    }
    line(prev, start, pts);
    return Track(pts);
}

// Closed centripetal Catmull-Rom spline through control points (x, z).
Track Track::spline(const std::vector<P2>& control) {
    int n = int(control.size());
    std::vector<P2> pts;
    for (int k = 0; k < n; ++k) {
        P2 p0 = control[(k + n - 1) % n], p1 = control[k], p2 = control[(k + 1) % n], p3 = control[(k + 2) % n];
        int m = std::max(4, int(dist(p1, p2) / 0.5));
        for (int i = 0; i < m; ++i) pts.push_back(catmull(p0, p1, p2, p3, double(i) / m));
    }
    return Track(pts);
}

void Track::resample(const std::vector<P2>& raw, double step) {
    size_t nr = raw.size();
    std::vector<double> c{0.0};
    for (size_t i = 0; i < nr; ++i) c.push_back(c.back() + dist(raw[i], raw[(i + 1) % nr]));
    double total = c.back();
    n = std::max(16, int(std::lround(total / step)));
    size_t j = 0;
    for (int k = 0; k < n; ++k) {
        double s = total * k / n;
        while (c[j + 1] < s) ++j;
        double f = (s - c[j]) / std::max(c[j + 1] - c[j], 1e-12);
        P2 a = raw[j], b = raw[(j + 1) % nr];
        xs.push_back(a[0] + f * (b[0] - a[0]));
        zs.push_back(a[1] + f * (b[1] - a[1]));
    }
    // Segment i joins vertex i to vertex i+1 (cyclic).
    for (int i = 0; i < n; ++i) {
        dx.push_back(xs[(i + 1) % n] - xs[i]);
        dz.push_back(zs[(i + 1) % n] - zs[i]);
        seg_len.push_back(std::hypot(dx[i], dz[i]));
        il2.push_back(1.0 / (seg_len[i] * seg_len[i]));
    }
    cum = {0.0};
    for (double L : seg_len) cum.push_back(cum.back() + L);
    length = cum.back();
    std::vector<double> heads(n), raw_k(n);
    for (int i = 0; i < n; ++i) heads[i] = std::atan2(dx[i], dz[i]);
    for (int i = 0; i < n; ++i) {
        int p = (i + n - 1) % n;
        P2 t = unit(dx[p] / seg_len[p] + dx[i] / seg_len[i], dz[p] / seg_len[p] + dz[i] / seg_len[i]);
        tx.push_back(t[0]);
        tz.push_back(t[1]);
        raw_k[i] = wrap(heads[i] - heads[p]) / seg_len[i];
    }
    for (int i = 0; i < n; ++i) {
        double sum = 0.0;
        for (int d = -3; d <= 3; ++d) sum += std::abs(raw_k[((i + d) % n + n) % n]);
        curv.push_back(sum / 7.0);
    }
    bbox = {*std::min_element(xs.begin(), xs.end()), *std::max_element(xs.begin(), xs.end()),
            *std::min_element(zs.begin(), zs.end()), *std::max_element(zs.begin(), zs.end())};
}

void Track::build_grid(double cell) {
    cell_ = cell;
    for (int i = 0; i < n; ++i) {
        double x0 = std::min(xs[i], xs[i] + dx[i]), x1 = std::max(xs[i], xs[i] + dx[i]);
        double z0 = std::min(zs[i], zs[i] + dz[i]), z1 = std::max(zs[i], zs[i] + dz[i]);
        for (int64_t gx = int64_t(std::floor(x0 / cell)); gx <= int64_t(std::floor(x1 / cell)); ++gx)
            for (int64_t gz = int64_t(std::floor(z0 / cell)); gz <= int64_t(std::floor(z1 / cell)); ++gz)
                grid_[key(gx, gz)].push_back(i);
    }
    max_ring_ = int(std::max(bbox[1] - bbox[0], bbox[3] - bbox[2]) / cell) + 2;
}

std::pair<int, double> Track::vertex(double s) const {
    s = pymod(s, length);
    int i = int(std::upper_bound(cum.begin(), cum.end(), s) - cum.begin()) - 1;
    i = std::min(i, n - 1);
    return {i, (s - cum[i]) / seg_len[i]};
}

std::pair<P2, P2> Track::frame(double s) const {
    auto [i, f] = vertex(s);
    int j = (i + 1) % n;
    P2 t = unit(tx[i] + f * (tx[j] - tx[i]), tz[i] + f * (tz[j] - tz[i]));
    return {{xs[i] + f * dx[i], zs[i] + f * dz[i]}, t};
}

Vec3 Track::point(double s, double lateral, double y) const {
    auto [p, t] = frame(s);
    return {p[0] + t[1] * lateral, y, p[1] - t[0] * lateral};
}

// Yaw angle psi (forward = (sin psi, 0, cos psi)) of travel at s.
double Track::heading(double s, int direction) const {
    P2 t = frame(s).second;
    return std::atan2(t[0] * direction, t[1] * direction);
}

Vec3 Track::right(double s) const {
    P2 t = frame(s).second;
    return {t[1], 0.0, -t[0]};
}

double Track::curvature(double s) const { return curv[vertex(s).first]; }

// Largest curvature on the next `distance` units (for braking before corners).
double Track::max_curvature(double s, double distance) const {
    int i0 = vertex(s).first;
    int k = std::max(1, int(distance / (length / n)));
    double best = 0.0;
    for (int j = 0; j <= k; j += 2) best = std::max(best, curv[(i0 + j) % n]);
    return best;
}

Track::SegResult Track::seg_result(double x, double z, int i) const {
    double t = ((x - xs[i]) * dx[i] + (z - zs[i]) * dz[i]) * il2[i];
    t = t < 0.0 ? 0.0 : t > 1.0 ? 1.0 : t;
    double qx = xs[i] + t * dx[i], qz = zs[i] + t * dz[i];
    return {(x - qx) * (x - qx) + (z - qz) * (z - qz), t, qx, qz};
}

Projection Track::answer(double x, double z, int i, double t, double qx, double qz) const {
    double L = seg_len[i];
    double lateral = ((x - qx) * dz[i] - (z - qz) * dx[i]) / L;
    return {pymod(cum[i] + t * L, length), lateral, i};
}

std::pair<double, double> Track::project(double x, double z) const {
    Projection p = project_near(x, z, -1);
    return {p.s, p.lateral};
}

// With a hint (the segment found last time for a body that has moved a little) walk along
// the polyline, which is much cheaper than the ring search on the grid.
Projection Track::project_main(double x, double z, int hint, double upto) const {
    if (hint >= 0) {
        int i = hint;
        SegResult best = seg_result(x, z, i);
        for (int step : {1, -1}) {
            while (true) {
                int j = ((i + step) % n + n) % n;
                SegResult r = seg_result(x, z, j);
                if (r.d2 >= best.d2) break;
                i = j;
                best = r;
            }
        }
        if (best.d2 < 900.0) return answer(x, z, i, best.t, best.qx, best.qz);  // close: local = global
    }
    int64_t ci = int64_t(std::floor(x / cell_)), cj = int64_t(std::floor(z / cell_));
    bool found = false;
    SegResult best{};
    int bi = 0;
    auto visit = [&](int64_t gx, int64_t gz) {
        auto it = grid_.find(key(gx, gz));
        if (it == grid_.end()) return;
        for (int i : it->second) {
            if (cum[i] >= upto) continue;
            SegResult r = seg_result(x, z, i);
            if (!found || r.d2 < best.d2) {
                best = r;
                bi = i;
                found = true;
            }
        }
    };
    int64_t rings = max_ring_ + std::max(std::abs(ci), std::abs(cj)) + 1;
    for (int64_t r = 0; r < rings; ++r) {
        if (r == 0) {
            visit(ci, cj);
        } else {  // the square ring of cells at distance r
            for (int64_t a = -r; a <= r; ++a) {
                visit(ci + a, cj - r);
                visit(ci + a, cj + r);
            }
            for (int64_t b = -r + 1; b < r; ++b) {
                visit(ci - r, cj + b);
                visit(ci + r, cj + b);
            }
        }
        if (found && best.d2 <= double(r) * cell_ * double(r) * cell_) break;  // nothing closer further out
    }
    return answer(x, z, bi, best.t, best.qx, best.qz);
}

// True if the centre line passes within `radius` (cheap bounded grid search).
bool Track::near(double x, double z, double radius, double upto) const {
    for (const Branch& b : branches)
        if (b.path->near(x, z, radius, b.len)) return true;
    double r2 = radius * radius;
    int64_t ci = int64_t(std::floor(x / cell_)), cj = int64_t(std::floor(z / cell_));
    int64_t reach = int64_t(radius / cell_) + 1;
    for (int64_t gx = ci - reach; gx <= ci + reach; ++gx)
        for (int64_t gz = cj - reach; gz <= cj + reach; ++gz) {
            auto it = grid_.find(key(gx, gz));
            if (it == grid_.end()) continue;
            for (int i : it->second)
                if ((upto < 0.0 || cum[i] <= upto) && seg_result(x, z, i).d2 <= r2) return true;
        }
    return false;
}

bool Track::on_track(double x, double z, double margin) const {
    return std::abs(project(x, z).second) <= half_width + margin;
}

int Track::pad_at(double s, double lateral) const {
    for (size_t k = 0; k < pads.size(); ++k) {
        const Pad& p = pads[k];
        if (p.lat0 <= lateral && lateral <= p.lat1 && pymod(s - p.s0, length) <= p.s1 - p.s0) return int(k);
    }
    return -1;
}

// The road the point is deepest inside (or, off every road, overshoots least): where a branch
// leaves the main loop the corridors overlap and a car crosses from one into the other.
Projection Track::project_near(double x, double z, int hint) const {
    Projection best = project_main(x, z, hint);
    double depth = wall - std::abs(best.lateral);
    int seg = best.seg;
    for (int k = 0; k < int(branches.size()); ++k) {
        double bw = branches[k].path->wall;
        if (depth >= bw) continue;
        Projection b = branch_projection(k, x, z);
        if (b.route >= 0 && bw - std::abs(b.lateral) > depth) {
            depth = bw - std::abs(b.lateral);
            best = b;
            best.seg = seg;
        }
    }
    return best;
}

Projection Track::branch_projection(int k, double x, double z) const {
    const Branch& b = branches[k];
    if (x < b.bbox[0] || x > b.bbox[1] || z < b.bbox[2] || z > b.bbox[3]) return {0.0, 0.0, -1, -1, 0.0};
    Projection p = b.path->project_main(x, z, -1, b.len);  // not the segment closing the path
    if (p.s < 0.5 || p.s > b.len - 0.5) return {0.0, 0.0, -1, -1, 0.0};  // beyond the fork or the merge
    return {pymod(b.s0 + p.s / b.len * pymod(b.s1 - b.s0, length), length), p.lateral, -1, k, p.s};
}

void Track::add_branch(double s0, double s1, const std::vector<P2>& via, double width_) {
    auto at = [&](double s) {
        Vec3 p = point(s);
        return P2{p.x, p.z};
    };
    std::vector<P2> ctrl{at(s0 - 40.0), at(s0)};
    ctrl.insert(ctrl.end(), via.begin(), via.end());
    ctrl.push_back(at(s1));
    ctrl.push_back(at(s1 + 40.0));
    std::vector<P2> pts;
    for (size_t k = 1; k + 2 < ctrl.size(); ++k) {
        int m = std::max(4, int(dist(ctrl[k], ctrl[k + 1]) / 0.5));
        for (int i = 0; i < m; ++i) pts.push_back(catmull(ctrl[k - 1], ctrl[k], ctrl[k + 1], ctrl[k + 2], double(i) / m));
    }
    pts.push_back(ctrl[ctrl.size() - 2]);
    double open = 0.0;
    for (size_t i = 0; i + 1 < pts.size(); ++i) open += dist(pts[i], pts[i + 1]);
    auto path = std::make_shared<Track>(pts, width_, wall - half_width, 2.0, name + " branch");
    double len = path->length * open / (open + dist(pts.back(), pts.front()));
    // The path is closed by a straight segment back to the fork: ignore its corners.
    int first = 0, last = path->n - 1;
    while (first < path->n - 1 && path->cum[first] < 10.0) ++first;
    while (last > 0 && path->cum[last] > len - 10.0) --last;
    for (int i = 0; i < path->n; ++i) {
        if (path->cum[i] > len) path->curv[i] = 0.0;
        else if (i < first) path->curv[i] = path->curv[first];
        else if (i > last) path->curv[i] = path->curv[last];
    }
    double m = path->wall + 2.0;
    branches.push_back({pymod(s0, length), pymod(s1, length), path, len,
                        {path->bbox[0] - m, path->bbox[1] + m, path->bbox[2] - m, path->bbox[3] + m}});
}

double Track::wall_of(const Projection& p) const { return p.route < 0 ? wall : branches[p.route].path->wall; }
double Track::half_width_of(const Projection& p) const {
    return p.route < 0 ? half_width : branches[p.route].path->half_width;
}
Vec3 Track::right_of(const Projection& p) const { return p.route < 0 ? right(p.s) : branches[p.route].path->right(p.bs); }

std::pair<Vec3, double> Track::along(const Projection& p, double d, double lateral, unsigned take) const {
    if (p.route >= 0) {
        const Branch& b = branches[p.route];
        double t = p.bs + d;
        if (t < 0.0) return {point(b.s0 + t, lateral), heading(b.s0 + t)};
        if (t <= b.len) return {b.path->point(t, lateral), b.path->heading(t)};
        double s = b.s1 + (t - b.len);
        return {point(s, lateral), heading(s)};
    }
    for (int k = 0; k < int(branches.size()) && k < 32; ++k) {
        const Branch& b = branches[k];
        double f = pymod(b.s0 - p.s, length);
        if ((take >> k & 1u) && f <= d) return along(Projection{b.s0, 0.0, -1, k, 0.0}, d - f, lateral);
    }
    return {point(p.s + d, lateral), heading(p.s + d)};
}

// The original oval: two straights joined by semicircles, s = 0 mid right straight.
Track stadium(double straight, double radius) {
    double h = straight / 2.0 + radius;
    return Track::rounded_polygon({{radius, h, radius}, {-radius, h, radius}, {-radius, -h, radius}, {radius, -h, radius}});
}

}  // namespace ls
