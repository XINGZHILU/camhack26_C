#include "audio/music.hpp"

#include <cstring>
#include <tuple>

namespace ls::audio {

using namespace dsp;

namespace {

enum Quality { MAJ, MIN, DOM, MAJ7, MIN7 };
enum Inst { BASS, ARP, LEAD, PAD, PLUCK, WHISTLE, BELL, KICK, SNARE, HAT, TOM, SHAKER };

struct Chord {
    int root;  // pitch class, C = 0
    Quality q;
};

// Steps: '.' rest, '-' holds the previous note, '1'..'9' chord tones (1 root, 2 ninth, 3 third,
// 4 fourth, 5 fifth, 6 sixth, 7 seventh, 8 octave, 9 ninth above), drums 'x' hit, 'o' accent.
struct Part {
    Inst inst;
    int octave;
    double gain, pan, echo, duty;
    std::vector<const char*> bars;  // 16 steps each, cycled over the song; "" = a bar of rest
};

struct Song {
    double bpm, swing;
    int echo_steps;
    double echo_fb;
    std::vector<Chord> chords;  // one per bar
    std::vector<Part> parts;
};

const std::vector<Song>& table() {  // indexed by Track
    static const std::vector<Song> songs = {
        // Home screen: calm Cmaj7 - Am7 - Fmaj7 - G7, the beat comes in on the second half.
        {88, 0.0, 3, 0.4,
         {{0, MAJ7}, {9, MIN7}, {5, MAJ7}, {7, DOM}, {0, MAJ7}, {9, MIN7}, {5, MAJ7}, {7, DOM}},
         {{PAD, 4, 0.06, 0.0, 0.0, 0.5, {"1---------------"}},
          {ARP, 5, 0.08, 0.3, 0.45, 0.5, {"1.5.8.5.3.5.8.5."}},
          {BASS, 2, 0.30, 0.0, 0.0, 0.5, {"1-------5-------"}},
          {BELL, 6, 0.10, -0.25, 0.5, 0.5, {"", "", "", "", "5.......3...2...", "1...............", "3.......5...7...", "5..............."}},
          {HAT, 0, 0.06, 0.2, 0.0, 0.5, {"", "", "", "", "....x.......x...", "....x.......x..x", "....x.......x...", "....x.....x.x..."}},
          {KICK, 0, 0.35, 0.0, 0.0, 0.5, {"", "", "", "", "x.......x.......", "x.......x.......", "x.......x.......", "x.......x...x..."}}}},
        // Meadow Speedway: bright D major chiptune, four on the floor.
        {138, 0.0, 3, 0.25,
         {{2, MAJ}, {9, MAJ}, {11, MIN}, {7, MAJ}, {2, MAJ}, {9, MAJ}, {7, MAJ}, {9, DOM}},
         {{KICK, 0, 0.40, 0.0, 0.0, 0.5, {"x...x...x...x..."}},
          {SNARE, 0, 0.28, 0.05, 0.1, 0.5, {"....x.......x...", "....x.......x.x."}},
          {HAT, 0, 0.08, -0.2, 0.0, 0.5, {"..x...x...x...x."}},
          {BASS, 2, 0.28, 0.0, 0.0, 0.5, {"1.1.8.1.1.1.8.1.", "1.1.8.1.5.5.8.5."}},
          {ARP, 5, 0.06, -0.35, 0.2, 0.25, {"1358135813581358", "1358135885318531"}},
          {LEAD, 4, 0.12, 0.2, 0.25, 0.5, {"", "", "", "", "8---5-8-9---8---", "5---3-5-8-------", "3-5-8-5-3-5-8-9-", "8-------7---5---"}}}},
        // Desert Canyon: dusty E Phrygian shuffle with plucked strings, toms and a whistle.
        {100, 0.12, 3, 0.35,
         {{4, MIN}, {5, MAJ}, {4, MIN}, {2, MAJ}, {4, MIN}, {5, MAJ}, {7, MAJ}, {5, MAJ}},
         {{KICK, 0, 0.38, 0.0, 0.0, 0.5, {"x.....x...x....."}},
          {TOM, 0, 0.26, 0.25, 0.15, 0.5, {"........x.....x.", "........x...o.oo"}},
          {SHAKER, 0, 0.07, -0.3, 0.0, 0.5, {"x.xxx.xxx.xxx.xx"}},
          {BASS, 2, 0.27, 0.0, 0.0, 0.5, {"1.....1...1.5...", "1.....1...8.5..."}},
          {PLUCK, 4, 0.30, -0.25, 0.3, 0.5, {"1..5..8.3..5..1.", "1..5..8.9..8..5."}},
          {WHISTLE, 4, 0.16, 0.2, 0.4, 0.5, {"", "", "", "", "8-----7-5---3---", "3-----2-1-------", "8-----6-5-3-5---", "3-----2-1-------"}}}},
        // Neon City: A minor synthwave, pumping octave bass, gated snare, echoing lead.
        {112, 0.0, 3, 0.45,
         {{9, MIN}, {5, MAJ}, {0, MAJ}, {7, MAJ}, {9, MIN}, {5, MAJ}, {0, MAJ}, {7, MAJ}},
         {{KICK, 0, 0.42, 0.0, 0.0, 0.5, {"x.......x.......", "x.......x.....x."}},
          {SNARE, 0, 0.30, 0.0, 0.25, 0.5, {"....o.......o..."}},
          {HAT, 0, 0.07, 0.25, 0.0, 0.5, {"x.x.x.x.x.x.x.x."}},
          {BASS, 2, 0.28, 0.0, 0.0, 0.5, {"1.8.1.8.1.8.1.8."}},
          {PAD, 4, 0.05, 0.0, 0.2, 0.5, {"1---------------"}},
          {ARP, 5, 0.05, 0.35, 0.5, 0.5, {"1.3.5.8.5.3.5.8."}},
          {LEAD, 5, 0.11, -0.15, 0.45, 0.5, {"", "", "", "", "8-------7---5---", "5-----3-5---8---", "3---5---8---9---", "8-------5-------"}}}},
    };
    return songs;
}

int interval(char d, Quality q) {
    bool minor = q == MIN || q == MIN7;
    switch (d) {
        case '2': return 2;
        case '3': return minor ? 3 : 4;
        case '4': return 5;
        case '5': return 7;
        case '6': return minor ? 8 : 9;
        case '7': return q == MAJ || q == MAJ7 ? 11 : 10;
        case '8': return 12;
        case '9': return 14;
        default: return 0;
    }
}

}  // namespace

int Music::songs() { return int(table().size()); }

std::string Music::check() {
    for (size_t s = 0; s < table().size(); ++s)
        for (const Part& p : table()[s].parts)
            for (const char* bar : p.bars) {
                size_t n = std::strlen(bar);
                if (n != 0 && n != 16) return "song " + std::to_string(s) + ": a bar has " + std::to_string(n) + " steps";
                for (size_t i = 0; i < n; ++i)
                    if (!std::strchr(".-123456789xo", bar[i])) return "song " + std::to_string(s) + ": bad step '" + bar[i] + "'";
                if (n && bar[0] == '-') return "song " + std::to_string(s) + ": a bar starts with a hold";
            }
    return "";
}

Music::Music(int rate) : rate_(rate), voices_(48), echo_l_(1 << 16), echo_r_(1 << 16) {
    table();  // build the songs here, not on the audio thread
    k_level_ = smooth_coef(0.3, rate);
}

void Music::start(Track t) {
    cur_ = t;
    fade_ = 0.0;
    pos_ = step_ = 0;
    next_at_ = 0.0;
    for (Voice& v : voices_) v.on = false;
    std::fill(echo_l_.begin(), echo_l_.end(), 0.0f);
    std::fill(echo_r_.begin(), echo_r_.end(), 0.0f);
    if (t == Track::None) return;
    const Song& s = table()[size_t(t)];
    spp_ = rate_ * 60.0 / s.bpm / 4.0;
    swing_ = s.swing;
    fb_ = s.echo_fb;
    echo_d_ = std::min(echo_l_.size() - 1, size_t(s.echo_steps * spp_));
}

void Music::note(int inst, double midi, double gate, double gain, double pan, double echo, double duty, double accent) {
    Voice* v = &voices_[0];
    for (Voice& x : voices_) {  // a free voice, else the oldest
        if (!x.on) {
            v = &x;
            break;
        }
        if (x.t > v->t) v = &x;
    }
    v->on = true;
    v->inst = inst;
    v->hz = midi_hz(midi);
    v->t = 0.0;
    v->gate = gate;
    v->gain = gain;
    v->echo = echo;
    v->duty = duty;
    v->accent = accent;
    std::tie(v->gl, v->gr) = pan_gains(pan);
    v->ph[0] = v->ph[1] = v->ph[2] = 0.0;
    v->f1 = v->f2 = {};
    Ctl c = params(*v, 0.0);
    v->env = c.env;
    v->env2 = c.env2;
    v->env_step = v->env2_step = 0.0;
    v->ctl = 0;
    v->rng.s = 0x9e3779b9u ^ (seed_++ * 2654435761u);
    if (inst == PLUCK) {  // the string starts as a burst of soft noise one period long
        v->ks_n = std::clamp(int(rate_ / v->hz + 0.5), 2, int(v->ks.size()) - 1);
        v->ks_i = 0;
        OnePole soft;
        for (int i = 0; i < v->ks_n; ++i) v->ks[size_t(i)] = float(soft.lp(v->rng.next(), 0.6));
    }
}

void Music::trigger() {
    const Song& s = table()[size_t(cur_)];
    int bar = int((step_ / 16) % int64_t(s.chords.size())), st = int(step_ % 16);
    const Chord& ch = s.chords[size_t(bar)];
    int root = ch.root > 7 ? ch.root - 12 : ch.root;  // keep every chord near the part's octave
    for (const Part& p : s.parts) {
        const char* pat = p.bars[size_t(bar) % p.bars.size()];
        if (std::strlen(pat) != 16) continue;
        char c = pat[st];
        if (c == '.' || c == '-') continue;
        int len = 1;
        while (st + len < 16 && pat[st + len] == '-') ++len;
        double gate = 0.92 * len * spp_ / rate_;
        if (c == 'x' || c == 'o') {
            note(p.inst, 0.0, gate, p.gain, p.pan, p.echo, p.duty, c == 'o' ? 2.0 : 1.0);
            continue;
        }
        int base = 12 * (p.octave + 1) + root;
        if (p.inst == PAD) {  // the whole chord
            bool seventh = ch.q == DOM || ch.q == MAJ7 || ch.q == MIN7;
            for (const char* d = seventh ? "13578" : "1358"; *d; ++d)
                note(p.inst, base + interval(*d, ch.q), gate, p.gain, p.pan, p.echo, p.duty, 1.0);
        } else {
            note(p.inst, base + interval(c, ch.q), gate, p.gain, p.pan, p.echo, p.duty, 1.0);
        }
    }
}

// Envelopes, filter cutoffs and pitch sweeps change at the control rate (every CTL samples,
// interpolated in between); the oscillators run per sample.
constexpr int CTL = 16;

Music::Ctl Music::params(const Voice& v, double t) const {
    const double rel = t - v.gate;  // > 0: released
    switch (v.inst) {
        case BASS:
            return {attack(t, 0.004) * (rel < 0 ? 1.0 : std::exp(-30 * rel)), 0, 150 + 1900 * std::exp(-9 * t) * v.accent, v.hz,
                    rel > 0.15};
        case ARP: return {attack(t, 0.002) * std::exp(-9 * t), 0, 5000, v.hz, t > 0.6};
        case LEAD:  // delayed vibrato
            return {attack(t, 0.01) * (rel < 0 ? 0.8 + 0.2 * std::exp(-6 * t) : 0.8 * std::exp(-10 * rel)), 0, 3500,
                    v.hz * (1 + 0.005 * sine(5.5 * t) * std::min(1.0, t / 0.25)), rel > 0.5};
        case PAD: return {std::min(1.0, t / 0.35) * (rel < 0 ? 1.0 : std::exp(-3 * rel)), 0, 1300, v.hz, rel > 1.0};
        case PLUCK: return {rel < 0 ? 1.0 : std::exp(-8 * rel), 0, 0, v.hz, t > 1.6};
        case WHISTLE:
            return {attack(t, 0.06) * (rel < 0 ? 1.0 : std::exp(-14 * rel)), 0, 3000,
                    v.hz * (1 + 0.007 * sine(5 * t) * std::min(1.0, t / 0.3)), rel > 0.4};
        case BELL: return {attack(t, 0.002) * std::exp(-2.5 * t), 0, 0, v.hz, t > 2.5};
        case KICK: return {std::exp(-6.5 * t), std::exp(-300 * t), 0, 48 + 120 * std::exp(-28 * t), t > 0.5};
        case SNARE: {
            double e = std::exp(-(v.accent > 1 ? 7.0 : 16.0) * t);
            if (v.accent > 1 && t > 0.24) e *= std::exp(-(t - 0.24) * 80);  // gated
            return {e, std::exp(-22 * t), 1500, 185, t > 0.5};
        }
        case HAT: return {std::exp(-(v.accent > 1 ? 12.0 : 55.0) * t), 0, 7000, 0, t > 0.4};
        case TOM: return {std::exp(-9 * t), 0, 0, (v.accent > 1 ? 85.0 : 115.0) + 50 * std::exp(-18 * t), t > 0.5};
        case SHAKER: return {attack(t, 0.006) * std::exp(-30 * t), 0, 4500, 0, t > 0.2};
    }
    return {0, 0, 0, 0, true};
}

double Music::sample(Voice& v) {
    const double R = rate_;
    if (v.ctl-- <= 0) {
        Ctl c = params(v, v.t + CTL / R);
        v.env_step = (c.env - v.env) / CTL;
        v.env2_step = (c.env2 - v.env2) / CTL;
        v.a1 = c.cut > 0 ? lp_coef(c.cut, R) : 1.0;
        v.hz_now = c.hz;
        if (c.done) v.on = false;
        v.ctl = CTL - 1;
    }
    v.env += v.env_step;
    v.env2 += v.env2_step;
    v.t += 1.0 / R;
    const double hz = v.hz_now, a = v.a1;
    auto osc = [&](int i, double f) {
        advance(v.ph[i], f / R);
        return v.ph[i];
    };
    double x = 0.0, y = 0.0;  // y: the part that follows the second envelope
    switch (v.inst) {
        case BASS: {
            double ph = osc(0, hz);
            x = v.f2.lp(v.f1.lp(0.6 * saw(ph, hz / R) + 0.4 * sine(ph), a), a);
            break;
        }
        case ARP: x = v.f1.lp(pulse(osc(0, hz), hz / R, v.duty), a); break;
        case LEAD:
            x = v.f1.lp(0.55 * saw(osc(0, hz), hz / R) + 0.45 * pulse(osc(1, 1.004 * hz), 1.004 * hz / R, 0.5), a);
            break;
        case PAD:
            x = v.f2.lp(v.f1.lp(saw(osc(0, 0.997 * hz), hz / R) + saw(osc(1, 1.003 * hz), hz / R), a), a);
            break;
        case PLUCK: {
            size_t i = size_t(v.ks_i), j = size_t((v.ks_i + 1) % v.ks_n);
            x = v.ks[i];
            v.ks[i] = float(0.5 * (v.ks[i] + v.ks[j]) * 0.996);
            v.ks_i = int(j);
            break;
        }
        case WHISTLE: {
            double ph = osc(0, hz);
            x = sine(ph) + 0.12 * tri(ph) + 0.05 * v.f1.lp(v.rng.next(), a);  // a little breath
            break;
        }
        case BELL: x = sine(osc(0, hz)) + 0.35 * sine(osc(1, 2.76 * hz)) + 0.15 * sine(osc(2, 5.4 * hz)); break;
        case KICK:
            x = sine(osc(0, hz));
            y = 0.3 * v.rng.next();  // click
            break;
        case SNARE:
            x = 0.8 * v.f1.hp(v.rng.next(), a);
            y = 0.5 * sine(osc(0, hz));
            break;
        case HAT:
        case SHAKER: x = v.f1.hp(v.rng.next(), a); break;
        case TOM: x = sine(osc(0, hz)); break;
    }
    return (x * v.env + y * v.env2) * v.gain;
}

void Music::render(double& l, double& r) {
    if (cur_ != want_) {  // fade out, then switch
        fade_ -= 1.0 / (0.7 * rate_);
        if (fade_ <= 0.0) start(want_);
    } else if (fade_ < 1.0) {
        fade_ = std::min(1.0, fade_ + 1.0 / (0.4 * rate_));
    }
    if (cur_ == Track::None) return;
    while (double(pos_) >= next_at_) {
        trigger();
        next_at_ = step_time(++step_);
    }
    ++pos_;
    double dl = 0.0, dr = 0.0, send = 0.0;
    for (Voice& v : voices_) {
        if (!v.on) continue;
        double x = sample(v);
        dl += x * v.gl;
        dr += x * v.gr;
        send += x * v.echo;
    }
    const size_t mask = echo_l_.size() - 1, at = (echo_w_ - echo_d_) & mask;  // ping-pong echo
    double el = echo_l_[at], er = echo_r_[at];
    echo_l_[echo_w_] = float(send + er * fb_);
    echo_r_[echo_w_] = float(el * fb_);
    echo_w_ = (echo_w_ + 1) & mask;
    dl += 0.7 * el;
    dr += 0.7 * er;
    level_ += k_level_ * (std::clamp(intensity, 0.0, 1.0) - level_);
    if ((pos_ & 63) == 1) tone_a_ = lp_coef(350.0 * std::pow(57.0, level_), rate_);  // muffled when quiet
    dl = tone_l2_.lp(tone_l1_.lp(dl, tone_a_), tone_a_);
    dr = tone_r2_.lp(tone_r1_.lp(dr, tone_a_), tone_a_);
    double g = (0.4 + 0.6 * level_) * fade_;
    l += dl * g;
    r += dr * g;
}

}  // namespace ls::audio
