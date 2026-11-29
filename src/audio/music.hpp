// Procedural music: a 16-step sequencer playing one looping song per circuit plus a home-screen
// loop.  Songs are chord progressions with step patterns per instrument (bass, arpeggio, lead,
// pad, pluck, drums), all synthesised.  Changing the track fades out, then the new song starts
// from its first bar.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "audio/dsp.hpp"
#include "audio/synth.hpp"

namespace ls::audio {

class Music {
public:
    explicit Music(int rate);
    void set_track(Track t) { want_ = t; }
    Track track() const { return want_; }
    double intensity = 1.0;  // 0 muffled and quiet .. 1 full
    void render(double& l, double& r);  // adds one stereo sample
    static int songs();
    static std::string check();  // "" if every song pattern is well formed

private:
    struct Voice {
        bool on = false;
        int inst = 0, ctl = 0;  // ctl: samples left until the next control update
        double hz = 0, t = 0, gate = 0, gain = 0, gl = 0, gr = 0, echo = 0, duty = 0.5, accent = 1;
        double env = 0, env_step = 0, env2 = 0, env2_step = 0, a1 = 1, hz_now = 0;  // control-rate values
        double ph[3]{};
        dsp::OnePole f1, f2;
        dsp::Rng rng;
        std::array<float, 2048> ks{};  // Karplus-Strong string for plucks
        int ks_n = 0, ks_i = 0;
    };
    int rate_;
    Track cur_ = Track::None, want_ = Track::None;
    double fade_ = 0, level_ = 1, k_level_ = 0, tone_a_ = 1;
    double spp_ = 1, swing_ = 0, next_at_ = 0, fb_ = 0;  // spp: samples per step
    int64_t pos_ = 0, step_ = 0;
    std::vector<Voice> voices_;
    std::vector<float> echo_l_, echo_r_;
    size_t echo_w_ = 0, echo_d_ = 1;
    dsp::OnePole tone_l1_, tone_l2_, tone_r1_, tone_r2_;
    uint32_t seed_ = 1;
    void start(Track t);
    double step_time(int64_t k) const { return double(k) * spp_ + (k % 2 ? swing_ * spp_ : 0.0); }
    void trigger();
    void note(int inst, double midi, double gate, double gain, double pan, double echo, double duty, double accent);
    struct Ctl {
        double env, env2, cut, hz;
        bool done;
    };
    Ctl params(const Voice& v, double t) const;  // envelopes, cutoff and pitch at time t
    double sample(Voice& v);
};

}  // namespace ls::audio
