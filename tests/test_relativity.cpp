// Unit tests for physics/relativity (ported from the Python tests/test_relativity.py).
#include <stdexcept>
#include <vector>

#include "helpers.hpp"

using namespace ls;
using namespace ls::test;
namespace r = ls::rel;

TEST_CASE("gamma known values", "[relativity]") {
    CHECK(almost(r::gamma(0.0, C), 1.0));
    CHECK(almost(r::gamma(0.6 * C, C), 1.25));
    CHECK(almost(r::gamma(0.8 * C, C), 5.0 / 3.0));
    CHECK_THROWS_AS(r::gamma(C, C), std::domain_error);
}

TEST_CASE("collinear addition adds rapidities", "[relativity]") {
    for (auto [u, v] : std::vector<std::pair<double, double>>{{0.5, 0.5}, {0.9, 0.9}, {0.99, -0.3}, {-0.7, 0.2}}) {
        double w = r::add_collinear(u * C, v * C, C);
        CHECK(almost(w / C, std::tanh(std::atanh(u) + std::atanh(v))));
        CHECK(std::abs(w) < C);
    }
    CHECK(almost(r::add_collinear(0.5 * C, 0.5 * C, C), 0.8 * C));
}

TEST_CASE("3d addition properties", "[relativity]") {
    Rng rng(1);
    for (int i = 0; i < 200; ++i) {
        Vec3 v = rand_vel(rng), u = rand_vel(rng);
        Vec3 w = r::add_velocities(v, u, C);
        CHECK(vlen(w) < C);
        CHECK(vec_almost(r::velocity_in_frame(w, v, C), u));
        Vec3 n = vlen(u) > 0 ? vnorm(u) : Vec3{1, 0, 0};
        CHECK(almost(vlen(r::add_velocities(v, vscale(n, C), C)), C, 7));
    }
}

TEST_CASE("3d addition special cases", "[relativity]") {
    Vec3 v{0.6 * C, 0, 0};
    Vec3 w = r::add_velocities(v, {0.5 * C, 0, 0}, C);
    CHECK(almost(w.x, r::add_collinear(0.6 * C, 0.5 * C, C)));
    w = r::add_velocities(v, {0, 0, 0.5 * C}, C);
    CHECK(vec_almost(w, {0.6 * C, 0, 0.5 * C / 1.25}));
}

TEST_CASE("hyperbolic motion", "[relativity]") {
    double a = 30.0, dtau = 1e-3, v = 0, t = 0, x = 0;
    int steps = 8000;
    for (int i = 0; i < steps; ++i) {
        double g_old = r::gamma(v, C);
        double v_new = r::accelerate(v, a, dtau, C);
        double g_new = r::gamma(v_new, C);
        t += 0.5 * (g_old + g_new) * dtau;
        x += 0.5 * (g_old * v + g_new * v_new) * dtau;
        v = v_new;
    }
    double tau = steps * dtau;
    CHECK(almost(v / C, std::tanh(a * tau / C), 10));
    CHECK(almost(t, C / a * std::sinh(a * tau / C), 4));
    CHECK(within(x, C * C / a * (std::cosh(a * tau / C) - 1.0), 1e-3));
    CHECK(v < C);
}

TEST_CASE("proper time step", "[relativity]") { CHECK(almost(r::proper_time_step(10.0, 0.8 * C, C), 6.0)); }

TEST_CASE("interval invariant and inverse", "[relativity]") {
    Rng rng(2);
    for (int i = 0; i < 200; ++i) {
        Vec3 v = rand_vel(rng);
        double dt = rng.uniform(-10, 10);
        Vec3 dx{rng.uniform(-500, 500), 0.0, rng.uniform(-500, 500)};
        auto [tp, xp] = r::lorentz_boost(dt, dx, v, C);
        double s = (C * dt) * (C * dt) - vdot(dx, dx);
        double sp = (C * tp) * (C * tp) - vdot(xp, xp);
        CHECK(within(s, sp, 1e-6 * std::max({1.0, std::abs(s), vdot(dx, dx)})));
        auto [tb, xb] = r::lorentz_boost(tp, xp, vscale(v, -1.0), C);
        CHECK(almost(tb, dt, 7));
        CHECK(vec_almost(xb, dx, 1e-9));
    }
}

TEST_CASE("lorentz 1d form", "[relativity]") {
    auto [tp, xp] = r::lorentz_boost(2.0, {300.0, 1.0, 5.0}, {0.6 * C, 0, 0}, C);
    CHECK(almost(tp, 1.25 * (2.0 - 0.6 * 300.0 / C)));
    CHECK(vec_almost(xp, {1.25 * (300.0 - 0.6 * C * 2.0), 1.0, 5.0}));
}

TEST_CASE("length contraction from simultaneous measurement", "[relativity]") {
    Vec3 v{0, 0, 0.8 * C};
    double L0 = 300.0;
    std::vector<Vec3> ends;
    for (double z : {0.0, L0}) {
        Vec3 d{0, 0, z};
        double dt = r::simultaneity_offset(d, v, C);
        auto [tp, xp] = r::lorentz_boost(dt, d, v, C);
        CHECK(almost(tp, 0.0, 9));
        ends.push_back(xp);
        CHECK(vec_almost(xp, r::contract(d, v, C)));
    }
    CHECK(almost(vlen(vsub(ends[1], ends[0])), L0 / r::gamma(0.8 * C, C)));
}

TEST_CASE("moving rod contracted in world frame", "[relativity]") {
    Vec3 w{0.6 * C, 0, 0};
    double L0 = 200.0, tp = -0.6 * C * L0 / (C * C);
    auto [t, x] = r::lorentz_boost(tp, {L0, 0, 0}, vscale(w, -1.0), C);
    CHECK(almost(t, 0.0, 9));
    CHECK(almost(x.x, L0 / 1.25));
    CHECK(vec_almost(r::contract({L0, 0, 0}, w, C), {L0 / 1.25, 0, 0}));
}

TEST_CASE("simultaneity of synchronised clocks", "[relativity]") {
    Vec3 v{0, 0, 0.9 * C};
    double ahead = r::simultaneity_offset({0, 0, 500.0}, v, C);
    double behind = r::simultaneity_offset({0, 0, -500.0}, v, C);
    double side = r::simultaneity_offset({500.0, 0, 0}, v, C);
    CHECK(almost(ahead, 0.9 * 500.0 / C));
    CHECK(almost(behind, -ahead));
    CHECK(almost(side, 0.0));
}

TEST_CASE("simultaneity of a moving point", "[relativity]") {
    Rng rng(3);
    for (int i = 0; i < 100; ++i) {
        Vec3 v = rand_vel(rng), w = rand_vel(rng);
        Vec3 d{rng.uniform(-300, 300), 0.0, rng.uniform(-300, 300)};
        double dt = r::simultaneity_offset(d, v, C, w);
        CHECK(almost(r::lorentz_boost(dt, vadd(d, vscale(w, dt)), v, C).t, 0.0, 8));
    }
}

TEST_CASE("retarded offset lies on the light cone", "[relativity]") {
    Rng rng(4);
    for (int i = 0; i < 200; ++i) {
        Vec3 w = rand_vel(rng);
        Vec3 d{rng.uniform(-400, 400), rng.uniform(-50, 50), rng.uniform(-400, 400)};
        double dt = r::retarded_offset(d, C, w);
        CHECK(dt <= 0.0);
        CHECK(almost(vlen(vadd(d, vscale(w, dt))), -C * dt, 6));
    }
    CHECK(almost(r::retarded_offset({300, 0, 400}, C), -5.0));
}

TEST_CASE("doppler special cases", "[relativity]") {
    double b = 0.8, k = std::sqrt((1 + b) / (1 - b));
    Vec3 v{0, 0, b * C};
    CHECK(almost(r::doppler_factor({0, 0, 100}, v, ZERO, C), k));
    CHECK(almost(r::doppler_factor({0, 0, -100}, v, ZERO, C), 1 / k));
    double g = r::gamma(b * C, C);
    CHECK(almost(r::doppler_factor({100, 0, 0}, v, ZERO, C), g));
    double cos_s = -b;
    Vec3 sep{100.0 * std::sqrt(1 - cos_s * cos_s), 0.0, 100.0 * cos_s};
    CHECK(almost(r::doppler_factor(sep, v, ZERO, C), 1 / g));
    CHECK(almost(r::doppler_factor({0, 0, 100}, ZERO, {0, 0, -b * C}, C), k));
}

TEST_CASE("doppler depends only on relative motion", "[relativity]") {
    for (double b : {0.3, 0.7, 0.95})
        CHECK(almost(r::doppler_factor({0, 0, 50}, {0, 0, b * C}, ZERO, C),
                     r::doppler_factor({0, 0, 50}, ZERO, {0, 0, -b * C}, C)));
}

TEST_CASE("optical view reproduces the aberration formula", "[relativity]") {
    double b = 0.9;
    Vec3 v{0, 0, b * C};
    for (double theta : {0.3, 1.0, M_PI / 2, 2.5}) {
        Vec3 d{200.0 * std::sin(theta), 0.0, 200.0 * std::cos(theta)};
        auto o = r::observe(d, v, C);
        CHECK(almost(vnorm(o.pos).z, r::aberration_cos(std::cos(theta), b)));
        CHECK(almost(o.dt, -2.0));
        CHECK(almost(o.D, r::doppler_factor(d, v, ZERO, C)));
        CHECK(almost(vlen(o.pos), 200.0 * o.D));
    }
}

TEST_CASE("relativity principle in the optical view", "[relativity]") {
    Rng rng(5);
    for (int i = 0; i < 100; ++i) {
        Vec3 v = rand_vel(rng);
        Vec3 d{rng.uniform(-300, 300), rng.uniform(-30, 30), rng.uniform(-300, 300)};
        auto o1 = r::observe(d, v, C);
        auto o2 = r::observe(r::contract(d, v, C), ZERO, C, vscale(v, -1.0));
        CHECK(vec_almost(o1.pos, o2.pos, 1e-8));
        CHECK(almost(o1.D, o2.D, 8));
    }
}

TEST_CASE("Terrell-Penrose: a sphere's outline stays circular", "[relativity]") {
    double b = 0.95, L = 120.0, rad = 20.0;
    Vec3 v{0, 0, b * C};
    Vec3 centre_dir = vnorm({1.0, 0.0, 0.3}), e1 = vnorm({-0.3, 0.0, 1.0}), e2{0, 1, 0};
    double alpha = std::asin(rad / L);
    std::vector<Vec3> dirs;
    for (int k = 0; k < 12; ++k) {
        double phi = 2 * M_PI * k / 12;
        Vec3 u = vadd(vscale(centre_dir, std::cos(alpha)),
                      vscale(vadd(vscale(e1, std::cos(phi)), vscale(e2, std::sin(phi))), std::sin(alpha)));
        dirs.push_back(vnorm(r::observe(vscale(u, L * std::cos(alpha)), v, C).pos));
    }
    Vec3 a = dirs[0], n1 = vsub(dirs[4], a), n2 = vsub(dirs[8], a);
    Vec3 normal = vnorm({n1.y * n2.z - n1.z * n2.y, n1.z * n2.x - n1.x * n2.z, n1.x * n2.y - n1.y * n2.x});
    for (Vec3 d : dirs) CHECK(almost(vdot(vsub(d, a), normal), 0.0, 9));
}

TEST_CASE("measured view shows contraction and clock offsets", "[relativity]") {
    Vec3 v{0, 0, 0.8 * C};
    auto o = r::observe({0, 0, 300}, v, C, ZERO, {.light_delay = false});
    CHECK(vec_almost(o.pos, {0, 0, 300.0 / r::gamma(0.8 * C, C)}));
    CHECK(almost(o.dt, 0.8 * 300.0 / C));
    o = r::observe({0, 0, 300}, v, C, ZERO, {.light_delay = false, .simultaneity = false, .contraction = false});
    CHECK(vec_almost(o.pos, {0, 0, 300}));
    CHECK(o.dt == 0.0);
}

TEST_CASE("a comoving object shows its rest shape", "[relativity]") {
    Vec3 w{0, 0, 0.9 * C}, rest{1, 2, 8};
    Vec3 d = r::contract(rest, w, C);
    for (bool light : {true, false}) {
        auto o = r::observe(d, w, C, w, {.light_delay = light});
        CHECK(vec_almost(o.pos, rest, 1e-9));
        CHECK(almost(o.D, 1.0));
    }
}

TEST_CASE("doppler colour model", "[relativity]") {
    r::RGB rgb{0.8, 0.5, 0.2};
    auto same = r::shift_rgb(rgb, 1.0);
    for (int i = 0; i < 3; ++i) CHECK(almost(same[i], rgb[i]));
    double step = std::exp(r::SPECTRAL_BIN);
    auto blue = r::shift_rgb(rgb, step), red = r::shift_rgb(rgb, 1 / step);
    r::RGB want_blue{0.6 * 0.8, 0.8, 0.5}, want_red{0.5, 0.2, 0.6 * 0.2};
    for (int i = 0; i < 3; ++i) {
        CHECK(almost(blue[i], want_blue[i], 9));
        CHECK(almost(red[i], want_red[i], 9));
    }
}

TEST_CASE("beaming", "[relativity]") {
    CHECK(almost(r::beaming_factor(2.0), 16.0));
    CHECK(almost(r::beaming_factor(0.5, 3.0), 0.125));
}

TEST_CASE("energy-momentum relation", "[relativity]") {
    Rng rng(6);
    for (int i = 0; i < 100; ++i) {
        double m = rng.uniform(0.1, 5.0);
        Vec3 v = rand_vel(rng);
        double E = r::energy(m, v, C);
        Vec3 p = r::momentum(m, v, C);
        CHECK(within(E * E - vdot(p, p) * C * C, (m * C * C) * (m * C * C), 1e-9 * E * E));
        CHECK(vec_almost(r::velocity_from_energy_momentum(E, p, C), v));
    }
    double b2 = (1.0 / C) * (1.0 / C);
    CHECK(almost(r::kinetic_energy(2.0, {1, 0, 0}, C), 1.0 * (1 + 0.75 * b2 + 0.625 * b2 * b2), 10));
}

static void check_conservation(double m1, Vec3 v1, double m2, Vec3 v2, Vec3 n1, Vec3 n2) {
    double E = r::energy(m1, v1, C) + r::energy(m2, v2, C);
    Vec3 p = vadd(r::momentum(m1, v1, C), r::momentum(m2, v2, C));
    double En = r::energy(m1, n1, C) + r::energy(m2, n2, C);
    Vec3 pn = vadd(r::momentum(m1, n1, C), r::momentum(m2, n2, C));
    CHECK(within(E, En, 1e-9 * E));
    CHECK(vec_almost(p, pn, 1e-9 * E / C));
    CHECK(vlen(n1) < C);
    CHECK(vlen(n2) < C);
}

TEST_CASE("collisions conserve energy and momentum", "[relativity]") {
    Rng rng(7);
    int hits = 0;
    for (int i = 0; i < 300; ++i) {
        double m1 = rng.uniform(0.2, 5.0), m2 = rng.uniform(0.2, 5.0);
        Vec3 v1 = rand_vel(rng, 0.995), v2 = rand_vel(rng, 0.995);
        Vec3 normal = vnorm({rng.uniform(-1, 1), 0.0, rng.uniform(-1, 1)});
        auto out = r::elastic_collision(m1, v1, m2, v2, normal, C);
        hits += !(out.v1 == v1);
        check_conservation(m1, v1, m2, v2, out.v1, out.v2);
    }
    CHECK(hits > 50);
}

TEST_CASE("inelastic collisions conserve four-momentum with the flash", "[relativity]") {
    Rng rng(9);
    for (int i = 0; i < 300; ++i) {
        double m1 = rng.uniform(0.2, 5.0), m2 = rng.uniform(0.2, 5.0), e = rng.uniform(0.0, 1.0);
        Vec3 v1 = rand_vel(rng, 0.995), v2 = rand_vel(rng, 0.995);
        Vec3 n = vnorm({rng.uniform(-1, 1), 0.0, rng.uniform(-1, 1)});
        auto out = r::collide(m1, v1, m2, v2, n, C, e);
        double E0 = r::energy(m1, v1, C) + r::energy(m2, v2, C);
        Vec3 p0 = vadd(r::momentum(m1, v1, C), r::momentum(m2, v2, C));
        double E1 = r::energy(m1, out.v1, C) + r::energy(m2, out.v2, C) + out.flash.E;
        Vec3 p1 = vadd(vadd(r::momentum(m1, out.v1, C), r::momentum(m2, out.v2, C)), out.flash.p);
        CHECK(within(E0, E1, 1e-9 * E0));
        CHECK(vec_almost(p0, p1, 1e-9 * E0 / C));
        CHECK(out.flash.E >= 0.0);
        CHECK(out.flash.E * out.flash.E - vdot(out.flash.p, out.flash.p) * C * C >= -1e-6 * E0 * E0);
        CHECK(vlen(out.v1) < C);
    }
    auto out = r::collide(1.0, {0.8 * C, 0, 0}, 1.0, {-0.8 * C, 0, 0}, {-1, 0, 0}, C, 0.0);
    CHECK(vec_almost(out.v1, ZERO, 1e-9));
    CHECK(almost(out.flash.E, 2 * (r::gamma(0.8 * C, C) - 1.0) * C * C));
}

TEST_CASE("head-on equal masses exchange velocities", "[relativity]") {
    Vec3 v1{0, 0, 0.9 * C}, v2{0, 0, -0.5 * C};
    auto out = r::elastic_collision(1.0, v1, 1.0, v2, {0, 0, -1}, C);
    CHECK(vec_almost(out.v1, v2));
    CHECK(vec_almost(out.v2, v1));
}

TEST_CASE("newtonian limit", "[relativity]") {
    double m1 = 1.0, m2 = 3.0, u = 0.01;
    auto out = r::elastic_collision(m1, {u, 0, 0}, m2, ZERO, {-1, 0, 0}, C);
    CHECK(almost(out.v1.x, (m1 - m2) / (m1 + m2) * u, 8));
    CHECK(almost(out.v2.x, 2 * m1 / (m1 + m2) * u, 8));
}

TEST_CASE("relativistic collision differs from newtonian", "[relativity]") {
    Vec3 v1{0.9 * C, 0, 0};
    auto out = r::elastic_collision(1.0, v1, 0.5, ZERO, {-1, 0, 0}, C);
    CHECK(out.v2.x < C);
    CHECK(out.v2.x > 0.9 * C);
    check_conservation(1.0, v1, 0.5, ZERO, out.v1, out.v2);
}

TEST_CASE("wall reflection", "[relativity]") {
    CHECK(vec_almost(r::reflect_off_moving_wall({30, 0, 40}, ZERO, {-1, 0, 0}, C), {-30, 0, 40}));
    Vec3 out = r::reflect_off_moving_wall({0.5 * C, 0, 0}, {-0.5 * C, 0, 0}, {-1, 0, 0}, C);
    CHECK(std::abs(out.x) < C);
    CHECK(almost(out.x, -r::add_collinear(0.5 * C, r::add_collinear(0.5 * C, 0.5 * C, C), C)));
    out = r::reflect_off_moving_wall({0.02, 0, 0}, {-0.01, 0, 0}, {-1, 0, 0}, C);
    CHECK(almost(out.x, -0.04, 8));
}
