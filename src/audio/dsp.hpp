// Small DSP building blocks shared by the mixer and the music sequencer.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace ls::audio::dsp {

inline constexpr double TAU = 6.283185307179586;

struct Rng {  // xorshift32 white noise in [-1, 1)
    uint32_t s = 0x9e3779b9u;
    double next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s * (2.0 / 4294967296.0) - 1.0;
    }
};

// Band-limited step correction for a phase t in [0, 1) advancing by dt per sample.
inline double poly_blep(double t, double dt) {
    if (t < dt) {
        t /= dt;
        return t + t - t * t - 1.0;
    }
    if (t > 1.0 - dt) {
        t = (t - 1.0) / dt;
        return t * t + t + t + 1.0;
    }
    return 0.0;
}
inline double saw(double ph, double dt) { return 2.0 * ph - 1.0 - poly_blep(ph, dt); }
inline double pulse(double ph, double dt, double duty) {
    double fall = ph - duty;
    if (fall < 0.0) fall += 1.0;
    return (ph < duty ? 1.0 : -1.0) + poly_blep(ph, dt) - poly_blep(fall, dt);
}
inline double tri(double ph) { return 4.0 * std::abs(ph - 0.5) - 1.0; }
// sin(2 pi ph), polynomial (max error ~0.001).
inline double sine(double ph) {
    double v = 2.0 * (ph - std::floor(ph)) - 1.0, y = 4.0 * v * (1.0 - std::abs(v));
    return -(0.225 * (y * std::abs(y) - y) + y);
}
inline void advance(double& ph, double inc) {
    ph += inc;
    ph -= std::floor(ph);
}

inline double lp_coef(double hz, double rate) { return 1.0 - std::exp(-TAU * std::min(hz, 0.45 * rate) / rate); }
inline double smooth_coef(double seconds, double rate) { return 1.0 - std::exp(-1.0 / (seconds * rate)); }
struct OnePole {
    double y = 0.0;
    double lp(double x, double a) { return y += a * (x - y); }
    double hp(double x, double a) { return x - lp(x, a); }
};

inline double midi_hz(double m) { return 440.0 * std::pow(2.0, (m - 69.0) / 12.0); }
inline double attack(double t, double a) { return t < a ? t / a : 1.0; }

// Equal-power stereo gains for pan -1 (left) .. 1 (right).
inline std::pair<double, double> pan_gains(double pan) {
    double a = (std::clamp(pan, -1.0, 1.0) + 1.0) * TAU / 8.0;
    return {std::cos(a), std::sin(a)};
}

}  // namespace ls::audio::dsp
