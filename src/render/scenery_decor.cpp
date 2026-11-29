// Level decoration (one style per circuit) and the car mesh.
#include <cmath>
#include <map>

#include "render/scenery.hpp"

namespace ls::render {

static bool is_free(const Track& tr, double x, double z, double clearance) { return !tr.near(x, z, tr.wall + clearance); }

std::vector<Vec3> scatter(const Track& tr, std::mt19937_64& rng, int count, double clearance, double spread, int tries) {
    auto [bx0, bx1, bz0, bz1] = tr.bbox;
    std::vector<Vec3> out;
    for (int n = 0; n < count; ++n)
        for (int k = 0; k < tries; ++k) {
            double x = uniform(rng, bx0 - spread, bx1 + spread), z = uniform(rng, bz0 - spread, bz1 + spread);
            if (is_free(tr, x, z, clearance)) {
                out.push_back({x, 0, z});
                break;
            }
        }
    return out;
}

void decor_meadow(MeshBuilder& mb, const Track& tr, const Theme&, std::mt19937_64& rng) {
    for (Vec3 p : scatter(tr, rng, 140, 12.0)) {  // trees
        double h = uniform(rng, 0.8, 1.4);
        RGB3 green = tint({0.18, 0.45, 0.17}, uniform(rng, 0.8, 1.2));
        mb.cylinder({p.x, 0, p.z}, 0.6 * h, 3.0 * h, rgba({0.42, 0.28, 0.15}), 6);
        mb.cylinder({p.x, 2.5 * h, p.z}, 3.6 * h, 5.5 * h, rgba(green), 8, nullptr, 0.0);
        mb.cylinder({p.x, 5.5 * h, p.z}, 2.6 * h, 4.5 * h, rgba(tint(green, 1.1)), 8, nullptr, 0.0);
    }
    for (int k = 0; k < 13; ++k) {  // grandstand along the start straight
        double s = -60.0 + 10.0 * k;
        for (int row = 0; row < 5; ++row) {
            double lat = tr.wall + 8.0 + 2.2 * row;
            Vec3 p = tr.point(s, lat);
            mb.box({p.x, 0.75 * (row + 1), p.z}, {10.0, 1.5 * (row + 1), 2.2}, rgba({0.55, 0.55, 0.6}), 2, tr.heading(s));
            for (int seat = 0; seat < 4; ++seat) {  // the crowd: random coloured blocks
                Vec3 q = tr.point(s - 3.75 + 2.5 * seat, lat);
                RGB3 col{uniform(rng, 0, 1), uniform(rng, 0, 1), uniform(rng, 0, 1)};
                mb.box({q.x, 1.5 * row + 1.9, q.z}, {1.0, 0.8, 0.8}, rgba(col), 1, tr.heading(s));
            }
        }
        Vec3 p = tr.point(s, tr.wall + 12.4);
        mb.box({p.x, 10.5, p.z}, {10.0, 0.3, 13.0}, rgba({0.85, 0.2, 0.15}), 2, tr.heading(s));
    }
    for (int k = 0; k < 24; ++k) {  // clouds
        double a = uniform(rng, 0, 2 * M_PI), d = uniform(rng, 900, 2600);
        double cx = d * std::cos(a), cy = uniform(rng, 250, 520), cz = d * std::sin(a);
        int puffs = randint(rng, 3, 6);
        for (int i = 0; i < puffs; ++i) {
            double r = uniform(rng, 40, 90);
            Vec3 c{cx + uniform(rng, -90, 90), cy + uniform(rng, -10, 15), cz + uniform(rng, -60, 60)};
            mb.sphere(c, r, [](int, int) { return rgba({0.98, 0.98, 1.0}); }, 10, 6, false, {1.0, 0.45, 0.8});
        }
    }
    struct Tower { double x, z; RGB3 col; };
    for (const Tower& t : {Tower{-650, -900, {0.9, 0.3, 0.2}}, Tower{650, -500, {0.2, 0.6, 0.9}}, Tower{-700, 300, {0.9, 0.8, 0.2}},
                           Tower{700, 700, {0.6, 0.3, 0.9}}, Tower{300, 1250, {0.95, 0.5, 0.1}}})
        if (is_free(tr, t.x, t.z, 30.0))  // distant landmark towers
            mb.box({t.x, 70.0, t.z}, {18.0, 140.0, 18.0},
                   {rgba(t.col), rgba(tint(t.col, 0.7)), rgba(WHITE), rgba(t.col), rgba(tint(t.col, 0.85)), rgba(tint(t.col, 0.6))}, 8);
}

void decor_desert(MeshBuilder& mb, const Track& tr, const Theme&, std::mt19937_64& rng) {
    const RGB3 bands[4] = {{0.72, 0.36, 0.22}, {0.80, 0.48, 0.28}, {0.65, 0.30, 0.20}, {0.86, 0.58, 0.36}};
    for (Vec3 p : scatter(tr, rng, 18, 140.0, 900.0, 60)) {  // mesas
        double r = uniform(rng, 60, 150), h = uniform(rng, 50, 130), y = 0.0;
        for (int k = 0; k < 4; ++k) {
            double hk = h / 4.0;
            RGBA top = rgba(tint(bands[k % 4], 1.15));
            mb.cylinder({p.x, y, p.z}, r * (1.0 - 0.05 * k), hk, rgba(bands[k % 4]), 14, &top, r * (1.0 - 0.05 * (k + 1)));
            y += hk;
        }
    }
    for (Vec3 p : scatter(tr, rng, 70, 6.0, 200.0)) {  // boulders
        double r = uniform(rng, 1.5, 5.0);
        RGBA col = rgba(tint(bands[randint(rng, 0, 3)], uniform(rng, 0.8, 1.0)));
        mb.sphere({p.x, r * 0.4, p.z}, r, [col](int, int) { return col; }, 7, 4, false, {1.0, 0.7, 1.0});
    }
    for (Vec3 p : scatter(tr, rng, 60, 10.0, 350.0)) {  // saguaro cacti
        double h = uniform(rng, 4, 8);
        RGBA green = rgba({0.25, 0.50, 0.25});
        mb.box({p.x, h / 2, p.z}, {0.9, h, 0.9}, green, 3);
        for (int side : {-1, 1}) {
            double arm = uniform(rng, 0.4, 0.7) * h;
            mb.box({p.x + side * 1.1, arm, p.z}, {1.4, 0.7, 0.7}, green, 1);
            mb.box({p.x + side * 1.6, arm + 1.0, p.z}, {0.7, 2.0, 0.7}, green, 1);
        }
    }
}

void decor_city(MeshBuilder& mb, const Track& tr, const Theme&, std::mt19937_64& rng) {
    const RGB3 windows[3] = {{1.0, 0.85, 0.5}, {0.6, 0.9, 1.0}, {1.0, 0.6, 0.9}};
    auto [bx0, bx1, bz0, bz1] = tr.bbox;
    for (int gx = int(bx0 - 400); gx < int(bx1 + 400); gx += 85)  // skyscrapers on a grid
        for (int gz = int(bz0 - 400); gz < int(bz1 + 400); gz += 85) {
            double x = gx + uniform(rng, -12, 12), z = gz + uniform(rng, -12, 12);
            double w = uniform(rng, 24, 48), d = uniform(rng, 24, 48);
            if (uniform(rng, 0, 1) < 0.3 || !is_free(tr, x, z, 12.0 + std::max(w, d) * 0.75)) continue;
            double h = uniform(rng, 0, 1) < 0.8 ? uniform(rng, 25, 160) : uniform(rng, 160, 260);
            mb.box({x, h / 2, z}, {w, h, d}, rgba(tint({0.10, 0.10, 0.15}, uniform(rng, 0.7, 1.3))), 6);
            RGB3 win = windows[randint(rng, 0, 2)];
            const int faces[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (auto& f : faces) {  // lit window bands, a little off the facade
                int nxf = f[0], nzf = f[1];
                double half = nxf ? w / 2 : d / 2, width = nxf ? d : w;
                int cells = std::max(1, int(width / 9));
                auto at = [&](double u, double yy) {
                    return Vec3{x + nxf * (half + 0.05) + (nzf ? u : 0), yy, z + nzf * (half + 0.05) + (nxf ? u : 0)};
                };
                for (int wy = 5; wy < int(h) - 4; wy += 8)
                    for (int wk = 0; wk < cells; ++wk) {
                        if (uniform(rng, 0, 1) < 0.4) continue;
                        double u0 = -width / 2 + 1.5 + wk * (width - 3) / cells, u1 = u0 + (width - 3) / cells - 1.5;
                        mb.quad(at(u0, wy), at(u1, wy), at(u1, wy + 2.6), at(u0, wy + 2.6),
                                rgba(tint(win, uniform(rng, 0.6, 1.1)), GLOW), {double(nxf), 0, double(nzf)});
                    }
            }
            if (uniform(rng, 0, 1) < 0.4)  // red aircraft-warning light on top
                mb.box({x, h + 1.0, z}, {1.5, 2.0, 1.5}, rgba({1.0, 0.15, 0.1}, GLOW), 1);
        }
}

void decor_space(MeshBuilder& mb, const Track& tr, const Theme&, std::mt19937_64& rng) {
    const RGB3 glow[5] = {{1.0, 0.3, 0.3}, {1.0, 0.8, 0.2}, {0.3, 1.0, 0.5}, {0.3, 0.6, 1.0}, {0.8, 0.4, 1.0}};
    auto [bx0, bx1, bz0, bz1] = tr.bbox;
    double cx = (bx0 + bx1) / 2, cz = (bz0 + bz1) / 2, R = std::max(bx1 - bx0, bz1 - bz0) / 2;
    for (int k = 0; k < 9; ++k) {  // planets far beyond the road
        double a = 2 * M_PI * (k + uniform(rng, 0, 0.6)) / 9, d = R + uniform(rng, 500, 1400), r = uniform(rng, 50, 160);
        RGB3 c = tint(glow[k % 5], uniform(rng, 0.5, 0.9));
        RGBA band = rgba(tint(c, 0.6));
        mb.sphere({cx + d * std::cos(a), uniform(rng, 150, 600), cz + d * std::sin(a)}, r,
                  [&](int, int j) { return j % 3 == 1 ? band : rgba(c); });
    }
    for (int n = 0; n < 260; ++n) {  // drifting asteroids and glowing star blocks around the course
        double x = uniform(rng, bx0 - 300, bx1 + 300), z = uniform(rng, bz0 - 300, bz1 + 300);
        double sz = uniform(rng, 4, 18);
        if (!is_free(tr, x, z, 10.0 + sz)) continue;
        double y = uniform(rng, sz, 90);
        if (uniform(rng, 0, 1) < 0.25)
            mb.box({x, y, z}, {sz * 0.4, sz * 0.4, sz * 0.4}, rgba(glow[randint(rng, 0, 4)], GLOW), 1, uniform(rng, 0, 6.3));
        else
            mb.box({x, y, z}, {sz, sz * 0.7, sz * 0.9}, rgba(tint({0.25, 0.22, 0.30}, uniform(rng, 0.7, 1.3))), 3,
                   uniform(rng, 0, 6.3));
    }
}

MeshBuilder car_mesh(RGB3 body) {
    MeshBuilder b;
    RGBA col = rgba(body), dark = rgba(tint(body, 0.55));
    RGBA stripe = rgba(body[0] + body[1] + body[2] < 2.0 ? WHITE : RGB3{0.1, 0.1, 0.1});
    RGBA glass = rgba({0.15, 0.2, 0.28});
    b.box({0, 0.65, -0.2}, {2.3, 0.6, 3.8}, {col, col, col, dark, col, dark}, 4);    // body
    b.box({0, 0.55, 2.05}, {2.1, 0.4, 1.0}, {col, col, col, dark, dark, col}, 3);    // nose
    b.box({0, 1.25, -0.55}, {1.75, 0.6, 1.9}, {glass, glass, col, glass, glass, glass}, 3);
    b.box({0, 0.98, 0.9}, {0.5, 0.04, 1.8}, stripe, 3);                              // bonnet stripe
    for (double x : {-1.16, 1.16}) {
        b.box({x, 0.62, -0.2}, {0.04, 0.12, 3.8}, stripe, 3);                          // side stripes
        b.box({x * 0.6, 1.25, -2.0}, {0.12, 0.6, 0.2}, dark, 1);                       // wing struts
    }
    b.box({0, 1.58, -2.05}, {2.4, 0.08, 0.6}, dark, 2);                              // rear wing
    for (double x : {-0.7, 0.7}) {
        b.box({x, 0.6, 2.56}, {0.5, 0.2, 0.04}, rgba({1.0, 1.0, 0.75}, GLOW), 1);       // headlights
        b.box({x, 0.75, -2.11}, {0.5, 0.18, 0.04}, rgba({1.0, 0.1, 0.1}, GLOW), 1);     // tail lights
    }
    for (double x : {-1.25, 1.25})
        for (double z : {-1.45, 1.45}) b.wheel({x, 0.45, z}, 0.45, 0.45, rgba({0.06, 0.06, 0.06}), rgba({0.6, 0.6, 0.65}));
    return b;
}

// Irregular rock: a sphere whose cells get random shades from the palette.
void lumpy(MeshBuilder& b, Vec3 centre, double r, const std::vector<RGB3>& palette, std::mt19937_64& rng,
           Vec3 scale, int seg, int rings) {
    std::map<std::pair<int, int>, RGBA> shades;
    b.sphere(centre, r, [&](int i, int j) {
        auto it = shades.find({i, j});
        if (it != shades.end()) return it->second;
        RGBA c = rgba(tint(palette[randint(rng, 0, int(palette.size()) - 1)], uniform(rng, 0.85, 1.1)));
        return shades[{i, j}] = c;
    }, seg, rings, false, scale);
}

}  // namespace ls::render
