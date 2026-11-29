#include "physics/relativity.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>

namespace ls::rel {

double gamma(double speed, double c) {
    double b2 = (speed / c) * (speed / c);
    if (b2 >= 1.0)
        throw std::domain_error("speed " + std::to_string(speed) + " is not below the speed of light " +
                                std::to_string(c));
    return 1.0 / std::sqrt(1.0 - b2);
}

double gamma_v(Vec3 v, double c) { return gamma(vlen(v), c); }
double rapidity(double speed, double c) { return std::atanh(speed / c); }
double speed_from_rapidity(double phi, double c) { return c * std::tanh(phi); }

// Time dilation: while world clocks advance by dt, a moving clock advances by dt / gamma.
double proper_time_step(double dt, double speed, double c) { return dt / gamma(speed, c); }

// Einstein addition of parallel velocities: w = (u + v) / (1 + u v / c^2).
double add_collinear(double u, double v, double c) { return (u + v) / (1.0 + u * v / (c * c)); }

// General 3-D velocity addition u = v (+) u':
//   u = [v + u'/gamma + gamma/(1 + gamma) (v.u') v / c^2] / (1 + v.u'/c^2)
Vec3 add_velocities(Vec3 v, Vec3 u_prime, double c) {
    double vu = vdot(v, u_prime);
    double g = gamma_v(v, c);
    double k = g / (1.0 + g) * vu / (c * c);
    Vec3 num = vadd(vadd(v, vscale(u_prime, 1.0 / g)), vscale(v, k));
    return vscale(num, 1.0 / (1.0 + vu / (c * c)));
}

// Velocity u (measured in S) as measured in a frame moving with v: u' = (-v) (+) u.
Vec3 velocity_in_frame(Vec3 u, Vec3 v, double c) { return add_velocities(vscale(v, -1.0), u, c); }

// Event separation (dt, dx) from S into the frame moving with v (pure boost):
//   t' = gamma (t - v.x / c^2),  x' = x + [(gamma - 1)(v.x)/v^2 - gamma t] v
Event lorentz_boost(double dt, Vec3 dx, Vec3 v, double c) {
    double v2 = vdot(v, v);
    if (v2 == 0.0) return {dt, dx};
    double g = gamma(std::sqrt(v2), c);
    double vx = vdot(v, dx);
    return {g * (dt - vx / (c * c)), vadd(dx, vscale(v, (g - 1.0) * vx / v2 - g * dt))};
}

// Length contraction: the part of dx parallel to v is divided by gamma.
Vec3 contract(Vec3 dx, Vec3 v, double c) {
    double v2 = vdot(v, v);
    if (v2 == 0.0) return dx;
    double g = gamma(std::sqrt(v2), c);
    return vadd(dx, vscale(v, (1.0 / g - 1.0) * vdot(v, dx) / v2));
}

// World time of the event on a point's world line (point at d moving with w) that the
// observer (at the origin, moving with v) calls "now": dt = (v.d / c^2) / (1 - v.w / c^2).
double simultaneity_offset(Vec3 d, Vec3 v, double c, Vec3 w) {
    double c2 = c * c;
    return (vdot(v, d) / c2) / (1.0 - vdot(v, w) / c2);
}

// Light-travel delay: negative root of |d + w dt| = -c dt (the past light cone).
double retarded_offset(Vec3 d, double c, Vec3 w) {
    double c2 = c * c;
    double dw = vdot(d, w);
    double k = c2 - vdot(w, w);
    return (dw - std::sqrt(dw * dw + k * vdot(d, d))) / k;
}

double aberration_cos(double cos_theta, double beta) { return (cos_theta + beta) / (1.0 + beta * cos_theta); }

// D = f_observed / f_emitted = gamma_v (1 - v.n/c) / [gamma_w (1 - w.n/c)], n = -sep/|sep|.
double doppler_factor(Vec3 sep, Vec3 v_obs, Vec3 w_src, double c) {
    Vec3 n = vscale(vnorm(sep), -1.0);
    double gv = gamma_v(v_obs, c), gw = gamma_v(w_src, c);
    return gv * (1.0 - vdot(v_obs, n) / c) / (gw * (1.0 - vdot(w_src, n) / c));
}

double beaming_factor(double D, double exponent) { return std::pow(D, exponent); }

// Doppler colour model (mirrored in the fragment shader): RGB is a coarse spectrum in five
// log-wavelength bins IR, R, G, B, UV; IR/UV hold 60 % of red/blue and fall off beyond.
const double SPECTRAL_BIN = std::log(1.155);

static double spectrum(double k, const RGB& rgb) {
    double ir = 0.6 * rgb[0], uv = 0.6 * rgb[2];
    if (k <= 0.0) return ir * std::exp(0.35 * k);
    if (k >= 4.0) return uv * std::exp(-0.35 * (k - 4.0));
    double bins[5] = {ir, rgb[0], rgb[1], rgb[2], uv};
    int i = int(k);
    return bins[i] + (bins[i + 1] - bins[i]) * (k - i);
}

RGB shift_rgb(RGB rgb, double D) {
    double s = std::log(D) / SPECTRAL_BIN;
    return {spectrum(1.0 - s, rgb), spectrum(2.0 - s, rgb), spectrum(3.0 - s, rgb)};
}

// Where and when the observer perceives a point (same pipeline as the shader).
// light_delay: OPTICAL view (past light cone, boosted into S' when aberration is on).
// otherwise  : MEASURED view (S' "now", contracted when contraction is on).
Observation observe(Vec3 d, Vec3 v, double c, Vec3 w, ObserveFlags f) {
    double dt = f.light_delay ? retarded_offset(d, c, w) : f.simultaneity ? simultaneity_offset(d, v, c, w) : 0.0;
    Vec3 x = vadd(d, vscale(w, dt));
    Vec3 pos = x;
    if (f.light_delay && f.aberration)
        pos = lorentz_boost(dt, x, v, c).x;
    else if (!f.light_delay && f.contraction)
        pos = contract(x, v, c);
    Vec3 emit = f.light_delay ? x : vadd(d, vscale(w, retarded_offset(d, c, w)));
    double D = vdot(emit, emit) > 0.0 ? doppler_factor(emit, v, w, c) : 1.0;
    return {pos, dt, D};
}

// Rapidity grows by a dtau / c under constant proper acceleration.
double rest_frame_dv(double a_proper, double dtau, double c) { return c * std::tanh(a_proper * dtau / c); }

double accelerate(double speed, double a_proper, double dtau, double c) {
    return add_collinear(speed, rest_frame_dv(a_proper, dtau, c), c);
}

Vec3 accelerate_vec(Vec3 v, Vec3 a_proper_vec, double dtau, double c) {
    double a = vlen(a_proper_vec);
    if (a == 0.0) return v;
    return add_velocities(v, vscale(a_proper_vec, rest_frame_dv(a, dtau, c) / a), c);
}

double energy(double m, Vec3 v, double c) { return gamma_v(v, c) * m * c * c; }
double kinetic_energy(double m, Vec3 v, double c) { return (gamma_v(v, c) - 1.0) * m * c * c; }
Vec3 momentum(double m, Vec3 v, double c) { return vscale(v, gamma_v(v, c) * m); }
Vec3 velocity_from_energy_momentum(double E, Vec3 p, double c) { return vscale(p, c * c / E); }

// (E/c, p) transforms like (c t, x).
FourMomentum boost_four_momentum(double E, Vec3 p, Vec3 V, double c) {
    Event e = lorentz_boost(E / (c * c), p, V, c);
    return {e.t * c * c, e.x};
}

// Relativistic collision with restitution, solved in the centre-of-momentum frame.  The
// energy lost for e < 1 leaves as a flash, isotropic in the CM frame.  The normal points
// from body 2 to body 1.  Bodies plus flash conserve E and p exactly.
Collision collide(double m1, Vec3 v1, double m2, Vec3 v2, Vec3 normal, double c, double restitution) {
    double c2 = c * c;
    double E1 = energy(m1, v1, c), E2 = energy(m2, v2, c);
    Vec3 p1 = momentum(m1, v1, c), p2 = momentum(m2, v2, c);
    double E = E1 + E2;
    Vec3 P = vadd(p1, p2);
    Vec3 V = vscale(P, c2 / E);
    Vec3 p1s = boost_four_momentum(E1, p1, V, c).p;
    Vec3 n = vnorm(normal);
    double pn = vdot(p1s, n);
    if (pn >= 0.0) return {v1, v2, {0.0, ZERO}};
    p1s = vsub(p1s, vscale(n, (1.0 + restitution) * pn));
    Vec3 p2s = vscale(p1s, -1.0);
    double ps2 = vdot(p1s, p1s);
    double e1s = std::sqrt((m1 * c2) * (m1 * c2) + ps2 * c2);
    double e2s = std::sqrt((m2 * c2) * (m2 * c2) + ps2 * c2);
    double flash = std::max(0.0, std::sqrt(std::max(E * E - vdot(P, P) * c2, 0.0)) - e1s - e2s);
    Vec3 back = vscale(V, -1.0);
    FourMomentum n1 = boost_four_momentum(e1s, p1s, back, c);
    FourMomentum n2 = boost_four_momentum(e2s, p2s, back, c);
    FourMomentum f = boost_four_momentum(flash, ZERO, back, c);
    return {velocity_from_energy_momentum(n1.E, n1.p, c), velocity_from_energy_momentum(n2.E, n2.p, c), f};
}

Collision elastic_collision(double m1, Vec3 v1, double m2, Vec3 v2, Vec3 normal, double c) {
    return collide(m1, v1, m2, v2, normal, c, 1.0);
}

// Bounce off an infinitely heavy body moving with wall_v; n points from the wall to the body.
Vec3 reflect_off_moving_wall(Vec3 u, Vec3 wall_v, Vec3 normal, double c, double restitution) {
    Vec3 up = velocity_in_frame(u, wall_v, c);
    Vec3 n = vnorm(normal);
    double un = vdot(up, n);
    if (un >= 0.0) return u;
    return add_velocities(wall_v, vsub(up, vscale(n, (1.0 + restitution) * un)), c);
}

}  // namespace ls::rel
