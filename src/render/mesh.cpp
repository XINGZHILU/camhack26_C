#include "render/mesh.hpp"

#include <algorithm>
#include <cmath>

namespace ls::render {

RGB3 tint(RGB3 c, double k) { return {std::min(1.0, c[0] * k), std::min(1.0, c[1] * k), std::min(1.0, c[2] * k)}; }

uint32_t MeshBuilder::vert(Vec3 p, Vec3 nrm, RGBA col) {
    v.insert(v.end(), {float(p.x), float(p.y), float(p.z)});
    n.insert(n.end(), {float(nrm.x), float(nrm.y), float(nrm.z)});
    c.insert(c.end(), {float(col[0]), float(col[1]), float(col[2]), float(col[3])});
    return uint32_t(count() - 1);
}

void MeshBuilder::quad(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, RGBA col, Vec3 nrm) {
    uint32_t i = vert(p0, nrm, col);
    vert(p1, nrm, col);
    vert(p2, nrm, col);
    vert(p3, nrm, col);
    t.insert(t.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
}

void MeshBuilder::patch(Vec3 o, Vec3 eu, Vec3 ev, int nu, int nv, RGBA col, Vec3 nrm) {
    uint32_t base = uint32_t(count());
    for (int j = 0; j <= nv; ++j)
        for (int i = 0; i <= nu; ++i) {
            double a = double(i) / nu, b = double(j) / nv;
            vert(vadd(o, vadd(vscale(eu, a), vscale(ev, b))), nrm, col);
        }
    for (int j = 0; j < nv; ++j)
        for (int i = 0; i < nu; ++i) {
            uint32_t k = base + j * (nu + 1) + i;
            t.insert(t.end(), {k, k + 1, k + nu + 2, k, k + nu + 2, k + nu + 1});
        }
}

void MeshBuilder::box(Vec3 centre, Vec3 size, const std::array<RGBA, 6>& cols, int sub, double yaw) {
    double cy = std::cos(yaw), sy = std::sin(yaw);
    auto rot = [&](Vec3 p) { return Vec3{cy * p.x + sy * p.z, p.y, -sy * p.x + cy * p.z}; };
    double hx = size.x / 2, hy = size.y / 2, hz = size.z / 2;
    struct Face { Vec3 o, eu, ev, n; };
    const Face faces[6] = {{{hx, -hy, -hz}, {0, 0, 2 * hz}, {0, 2 * hy, 0}, {1, 0, 0}},
                           {{-hx, -hy, hz}, {0, 0, -2 * hz}, {0, 2 * hy, 0}, {-1, 0, 0}},
                           {{-hx, hy, -hz}, {2 * hx, 0, 0}, {0, 0, 2 * hz}, {0, 1, 0}},
                           {{-hx, -hy, hz}, {2 * hx, 0, 0}, {0, 0, -2 * hz}, {0, -1, 0}},
                           {{hx, -hy, hz}, {-2 * hx, 0, 0}, {0, 2 * hy, 0}, {0, 0, 1}},
                           {{-hx, -hy, -hz}, {2 * hx, 0, 0}, {0, 2 * hy, 0}, {0, 0, -1}}};
    double big = std::max({size.x, size.y, size.z});
    for (int f = 0; f < 6; ++f) {
        Vec3 o = vadd(rot(faces[f].o), centre), eu = rot(faces[f].eu), ev = rot(faces[f].ev), nn = rot(faces[f].n);
        int nu = std::max(1, int(std::lround(sub * vlen(eu) / big)));
        int nv = std::max(1, int(std::lround(sub * vlen(ev) / big)));
        patch(o, eu, ev, nu, nv, cols[f], nn);
    }
}

void MeshBuilder::sphere(Vec3 centre, double r, const std::function<RGBA(int, int)>& col_fn, int seg, int rings,
                         bool inward, Vec3 scale) {
    double sgn = inward ? -1.0 : 1.0;
    for (int j = 0; j < rings; ++j)
        for (int i = 0; i < seg; ++i) {
            RGBA col = col_fn(i, j);
            uint32_t base = uint32_t(count());
            const int dd[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
            for (auto& d2 : dd) {
                double th = M_PI * (j + d2[1]) / rings - M_PI / 2, ph = 2 * M_PI * (i + d2[0]) / seg;
                Vec3 d{std::cos(th) * std::cos(ph), std::sin(th), std::cos(th) * std::sin(ph)};
                vert({centre.x + r * scale.x * d.x, centre.y + r * scale.y * d.y, centre.z + r * scale.z * d.z},
                     vscale(d, sgn), col);
            }
            t.insert(t.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
        }
}

void MeshBuilder::cylinder(Vec3 base, double r, double h, RGBA col, int seg, const RGBA* top, double r_top) {
    if (r_top < 0) r_top = r;
    double x = base.x, y = base.y, z = base.z;
    for (int i = 0; i < seg; ++i) {
        double a0 = 2 * M_PI * i / seg, a1 = 2 * M_PI * (i + 1) / seg;
        double c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1);
        Vec3 nn{std::cos((a0 + a1) / 2), 0, std::sin((a0 + a1) / 2)};
        int rows = std::max(1, int(h / 6.0));
        for (int k = 0; k < rows; ++k) {
            double f0 = double(k) / rows, f1 = double(k + 1) / rows;
            double ra = r + (r_top - r) * f0, rb = r + (r_top - r) * f1;
            quad({x + ra * c0, y + h * f0, z + ra * s0}, {x + ra * c1, y + h * f0, z + ra * s1},
                 {x + rb * c1, y + h * f1, z + rb * s1}, {x + rb * c0, y + h * f1, z + rb * s0}, col, nn);
        }
        if (r_top > 0)
            quad({x, y + h, z}, {x, y + h, z}, {x + r_top * c1, y + h, z + r_top * s1},
                 {x + r_top * c0, y + h, z + r_top * s0}, top ? *top : col);
    }
}

void MeshBuilder::wheel(Vec3 centre, double r, double width, RGBA col, RGBA hub, int seg) {
    double x = centre.x, y = centre.y, z = centre.z;
    for (int i = 0; i < seg; ++i) {
        double a0 = 2 * M_PI * i / seg, a1 = 2 * M_PI * (i + 1) / seg;
        double p0y = y + r * std::cos(a0), p0z = z + r * std::sin(a0), p1y = y + r * std::cos(a1), p1z = z + r * std::sin(a1);
        Vec3 nn{0, std::cos((a0 + a1) / 2), std::sin((a0 + a1) / 2)};
        quad({x - width / 2, p0y, p0z}, {x + width / 2, p0y, p0z}, {x + width / 2, p1y, p1z}, {x - width / 2, p1y, p1z}, col, nn);
        for (int side : {-1, 1}) {
            double xs = x + side * width / 2;
            quad({xs, y, z}, {xs, y, z}, {xs, p1y, p1z}, {xs, p0y, p0z}, side < 0 ? col : hub, {double(side), 0, 0});
        }
    }
}

void MeshBuilder::disc(Vec3 centre, Vec3 normal, Vec3 up, double r, RGBA col, int seg) {
    Vec3 side{up.y * normal.z - up.z * normal.y, up.z * normal.x - up.x * normal.z, up.x * normal.y - up.y * normal.x};
    uint32_t k = vert(centre, normal, col);
    for (int i = 0; i <= seg; ++i) {
        double a = 2 * M_PI * i / seg;
        vert(vadd(centre, vscale(vadd(vscale(up, std::cos(a)), vscale(side, std::sin(a))), r)), normal, col);
        if (i) t.insert(t.end(), {k, k + i, k + i + 1});
    }
}

void MeshBuilder::append(const MeshBuilder& o) {
    uint32_t base = uint32_t(count());
    v.insert(v.end(), o.v.begin(), o.v.end());
    n.insert(n.end(), o.n.begin(), o.n.end());
    c.insert(c.end(), o.c.begin(), o.c.end());
    for (uint32_t i : o.t) t.push_back(base + i);
}

}  // namespace ls::render
