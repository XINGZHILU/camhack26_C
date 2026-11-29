#pragma once
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <random>

#include "physics/relativity.hpp"

namespace ls::test {

inline constexpr double C = 100.0;

// unittest's assertAlmostEqual: round(a - b, places) == 0, or |a - b| <= delta.
inline bool almost(double a, double b, int places = 7) { return std::abs(a - b) <= 0.5 * std::pow(10.0, -places); }
inline bool within(double a, double b, double delta) { return std::abs(a - b) <= delta; }

inline bool vec_almost(Vec3 a, Vec3 b, double tol = 1e-9) {
    return vlen(vsub(a, b)) < tol * std::max({1.0, vlen(a), vlen(b)});
}

struct Rng {
    std::mt19937_64 gen;
    explicit Rng(unsigned seed) : gen(seed) {}
    double uniform(double a, double b) { return std::uniform_real_distribution<double>(a, b)(gen); }
};

inline Vec3 rand_vel(Rng& rng, double max_beta = 0.99) {
    Vec3 d = vnorm({rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)});
    return vscale(d, rng.uniform(0.0, max_beta) * C);
}

}  // namespace ls::test
