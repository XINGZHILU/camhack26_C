// Procedural game audio: engines, wind, effects and music are all synthesised, there are no
// sample files.  Mixer does not depend on SDL (it can be unit-tested) and renders interleaved
// stereo floats; audio/device runs it from an SDL audio callback.  The audio thread reads every
// member, so change them only while the device is locked (Device::with).
#pragma once

#include <array>
#include <memory>

#include "audio/dsp.hpp"

namespace ls::audio {

inline constexpr int ENGINES = 5;  // engine voices: 0 = the player, then the nearest other cars

struct EngineParams {
    double hz = 0.0;      // firing note
    double gain = 0.0;
    double pan = 0.0;     // -1 left .. 1 right
    double bright = 0.5;  // 0 closed .. 1 open throttle
};

enum class Sfx { Beep, Go, Boost, Wall, Crash, Pickup, Shard, Rocket, Photon, Zap, Armour, Launch, Land, Lap, Finish, Respawn, Click };
inline constexpr int SFX_KINDS = 17;
double sfx_length(Sfx kind);  // seconds

struct SfxEvent {
    Sfx kind;
    double gain = 1.0, pan = 0.0, pitch = 1.0;
};

enum class Track { None = -1, Home, Meadow, Desert, Neon };

// Engine note for a rapidity phi.  Constant proper acceleration raises the rapidity linearly in
// proper time, so the gears are equal rapidity steps: the note climbs through each and drops at
// every shift.  free_rev: in the air the engine runs without load and revs higher.
double engine_hz(double phi, bool free_rev = false);

class Music;

class Mixer {
public:
    explicit Mixer(int rate = 48000);
    ~Mixer();
    const int rate;
    std::array<EngineParams, ENGINES> engines{};
    double wind = 0.0, wind_hz = 400.0;  // rushing air: gain and brightness
    double rocket = 0.0;                 // Rapidity Rocket roar
    double music_gain = 0.8, sfx_gain = 0.9;
    bool music_on = true, sfx_on = true;
    double intensity = 1.0;              // music: 0 muffled and quiet .. 1 full
    void play(const SfxEvent& e);
    void set_track(Track t);
    Track track() const;
    int active_sfx() const;
    void render(float* out, int frames);  // interleaved stereo, overwrites out

private:
    struct EngineVoice {
        EngineParams now;
        double ph = 0, ph2 = 0, a = 1, gl = 0, gr = 0;  // a, gl, gr: control rate
        dsp::OnePole lp1, lp2;
    };
    struct SfxVoice {
        bool on = false;
        Sfx kind = Sfx::Click;
        double t = 0, len = 0, gain = 0, gl = 0, gr = 0, pitch = 1;
        double ph[4]{};
        dsp::OnePole f1, f2;
        dsp::Rng rng;
    };
    std::array<EngineVoice, ENGINES> eng_;
    std::array<SfxVoice, 24> sfx_;
    std::unique_ptr<Music> music_;
    dsp::Rng noise_l_{0x1234567u}, noise_r_{0x89abcdeu}, noise_m_{0x2468aceu};
    dsp::OnePole wind_l_, wind_r_, wind_hp_l_, wind_hp_r_, roar_, roar_lo_;
    double wind_now_ = 0, wind_hz_now_ = 400, rocket_now_ = 0, rocket_ph_ = 0, music_now_ = 0, sfx_now_ = 0;
    double wind_a_ = 1, hp_a_ = 0, roar_a_ = 0, roar_lo_a_ = 0;
    double limit_ = 0, limit_release_ = 0;  // master peak limiter: envelope and its release per sample
    int ctl_ = 0;  // samples until the next control-rate update
    double sfx_sample(SfxVoice& v);
};

}  // namespace ls::audio
