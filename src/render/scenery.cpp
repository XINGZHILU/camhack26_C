#include "render/scenery.hpp"

#include <cmath>
#include <deque>
#include <map>

namespace ls::render {

static void ribbon(MeshBuilder& mb, const Track& tr, double s0, double s1, double l0, double l1, double y, RGBA col) {
    mb.quad(tr.point(s0, l0, y), tr.point(s1, l0, y), tr.point(s1, l1, y), tr.point(s0, l1, y), col);
}

// Flat ribbon along the track (shared vertices, one row every `step` units).
static void strip(MeshBuilder& mb, const Track& tr, double s0, double s1, const std::vector<double>& lats, double y,
                  RGBA col, double step = 2.0) {
    int n = std::max(1, int(std::lround((s1 - s0) / step))), m = int(lats.size());
    uint32_t base = uint32_t(mb.count());
    for (int i = 0; i <= n; ++i)
        for (double lat : lats) mb.vert(tr.point(s0 + (s1 - s0) * i / n, lat, y), {0, 1, 0}, col);
    for (int i = 0; i < n; ++i)
        for (int j = 0; j < m - 1; ++j) {
            uint32_t k = base + i * m + j;
            mb.t.insert(mb.t.end(), {k, k + m, k + m + 1, k, k + m + 1, k + 1});
        }
}

// Vertical ribbon (barrier face) at a fixed lateral offset; facing = +1 / -1 points the
// normal to the right / left of the direction of travel.
static void vstrip(MeshBuilder& mb, const Track& tr, double s0, double s1, double lat, double y1, RGBA col,
                   double facing, double step = 2.0) {
    int n = std::max(1, int(std::lround((s1 - s0) / step)));
    uint32_t base = uint32_t(mb.count());
    for (int i = 0; i <= n; ++i) {
        double s = s0 + (s1 - s0) * i / n;
        Vec3 r = tr.right(s), nrm{facing * r.x, 0, facing * r.z};
        mb.vert(tr.point(s, lat, 0.0), nrm, col);
        mb.vert(tr.point(s, lat, y1), nrm, col);
    }
    for (int i = 0; i < n; ++i) {
        uint32_t k = base + 2 * i;
        mb.t.insert(mb.t.end(), {k, k + 2, k + 3, k, k + 3, k + 1});
    }
}

// Approximate distance (in tiles) from every ground tile to the track: breadth-first
// search from the tiles the centre line passes through.
static std::map<std::pair<int, int>, int> tile_distance(const Track& tr, double x0, double z0, int nx, int nz, double tile) {
    std::map<std::pair<int, int>, int> dist;
    std::vector<std::pair<int, int>> frontier;
    for (int k = 0; k < int(tr.length / 5.0); ++k) {
        Vec3 p = tr.point(5.0 * k);
        std::pair<int, int> key{int(std::floor((p.x - x0) / tile)), int(std::floor((p.z - z0) / tile))};
        if (dist.emplace(key, 0).second) frontier.push_back(key);
    }
    int d = 0;
    while (!frontier.empty()) {
        ++d;
        std::vector<std::pair<int, int>> nxt;
        for (auto [i, j] : frontier)
            for (int a = -1; a <= 1; ++a)
                for (int b = -1; b <= 1; ++b) {
                    std::pair<int, int> key{i + a, j + b};
                    if (key.first >= 0 && key.first < nx && key.second >= 0 && key.second < nz && dist.emplace(key, d).second)
                        nxt.push_back(key);
                }
        frontier.swap(nxt);
    }
    return dist;
}

std::vector<StaticPart> build_static(const World& world) {
    const Track& tr = *world.track;
    const Level& level = *world.level;
    const Theme& theme = level.theme;
    std::mt19937_64 rng(1000 + level.index);
    double hw = tr.half_width;
    double glow = theme.night ? GLOW : LIT;

    MeshBuilder ground, grid;
    double tile = 20.0;
    auto [bx0, bx1, bz0, bz1] = tr.bbox;
    double x0 = std::floor((bx0 - 500) / tile) * tile, z0 = std::floor((bz0 - 500) / tile) * tile;
    int nx = int((bx1 - bx0 + 1000) / tile) + 1, nz = int((bz1 - bz0 + 1000) / tile) + 1;
    auto tdist = tile_distance(tr, x0, z0, nx, nz, tile);
    for (int i = 0; i < nx; ++i)
        for (int j = 0; j < nz; ++j) {
            double x = x0 + i * tile, z = z0 + j * tile;
            auto it = tdist.find({i, j});
            int dist = it == tdist.end() ? 99 : it->second;
            int sub = dist <= 2 ? 5 : dist <= 9 ? 2 : 1;  // finer mesh near the road
            RGB3 col = tint(theme.ground[(i + j) % 2], uniform(rng, 0.94, 1.06));
            ground.patch({x, 0, z}, {tile, 0, 0}, {0, 0, tile}, sub, sub, rgba(col), {0, 1, 0});
        }
    if (theme.night) {  // glowing city grid on the ground
        RGBA gc = rgba({0.15, 0.25, 0.6}, GLOW);
        for (int k = 0; k <= std::max(nx, nz); k += 3)
            for (int sg = 0; sg < std::max(nx, nz) * 2; ++sg) {
                double a = sg * tile / 2;
                if (k <= nx && a <= nz * tile) {
                    double gx = x0 + k * tile;
                    grid.quad({gx - 0.4, 0.01, z0 + a}, {gx - 0.4, 0.01, z0 + a + tile / 2},
                              {gx + 0.4, 0.01, z0 + a + tile / 2}, {gx + 0.4, 0.01, z0 + a}, gc);
                }
                if (k <= nz && a <= nx * tile) {
                    double gz = z0 + k * tile;
                    grid.quad({x0 + a, 0.01, gz - 0.4}, {x0 + a + tile / 2, 0.01, gz - 0.4},
                              {x0 + a + tile / 2, 0.01, gz + 0.4}, {x0 + a, 0.01, gz + 0.4}, gc);
                }
            }
    }

    MeshBuilder road, marks, props;
    double wall_h = 1.3, wall_t = 0.8;
    // Road, verges, kerbs and barriers of the main loop and of each branch.  Where two roads meet,
    // the pieces of one that lie inside the other's corridor are left out, so the barriers outline
    // the union of the corridors (which is what move_body enforces).
    int hint = -1;
    auto in_branch = [&](const Vec3& p) {
        for (int b = 0; b < int(tr.branches.size()); ++b) {
            Projection q = tr.branch_projection(b, p.x, p.z);
            if (q.route >= 0 && std::abs(q.lateral) < tr.branches[b].path->wall) return true;
        }
        return false;
    };
    auto in_main = [&](const Vec3& p) {
        Projection q = tr.project_near(p.x, p.z, hint);
        hint = q.seg;
        return q.route < 0 && std::abs(q.lateral) < tr.wall;
    };
    auto lay = [&](const Track& path, double len, double y_road, bool branch) {
        double hw = path.half_width, wall = path.wall;
        std::vector<double> lanes;
        for (int k = 0; k < 9; ++k) lanes.push_back(-hw + k * hw / 4.0);
        auto keep = [&](double s, double lat) {
            Vec3 p = path.point(s, lat);
            return branch ? !in_main(p) : !in_branch(p);
        };
        for (int k = 0; k < int(std::ceil(len / 24.0)); ++k) {  // asphalt bands of 24 units act as a ruler
            double s0 = 24.0 * k, s1 = std::min(24.0 * (k + 1), len);
            strip(road, path, s0, s1, lanes, y_road, rgba(theme.asphalt[k % 2]));
        }
        int nseg = int(std::lround(len / 2.0));
        double ds = len / std::max(nseg, 1);
        for (int i = 0; i + 1 < nseg; i += 2) {  // verges, kerbs (4-unit blocks) and the dashed centre line
            double s0 = i * ds, s1 = (i + 2) * ds, sm = (s0 + s1) / 2;
            for (int sgn : {-1, 1}) {
                if (keep(sm, sgn * (hw + 0.8)))
                    strip(marks, path, s0, s1, {sgn * hw, sgn * (hw + 1.6)}, 0.05, rgba(theme.kerb[(i / 2) % 2], glow));
                if (keep(sm, sgn * (hw + wall) / 2))
                    strip(road, path, s0, s1, {sgn * (hw + 1.6), sgn * wall}, 0.02, rgba(tint(theme.ground[0], 0.8)), 4.0);
            }
            if ((i / 2) % 3 == 0 && (!branch || keep(sm, 0.0)))
                strip(marks, path, s0, s1, {-0.3, 0.3}, 0.05, rgba(theme.line, glow));
        }
        double piece = path.branches.empty() && tr.branches.empty() ? 8.0 : 4.0;
        for (int k = 0; k < int(std::ceil(len / piece)); ++k) {  // barriers: inner face, top, outer face
            double s0 = piece * k, s1 = std::min(piece * (k + 1), len);
            RGB3 wcol = theme.wall[int(s0 / 8.0) % 2];
            for (int sgn : {-1, 1}) {
                if (!keep((s0 + s1) / 2, sgn * wall)) continue;
                double a = sgn * wall, b = sgn * (wall + wall_t);
                vstrip(props, path, s0, s1, a, wall_h, rgba(wcol), -sgn);
                strip(props, path, s0, s1, {a, b}, wall_h, theme.night ? rgba(theme.wall[1], GLOW) : rgba(tint(wcol, 1.1)), 4.0);
                vstrip(props, path, s0, s1, b, wall_h, rgba(tint(wcol, 0.8)), sgn);
            }
        }
        for (int k = 0; k < int(len / 40.0); ++k) {  // posts / lamps on the barriers
            double s = k * 40.0;
            for (int sgn : {-1, 1}) {
                if (!keep(s, sgn * wall)) continue;
                Vec3 p = path.point(s, sgn * (wall + wall_t / 2));
                props.box({p.x, wall_h + 1.2, p.z}, {0.45, 2.4, 0.45},
                          rgba(k % 5 ? RGB3{0.85, 0.85, 0.85} : RGB3{0.95, 0.75, 0.1}), 3, path.heading(s));
                if (theme.night) props.box({p.x, wall_h + 2.6, p.z}, {0.9, 0.5, 0.9}, rgba({1.0, 0.85, 0.55}, GLOW), 1);
            }
        }
    };
    lay(tr, tr.length, 0.02, false);
    for (const Branch& b : tr.branches) lay(*b.path, b.len, 0.025, true);
    for (int row = 0; row < 2; ++row)  // chequered start / finish line
        for (int col = 0; col < int(2 * hw / 2.0); ++col) {
            double s0 = row * 2.0, l0 = -hw + col * 2.0;
            ribbon(marks, tr, s0, s0 + 2, l0, l0 + 2, 0.06, rgba((row + col) % 2 ? WHITE : BLACK));
        }
    for (const Pad& p : tr.pads) {  // boost pads: glowing chevrons
        ribbon(marks, tr, p.s0, p.s1, p.lat0, p.lat1, 0.06, rgba({0.05, 0.25, 0.35}, GLOW));
        for (int k = 0; k < 3; ++k) {
            double a = p.s0 + 2.0 + 4.0 * k, m = (p.lat0 + p.lat1) / 2.0;
            for (int side : {-1, 1})
                for (int j = 0; j < 4; ++j) {
                    double f0 = j / 4.0, f1 = (j + 1) / 4.0;
                    double q0 = m + side * f0 * (p.lat1 - p.lat0) / 2, q1 = m + side * f1 * (p.lat1 - p.lat0) / 2;
                    marks.quad(tr.point(a + 2.0 - 1.5 * f0, q0, 0.07), tr.point(a + 2.0 - 1.5 * f1, q1, 0.07),
                               tr.point(a + 0.8 - 1.5 * f1, q1, 0.07), tr.point(a + 0.8 - 1.5 * f0, q0, 0.07),
                               rgba({0.2, 1.0, 0.95}, GLOW));
                }
        }
    }
    for (auto& [pos, right] : world.clocks) {  // clock faces (hands are separate entities), built flat
        double cx = pos.x, cy = pos.y - tr.height(pos.x, pos.z), cz = pos.z;
        Vec3 toward{-right.x, 0, -right.z};
        props.box({cx + right.x * 0.4, cy / 2.0 - 1.5, cz + right.z * 0.4}, {0.5, cy - 3.0, 0.5}, rgba({0.4, 0.4, 0.45}), 4);
        props.disc({cx + right.x * 0.15, cy, cz + right.z * 0.15}, toward, {0, 1, 0}, 3.7, rgba({0.1, 0.1, 0.15}));
        props.disc({cx, cy, cz}, toward, {0, 1, 0}, 3.3, rgba({0.97, 0.97, 0.9}, glow));
        for (int t = 0; t < 12; ++t) {
            double a = 2.0 * M_PI * t / 12.0;
            Vec3 side{toward.z, 0, -toward.x};
            double px = cx + 2.8 * std::sin(a) * side.x + toward.x * 0.06;
            double pz = cz + 2.8 * std::sin(a) * side.z + toward.z * 0.06;
            props.box({px, cy + 2.8 * std::cos(a), pz}, {0.25, 0.25, 0.08}, rgba({0.1, 0.1, 0.1}), 1, std::atan2(right.x, right.z));
        }
    }
    const RGB3 ball[4] = {{0.95, 0.2, 0.2}, {0.95, 0.95, 0.95}, {0.2, 0.4, 0.95}, {0.98, 0.85, 0.15}};
    for (const Vec3& s : world.spheres)  // Terrell "beach balls"
        props.sphere({s.x, s.y - tr.height(s.x, s.z), s.z}, 3.5, [&](int i, int j) { return rgba(ball[(i / 3 + 2 * (j / 6)) % 4]); });

    MeshBuilder decor;
    if (level.decor == "meadow") decor_meadow(decor, tr, theme, rng);
    else if (level.decor == "desert") decor_desert(decor, tr, theme, rng);
    else if (level.decor == "space") decor_space(decor, tr, theme, rng);
    else decor_city(decor, tr, theme, rng);
    MeshBuilder sky = sky_mesh(theme, rng);
    for (MeshBuilder* mb : {&ground, &grid, &road, &marks, &props, &decor}) {  // the terrain lifts every vertex ...
        auto& v = mb->v;
        auto& nrm = mb->n;
        for (size_t k = 0; k < v.size(); k += 3) {
            double x = v[k], z = v[k + 2];
            v[k + 1] += float(tr.height(x, z));
            if (std::abs(nrm[k + 1]) > 0.9) {  // ... and tilts surfaces lying on it
                P2 g = tr.height_grad(x, z);
                double inv = (nrm[k + 1] > 0 ? 1.0 : -1.0) / std::sqrt(g[0] * g[0] + 1.0 + g[1] * g[1]);
                nrm[k] = float(-g[0] * inv);
                nrm[k + 1] = float(inv);
                nrm[k + 2] = float(-g[1] * inv);
            }
        }
    }
    std::vector<StaticPart> parts;
    parts.push_back({std::move(ground)});
    parts.push_back({std::move(road), 2});
    parts.push_back({std::move(marks), 3});
    parts.push_back({std::move(props)});
    parts.push_back({std::move(decor)});
    parts.push_back({std::move(sky)});
    if (!grid.v.empty()) parts.push_back({std::move(grid), 1});
    if (auto w = weather_part(theme, 2000 + level.index)) parts.push_back(std::move(*w));
    return parts;
}

}  // namespace ls::render
