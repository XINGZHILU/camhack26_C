#include "audio/synth.hpp"

#include <tuple>

#include "audio/music.hpp"

namespace ls::audio {

using namespace dsp;

double engine_hz(double phi, bool free_rev) {
    const double span = 0.55;  // rapidity per gear
    const int top = 5;
    double x = std::abs(phi) / span;
    int gear = std::min(int(x), top);
    double f = gear == top ? std::min(1.0, (x - top) / 3.0) : x - gear;  // top gear stretches over the rest
    double hz = 58.0 * (1.0 + 0.1 * gear) * (1.0 + 0.9 * f);
    return free_rev ? 1.35 * hz : hz;
}

double sfx_length(Sfx kind) {
    static const double LEN[SFX_KINDS] = {0.3, 0.9, 0.6, 0.45, 0.8, 0.45, 1.2, 1.0, 0.45,
                                          0.5, 1.4, 0.4, 0.35, 0.8, 1.7, 0.26, 0.05};
    return LEN[int(kind)];
}

Mixer::Mixer(int rate_)
    : rate(rate_), music_(std::make_unique<Music>(rate_)), sfx_now_(sfx_gain), hp_a_(lp_coef(150, rate_)),
      roar_a_(lp_coef(900, rate_)), roar_lo_a_(lp_coef(240, rate_)), limit_release_(std::exp(-1.0 / (0.25 * rate_))) {}
Mixer::~Mixer() = default;

void Mixer::set_track(Track t) { music_->set_track(t); }
Track Mixer::track() const { return music_->track(); }

int Mixer::active_sfx() const {
    int n = 0;
    for (const SfxVoice& v : sfx_) n += v.on;
    return n;
}

void Mixer::play(const SfxEvent& e) {
    if (!sfx_on || e.gain <= 0.0) return;
    SfxVoice* v = &sfx_[0];
    for (SfxVoice& s : sfx_) {  // a free voice, else the one closest to its end
        if (!s.on) {
            v = &s;
            break;
        }
        if (s.t / s.len > v->t / v->len) v = &s;
    }
    static uint32_t seed = 1;
    *v = SfxVoice{};
    v->on = true;
    v->kind = e.kind;
    v->len = sfx_length(e.kind);
    v->gain = e.gain;
    std::tie(v->gl, v->gr) = pan_gains(e.pan);
    v->pitch = std::clamp(e.pitch, 0.2, 5.0);
    v->rng.s = 0x9e3779b9u ^ (seed++ * 2654435761u);
}

// One sample of a sound effect; t runs from 0 to its length.
double Mixer::sfx_sample(SfxVoice& v) {
    const double t = v.t, p = v.pitch, R = rate;
    auto osc = [&](int i, double hz) {
        advance(v.ph[i], hz / R);
        return v.ph[i];
    };
    switch (v.kind) {
        case Sfx::Beep: {  // countdown
            double hz = 660 * p, ph = osc(0, hz);
            return (0.75 * sine(ph) + 0.2 * pulse(ph, hz / R, 0.5)) * attack(t, 0.004) * std::exp(-12 * t) * 0.5;
        }
        case Sfx::Go: {
            double a = osc(0, 880 * p), b = osc(1, 1320 * p);
            return (0.5 * sine(a) + 0.35 * sine(b) + 0.12 * pulse(a, 880 * p / R, 0.5)) * attack(t, 0.004) *
                   std::exp(-3.5 * t) * 0.55;
        }
        case Sfx::Boost: {  // rising whoosh
            double u = std::min(t / 0.45, 1.0), hz = 180 * p * std::pow(6.0, u), ph = osc(0, hz);
            double tone = v.f1.lp(saw(ph, hz / R), lp_coef(600 + 4000 * u, R));
            double air = v.f2.lp(v.rng.next(), lp_coef(400 + 5000 * u, R));
            return (0.5 * tone + 0.6 * air) * attack(t, 0.03) * std::pow(std::max(0.0, 1 - t / 0.6), 1.5) * 0.8;
        }
        case Sfx::Wall: {  // thump
            double body = sine(osc(0, (40 + 55 * std::exp(-25 * t)) * p)) * std::exp(-11 * t);
            double hit = v.f1.lp(v.rng.next(), lp_coef(1200, R)) * std::exp(-40 * t);
            return (0.9 * body + 1.4 * hit) * 0.7;
        }
        case Sfx::Crash: {  // crunch with a metallic ring
            double noise = v.f1.lp(v.rng.next(), lp_coef(300 + 3500 * std::exp(-4 * t), R)) * std::exp(-5.5 * t);
            double metal = (sine(osc(0, 540 * p)) + 0.7 * sine(osc(1, 831 * p)) + 0.5 * sine(osc(2, 1247 * p))) * std::exp(-7 * t);
            double thump = sine(osc(3, 60 * p)) * std::exp(-15 * t);
            return (1.6 * noise + 0.22 * metal + 0.6 * thump) * 0.6;
        }
        case Sfx::Pickup: {  // arpeggio up
            static const int notes[4] = {84, 88, 91, 96};
            int i = std::min(3, int(t / 0.055));
            double ti = t - 0.055 * i, hz = midi_hz(notes[i]) * p;
            return pulse(osc(0, hz), hz / R, 0.25) * attack(ti, 0.002) * std::exp(-(i == 3 ? 7.0 : 20.0) * ti) * 0.35;
        }
        case Sfx::Shard: {  // glassy bell
            double hz = 1568 * p;
            double x = sine(osc(0, hz)) + 0.45 * sine(osc(1, 2.76 * hz)) + 0.2 * sine(osc(2, 5.4 * hz));
            return x * attack(t, 0.002) * std::exp(-4.5 * t) * 0.28;
        }
        case Sfx::Rocket: {  // ignition (the burn itself is the continuous roar)
            double roar = v.f1.lp(v.rng.next(), lp_coef(800, R)) * std::exp(-3 * t);
            double boom = sine(osc(0, (35 + 25 * std::exp(-6 * t)) * p)) * std::exp(-4 * t);
            return (2.0 * roar + 0.8 * boom) * attack(t, 0.01) * 0.6;
        }
        case Sfx::Photon: {  // falling "pew"
            double hz = 2600 * p * std::pow(0.1, std::min(t / 0.32, 1.0)), ph = osc(0, hz);
            return (0.7 * sine(ph) + 0.25 * saw(ph, hz / R)) * attack(t, 0.003) * std::exp(-7 * t) * 0.7;
        }
        case Sfx::Zap: {  // hit by a photon
            double hz = 90 * p, buzz = pulse(osc(0, hz), hz / R, 0.5) * (0.5 + 0.5 * sine(osc(1, 33)));
            double hiss = v.f1.hp(v.rng.next(), lp_coef(2000, R));
            return (0.5 * buzz + 0.35 * hiss) * attack(t, 0.003) * std::exp(-6 * t) * 0.6;
        }
        case Sfx::Armour: {  // shimmering chord
            static const int notes[4] = {57, 64, 69, 76};
            double x = 0;
            for (int i = 0; i < 4; ++i) x += sine(osc(i, midi_hz(notes[i]) * p));
            return x * 0.25 * (0.75 + 0.25 * sine(11 * t)) * attack(t, 0.08) * std::exp(-2.2 * t) * 0.7;
        }
        case Sfx::Launch: {
            double air = v.f1.lp(v.rng.next(), lp_coef(300 + 2500 * t / 0.4, R));
            return air * std::sin(TAU / 2 * std::min(t / 0.4, 1.0)) * 0.9;
        }
        case Sfx::Land: {
            double body = sine(osc(0, (45 + 50 * std::exp(-14 * t)) * p)) * std::exp(-10 * t);
            double dust = v.f1.lp(v.rng.next(), lp_coef(600, R)) * std::exp(-14 * t);
            return (0.9 * body + 1.5 * dust) * 0.55;
        }
        case Sfx::Lap: {  // two-tone chime
            int i = t < 0.11 ? 0 : 1;
            double ti = t - 0.11 * i, hz = midi_hz(i ? 93 : 88) * p;
            return (sine(osc(i, hz)) + 0.3 * sine(osc(2 + i, 2 * hz))) * attack(ti, 0.002) * std::exp(-(i ? 4.0 : 14.0) * ti) * 0.3;
        }
        case Sfx::Finish: {  // fanfare
            static const int arp[3] = {72, 76, 79}, chord[4] = {72, 76, 79, 84};
            if (t < 0.3) {
                int i = std::min(2, int(t / 0.1));
                double ti = t - 0.1 * i, hz = midi_hz(arp[i]) * p;
                return pulse(osc(0, hz), hz / R, 0.5) * attack(ti, 0.003) * std::exp(-9 * ti) * 0.35;
            }
            double tc = t - 0.3, x = 0;
            for (int i = 0; i < 4; ++i) {
                double hz = midi_hz(chord[i]) * p;
                x += saw(osc(i, hz), hz / R);
            }
            return v.f1.lp(0.25 * x, lp_coef(2600, R)) * attack(tc, 0.01) * std::exp(-1.6 * tc) * 0.6;
        }
        case Sfx::Respawn: {
            double hz = 660 * p * (t < 0.1 ? std::pow(0.5, t / 0.1) : 0.5 * std::pow(2.0, (t - 0.1) / 0.12)), ph = osc(0, hz);
            return (0.7 * sine(ph) + 0.3 * tri(ph)) * attack(t, 0.003) * std::max(0.0, 1 - t / 0.26) * 0.45;
        }
        case Sfx::Click:
            return (sine(osc(0, 1800 * p)) * std::exp(-90 * t) + 0.3 * v.rng.next() * std::exp(-200 * t)) * 0.25;
    }
    return 0.0;
}

void Mixer::render(float* out, int frames) {
    const double R = rate, k = smooth_coef(0.05, R), kf = smooth_coef(0.12, R);
    for (int i = 0; i < frames; ++i) {
        sfx_now_ += k * ((sfx_on ? sfx_gain : 0.0) - sfx_now_);
        music_now_ += kf * ((music_on ? music_gain : 0.0) - music_now_);
        double sl = 0, sr = 0;
        bool ctl = ctl_-- <= 0;  // filter coefficients and pans change at the control rate
        if (ctl) ctl_ = 31;
        if (sfx_now_ > 1e-5) {
            for (int e = 0; e < ENGINES; ++e) {
                EngineVoice& v = eng_[e];
                const EngineParams& p = engines[e];
                if (v.now.gain < 1e-3) v.now.hz = p.hz;  // silent: jump to the new note instead of gliding
                v.now.hz += k * (p.hz - v.now.hz);
                v.now.gain += k * (p.gain - v.now.gain);
                v.now.pan += k * (p.pan - v.now.pan);
                v.now.bright += k * (p.bright - v.now.bright);
                if (v.now.gain < 1e-5) continue;
                double hz = std::max(v.now.hz, 10.0), dt = hz / R;
                if (ctl) {
                    v.a = lp_coef(hz * (1.5 + 8.0 * v.now.bright) + 80.0, R);
                    std::tie(v.gl, v.gr) = pan_gains(v.now.pan);
                }
                advance(v.ph, dt);
                advance(v.ph2, 0.5 * dt);
                double x = 0.5 * saw(v.ph, dt) + 0.3 * pulse(v.ph2, 0.5 * dt, 0.3) + 0.35 * sine(v.ph2);
                x = v.lp2.lp(v.lp1.lp(x, v.a), v.a) * v.now.gain;
                sl += x * v.gl;
                sr += x * v.gr;
            }
            wind_now_ += kf * (wind - wind_now_);
            wind_hz_now_ += kf * (wind_hz - wind_hz_now_);
            if (wind_now_ > 1e-5) {  // decorrelated noise left and right
                if (ctl) wind_a_ = lp_coef(wind_hz_now_, R);
                sl += 1.5 * wind_hp_l_.hp(wind_l_.lp(noise_l_.next(), wind_a_), hp_a_) * wind_now_;
                sr += 1.5 * wind_hp_r_.hp(wind_r_.lp(noise_r_.next(), wind_a_), hp_a_) * wind_now_;
            }
            rocket_now_ += kf * (rocket - rocket_now_);
            if (rocket_now_ > 1e-5) {
                advance(rocket_ph_, 52.0 / R);
                double x = 2.2 * roar_.lp(noise_m_.next(), roar_a_) + 0.5 * roar_lo_.lp(saw(rocket_ph_, 52.0 / R), roar_lo_a_);
                sl += x * rocket_now_;
                sr += x * rocket_now_;
            }
            for (SfxVoice& v : sfx_) {
                if (!v.on) continue;
                double x = sfx_sample(v) * v.gain;
                v.t += 1.0 / R;
                if (v.t >= v.len) v.on = false;
                sl += x * v.gl;
                sr += x * v.gr;
            }
        } else {
            for (SfxVoice& v : sfx_) v.on = false;
        }
        double ml = 0, mr = 0;
        if (music_now_ > 1e-5) {
            music_->intensity = intensity;
            music_->render(ml, mr);
        }
        double l = sl * sfx_now_ + ml * music_now_, r = sr * sfx_now_ + mr * music_now_;
        limit_ = std::max(std::max(std::abs(l), std::abs(r)), limit_ * limit_release_);  // instant attack, slow release
        double g = limit_ > 0.7 ? 0.7 / limit_ : 1.0;  // keeps tanh in its clean range
        out[2 * i] = float(std::tanh(l * g));
        out[2 * i + 1] = float(std::tanh(r * g));
    }
}

}  // namespace ls::audio
