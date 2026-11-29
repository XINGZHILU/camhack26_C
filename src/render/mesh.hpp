// Procedural geometry built from primitive shapes, merged into a few meshes per level.
//
// Surfaces are subdivided because the relativistic vertex shader moves every vertex
// individually: straight edges become curves under aberration only if they have enough
// vertices along them.  The vertex alpha tells the shader how to light a vertex:
// LIT (sun + ambient), GLOW (emissive: lamps, neon, windows) or SKY (emissive, no fog).
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "physics/relativity.hpp"

namespace ls::render {

inline constexpr double LIT = 1.0, GLOW = 0.5, SKY = 0.25;
using RGBA = std::array<double, 4>;
using RGB3 = std::array<double, 3>;
inline RGBA rgba(RGB3 c, double flag = LIT) { return {c[0], c[1], c[2], flag}; }
RGB3 tint(RGB3 c, double k);

class MeshBuilder {
public:
    std::vector<float> v, n, c;  // xyz, xyz, rgba per vertex
    std::vector<uint32_t> t;

    uint32_t vert(Vec3 p, Vec3 nrm, RGBA col);
    uint32_t vert(Vec3 p, Vec3 nrm, RGB3 col) { return vert(p, nrm, rgba(col)); }
    size_t count() const { return v.size() / 3; }
    void quad(Vec3 p0, Vec3 p1, Vec3 p2, Vec3 p3, RGBA col, Vec3 nrm = {0, 1, 0});
    // Parallelogram o + a*eu + b*ev (a, b in [0, 1]) split into nu x nv quads.
    void patch(Vec3 o, Vec3 eu, Vec3 ev, int nu, int nv, RGBA col, Vec3 nrm);
    // Box (optionally yawed); cols = six colours (+x, -x, +y, -y, +z, -z).
    void box(Vec3 centre, Vec3 size, const std::array<RGBA, 6>& cols, int sub = 2, double yaw = 0.0);
    void box(Vec3 centre, Vec3 size, RGBA col, int sub = 2, double yaw = 0.0) {
        box(centre, size, {col, col, col, col, col, col}, sub, yaw);
    }
    // UV (ellipsoid) sphere with flat-coloured cells; col_fn(lon, lat) -> colour.
    void sphere(Vec3 centre, double r, const std::function<RGBA(int, int)>& col_fn, int seg = 24, int rings = 12,
                bool inward = false, Vec3 scale = {1, 1, 1});
    // Vertical cylinder (or cone frustum with r_top >= 0) standing on `base`.
    void cylinder(Vec3 base, double r, double h, RGBA col, int seg = 10, const RGBA* top = nullptr, double r_top = -1.0);
    // Cylinder along the x axis (a car wheel) with a lighter hub cap on the outside.
    void wheel(Vec3 centre, double r, double width, RGBA col, RGBA hub, int seg = 10);
    void disc(Vec3 centre, Vec3 normal, Vec3 up, double r, RGBA col, int seg = 32);
    void append(const MeshBuilder& other);
};

}  // namespace ls::render
