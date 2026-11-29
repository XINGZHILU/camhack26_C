// Sound: game events become effects, engines are heard where and how the player perceives
// them, and the music follows the circuit and the race state.
#include <algorithm>
#include <cmath>

#include "audio/device.hpp"
#include "game.hpp"

namespace ls {

using audio::Sfx;

void Game::sfx(Sfx kind, double gain, double pan, double pitch) {
    if (audio_ && sound_on) sfx_queue_.push_back({kind, gain, pan, pitch});
}

double Game::pan_of(Vec3 d) const {  // -1 left .. 1 right of the camera
    double n = std::hypot(d.x, d.z);
    return n > 1e-6 ? 0.85 * std::clamp((d.x * std::cos(cam_yaw_) - d.z * std::sin(cam_yaw_)) / n, -1.0, 1.0) : 0.0;
}

// Changes of the player's state since the last frame, as sounds.  wall / hit: a new barrier
// hit / collision report this frame (also used for rumble).
void Game::sound_events(const Car& p, bool wall, bool hit) {
    Heard& h = heard_;
    RaceView v = session->race_view();
    int count = v.state == COUNTDOWN && v.entered ? std::max(1, int(std::ceil(v.until - v.now))) : 0;
    bool rocket = p.tau < p.rocket_until, armour = p.armoured(), jump = hud.jump.live;
    double landed = p.last_air ? (*p.last_air)[2] : -1.0, boost = p.boost ? (*p.boost)[3] : -1.0;
    if (h.valid && race_on_screen()) {
        const double c = world->cfg->c;
        if (wall) sfx(Sfx::Wall, std::clamp(0.4 + (*p.wall_hit)[0] / c, 0.4, 1.2));
        if (hit && p.last_collision && p.last_collision->photon && p.last_collision->target) sfx(Sfx::Zap);
        if (p.item != h.item && !p.item.empty()) sfx(Sfx::Pickup);
        if (h.item == "photon" && p.item.empty()) sfx(Sfx::Photon);
        if (rocket && !h.rocket) sfx(Sfx::Rocket);
        if (armour && !h.armour) sfx(Sfx::Armour);
        if (p.shards > h.shards) sfx(Sfx::Shard);
        if (boost != h.boost && boost >= 0.0) sfx(Sfx::Boost);
        if (jump && !h.jump) sfx(Sfx::Launch, 0.8);
        if (landed != h.landed && landed >= 0.0) sfx(Sfx::Land, std::clamp(0.5 + 0.4 * (*p.last_air)[0], 0.5, 1.2));
        if (count && count != h.count) sfx(Sfx::Beep);
        if (v.entered && v.state == RACING && h.state == COUNTDOWN) sfx(Sfx::Go);
        if (v.entered && v.state == RACING && v.lap > h.lap && h.lap > 0 && !v.finished) sfx(Sfx::Lap);
        if (v.entered && v.finished && !h.finished) sfx(Sfx::Finish);
    }
    h = {true, p.item, v.state, p.shards, count, v.lap, v.finished, rocket, armour, jump, boost, landed};
}

// Crashes and photon hits anywhere on the track, heard from where they flash (the loudest one
// of the frame: a pile-up is one crunch, not a stack of them).
void Game::flash_sounds(const std::vector<Flash>& flashes) {
    if (!race_on_screen()) return;
    double best = 0.03, pan = 0.0;
    for (const Flash& f : flashes) {
        if (f.energy <= 20.0) continue;
        Vec3 d = vsub(f.pos, obs_);
        double gain = std::clamp(std::cbrt(f.energy) / 10.0, 0.3, 1.0) / (1.0 + std::pow(vlen(d) / 30.0, 2));
        if (gain > best) {
            best = gain;
            pan = pan_of(d);
        }
    }
    if (best > 0.03) sfx(Sfx::Crash, best, pan);
}

// Other cars' engines, heard like their light is seen: from where they appear, with the Doppler
// factor of that light (which includes their time dilation) and beaming.  In the measured view
// only their time dilation in the player's frame is left; the classical view has neither.
void Game::other_engines(std::array<audio::EngineParams, audio::ENGINES>& eng) {
    const World& w = *world;
    const double c = w.cfg->c;
    std::vector<std::pair<double, const Car*>> near;
    for (const Car* o : session->other_cars()) {
        double d = vlen(vsub(o->pos, obs_));
        if (d < 300.0) near.push_back({d, o});
    }
    std::sort(near.begin(), near.end(), [](auto& a, auto& b) { return a.first < b.first; });
    near.resize(std::min(near.size(), engine_cars_.size()));
    for (auto& slot : engine_cars_)  // a car keeps its voice while it stays among the nearest
        if (std::none_of(near.begin(), near.end(), [&](auto& n) { return n.second == slot; })) slot = nullptr;
    for (auto& [_, car] : near)
        if (std::find(engine_cars_.begin(), engine_cars_.end(), car) == engine_cars_.end())
            *std::find(engine_cars_.begin(), engine_cars_.end(), nullptr) = car;
    Vec3 fwd{std::sin(cam_yaw_), 0.0, std::cos(cam_yaw_)};
    for (size_t k = 0; k < engine_cars_.size(); ++k) {
        const Car* o = engine_cars_[k];
        if (!o) continue;
        double ta = anchor_time(*o, obs_);
        BodyState s = o->state_at(ta);
        Vec3 d = vsub(vsub(s.pos, obs_), vscale(s.vel, ta - w.t)), at = d;
        double f = 1.0;  // what the engine's note becomes for the player
        if (fx.relativistic) {
            auto ob = rel::observe(d, obs_vel_, c, s.vel, {fx.optical, fx.simultaneity, fx.contraction, fx.aberration});
            at = ob.pos;
            double u = std::min(vlen(rel::velocity_in_frame(s.vel, obs_vel_, c)), 0.99999 * c);
            f = std::clamp(fx.optical && fx.doppler ? ob.D : 1.0 / rel::gamma(u, c), 0.2, 5.0);
        }
        double dist = std::max(vlen(at), 1.0), gain = 0.13 / (1.0 + std::pow(dist / 18.0, 2));
        if (fx.relativistic && fx.optical && fx.beaming) gain *= std::clamp(f * f, 0.25, 3.0);
        if (vdot(at, fwd) < 0.0) gain *= 0.75;  // behind the camera
        double b = std::min(std::abs(o->speed) / c, 0.99999);
        eng[k + 1] = {audio::engine_hz(std::atanh(b)) * f, gain, pan_of(at), 0.3 + 0.6 * std::clamp(o->throttle, 0.0, 1.0)};
    }
}

// Once per frame after rendering: engines, wind, rocket roar, music, and the queued effects.
void Game::audio_frame() {
    if (!audio_) return;
    const double c = world->cfg->c;
    bool race = race_on_screen();
    std::array<audio::EngineParams, audio::ENGINES> eng{};
    double wind = 0.0, wind_hz = 300.0, rocket = 0.0;
    if (race && !paused && sound_on) {
        const Car& p = *session->player();
        double b = std::min(std::abs(p.speed) / c, 0.99999), thr = std::clamp(throttle_, -1.0, 1.0);
        eng[0] = {audio::engine_hz(std::atanh(b), p.air && thr > 0.1), 0.13 * (0.55 + 0.45 * std::abs(thr)), 0.0,
                  0.2 + 0.8 * std::max(thr, 0.0)};
        wind = 0.12 * std::pow(b, 1.5) * (p.air ? 1.5 : 1.0);
        wind_hz = 300.0 + 3500.0 * b;
        rocket = p.tau < p.rocket_until ? 0.3 : 0.0;
        other_engines(eng);
    }
    const std::string& st = heard_.state;
    double intensity = paused ? 0.3 : !race || st == RACING ? 1.0 : st == COUNTDOWN ? 0.45 : st == RESULTS ? 0.65 : 0.55;
    const Theme& th = level_->theme;  // night circuits get synthwave, dusty / volcanic ones the desert tune
    auto track = !race               ? audio::Track::Home
                 : th.night          ? audio::Track::Neon
                 : th.weather == "dust" || th.weather == "embers" ? audio::Track::Desert
                                     : audio::Track::Meadow;
    audio_->with([&](audio::Mixer& m) {
        m.engines = eng;
        m.wind = wind;
        m.wind_hz = wind_hz;
        m.rocket = rocket;
        m.music_on = music_on;
        m.sfx_on = sound_on;
        m.intensity = intensity;
        m.set_track(track);
        for (const audio::SfxEvent& e : sfx_queue_) m.play(e);
    });
    sfx_queue_.clear();
}

}  // namespace ls
