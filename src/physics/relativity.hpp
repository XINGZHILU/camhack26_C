// Special-relativity toolkit for Lightspeed Racing.
//
// Engine independent so it can be unit-tested on its own.  The vertex/fragment shader in
// render/rel_shader.cpp re-implements observe() and the Doppler colour model in GLSL; keep
// the two in sync.
//
// Conventions
// * World frame S   : the frame in which the track, ground, clocks and scenery are at rest.
// * Observer frame S': the instantaneous rest frame of the player, reached from S by a pure
//   boost with the player's world velocity v (no rotation): the axes of S and S' stay parallel.
// * Vectors are (x, y, z) in the game's y-up axes.
// * The speed of light c is passed explicitly everywhere so the game can change it.
// * Notation: beta = v/c, gamma = 1/sqrt(1 - beta^2), rapidity phi = artanh(beta).
#pragma once

#include <array>
#include <cmath>

namespace ls {

struct Vec3 {
    double x = 0.0, y = 0.0, z = 0.0;
    constexpr Vec3() = default;
    constexpr Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
    double operator[](int i) const { return i == 0 ? x : i == 1 ? y : z; }
    bool operator==(const Vec3&) const = default;
};

inline constexpr Vec3 ZERO{};

inline Vec3 vadd(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 vsub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 vscale(Vec3 a, double s) { return {a.x * s, a.y * s, a.z * s}; }
inline double vdot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline double vlen(Vec3 a) { return std::sqrt(vdot(a, a)); }
inline Vec3 vnorm(Vec3 a) {
    double n = vlen(a);
    return n > 0.0 ? vscale(a, 1.0 / n) : ZERO;
}

// Python-style floored modulo (the result has the sign of b).
inline double pymod(double a, double b) {
    double r = std::fmod(a, b);
    return (r != 0.0 && ((r < 0.0) != (b < 0.0))) ? r + b : r;
}

namespace rel {

// 1. basic kinematics
double gamma(double speed, double c);  // throws std::domain_error for |v| >= c
double gamma_v(Vec3 v, double c);
double rapidity(double speed, double c);
double speed_from_rapidity(double phi, double c);
double proper_time_step(double dt, double speed, double c);

// 2. velocity addition
double add_collinear(double u, double v, double c);
Vec3 add_velocities(Vec3 v, Vec3 u_prime, double c);
Vec3 velocity_in_frame(Vec3 u, Vec3 v, double c);

// 3. Lorentz transformation and consequences
struct Event {
    double t;
    Vec3 x;
};
Event lorentz_boost(double dt, Vec3 dx, Vec3 v, double c);
Vec3 contract(Vec3 dx, Vec3 v, double c);
double simultaneity_offset(Vec3 d, Vec3 v, double c, Vec3 w = ZERO);

// 4. light propagation
double retarded_offset(Vec3 d, double c, Vec3 w = ZERO);
double aberration_cos(double cos_theta, double beta);
double doppler_factor(Vec3 sep, Vec3 v_obs, Vec3 w_src, double c);
double beaming_factor(double D, double exponent = 4.0);

extern const double SPECTRAL_BIN;
using RGB = std::array<double, 3>;
RGB shift_rgb(RGB rgb, double D);

struct Observation {
    Vec3 pos;   // where to draw the point relative to the observer (S' axes)
    double dt;  // world-time offset of the displayed event
    double D;   // Doppler factor of the light from the point
};
struct ObserveFlags {
    bool light_delay = true, simultaneity = true, contraction = true, aberration = true;
};
Observation observe(Vec3 d, Vec3 v, double c, Vec3 w = ZERO, ObserveFlags f = {});

// 5. dynamics
double rest_frame_dv(double a_proper, double dtau, double c);
double accelerate(double speed, double a_proper, double dtau, double c);
Vec3 accelerate_vec(Vec3 v, Vec3 a_proper_vec, double dtau, double c);
double energy(double m, Vec3 v, double c);
double kinetic_energy(double m, Vec3 v, double c);
Vec3 momentum(double m, Vec3 v, double c);
Vec3 velocity_from_energy_momentum(double E, Vec3 p, double c);

// 6. collisions
struct FourMomentum {
    double E;
    Vec3 p;
};
FourMomentum boost_four_momentum(double E, Vec3 p, Vec3 V, double c);
struct Collision {
    Vec3 v1, v2;
    FourMomentum flash;
};
Collision collide(double m1, Vec3 v1, double m2, Vec3 v2, Vec3 normal, double c, double restitution = 1.0);
Collision elastic_collision(double m1, Vec3 v1, double m2, Vec3 v2, Vec3 normal, double c);
Vec3 reflect_off_moving_wall(Vec3 u, Vec3 wall_v, Vec3 normal, double c, double restitution = 1.0);

}  // namespace rel
}  // namespace ls
