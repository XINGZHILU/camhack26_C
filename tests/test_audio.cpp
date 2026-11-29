// Unit tests for the synthesised audio (audio/synth, audio/music): no SDL, no audio device.
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <vector>

#include "audio/music.hpp"
#include "audio/synth.hpp"

using namespace ls::audio;

namespace {

constexpr int RATE = 48000;

struct Level {
    double peak = 0.0, rms = 0.0;
    bool finite = true;
};

Level render(Mixer& m, double seconds) {
    std::vector<float> buf(2 * 480);
    Level lv;
    double sum = 0.0;
    long n = 0;
    for (int b = 0; b < int(seconds * RATE / 480); ++b) {
        m.render(buf.data(), 480);
        for (float x : buf) {
            lv.finite = lv.finite && std::isfinite(x);
            lv.peak = std::max(lv.peak, double(std::abs(x)));
            sum += double(x) * x;
            ++n;
        }
    }
    lv.rms = std::sqrt(sum / double(std::max(n, 1L)));
    return lv;
}

}  // namespace

TEST_CASE("songs are well formed", "[audio]") {
    CHECK(Music::songs() == 4);
    CHECK(Music::check() == "");
}

TEST_CASE("nothing playing is silent", "[audio]") {
    Mixer m(RATE);
    Level lv = render(m, 0.5);
    CHECK(lv.finite);
    CHECK(lv.peak < 1e-6);
}

TEST_CASE("every effect plays, stays in range and ends", "[audio]") {
    Mixer m(RATE);
    m.music_on = false;
    double longest = 0.0;
    for (int k = 0; k < SFX_KINDS; ++k) {
        Mixer one(RATE);
        one.music_on = false;
        one.play({Sfx(k)});
        Level lv = render(one, sfx_length(Sfx(k)));
        INFO("effect " << k);
        CHECK(lv.finite);
        CHECK(lv.peak > 0.01);  // audible
        CHECK(lv.peak <= 1.0);
        m.play({Sfx(k), 1.0, k % 2 ? 0.8 : -0.8});
        longest = std::max(longest, sfx_length(Sfx(k)));
    }
    CHECK(m.active_sfx() == SFX_KINDS);
    Level all = render(m, longest + 0.05);
    CHECK(all.finite);
    CHECK(all.peak < 0.65);  // the limiter keeps a pile-up of effects out of heavy saturation
    CHECK(m.active_sfx() == 0);
}

TEST_CASE("sound off drops effects and silences engines", "[audio]") {
    Mixer m(RATE);
    m.music_on = false;
    m.engines[0] = {80.0, 0.3, 0.0, 1.0};
    CHECK(render(m, 0.3).rms > 0.01);
    m.sfx_on = false;
    m.play({Sfx::Crash});
    CHECK(m.active_sfx() == 0);
    render(m, 0.5);  // fades out
    CHECK(render(m, 0.2).peak < 1e-4);
}

TEST_CASE("engine note follows the gears", "[audio]") {
    CHECK(engine_hz(0.0) > 30.0);
    CHECK(engine_hz(0.5) > engine_hz(0.1));    // revs up in first gear
    CHECK(engine_hz(0.56) < engine_hz(0.54));  // drops at the shift
    CHECK(engine_hz(-0.3) == engine_hz(0.3));  // reversing
    CHECK(engine_hz(0.3, true) > engine_hz(0.3));
    for (double phi = 0.0; phi < 6.0; phi += 0.05) {
        CHECK(engine_hz(phi) > 30.0);
        CHECK(engine_hz(phi) < 250.0);
    }
}

TEST_CASE("music plays every track and fades to silence", "[audio]") {
    for (Track t : {Track::Home, Track::Meadow, Track::Desert, Track::Neon}) {
        Mixer m(RATE);
        m.set_track(t);
        Level lv = render(m, 3.0);
        INFO("track " << int(t));
        CHECK(lv.finite);
        CHECK(lv.rms > 0.01);
        CHECK(lv.peak <= 1.0);
    }
    Mixer m(RATE);
    m.set_track(Track::Neon);
    render(m, 1.0);
    m.set_track(Track::None);
    render(m, 1.5);
    CHECK(render(m, 0.5).peak < 1e-4);
}

TEST_CASE("low intensity muffles and quietens the music", "[audio]") {
    Mixer full(RATE), low(RATE);
    full.set_track(Track::Meadow);
    low.set_track(Track::Meadow);
    low.intensity = 0.0;
    render(full, 1.0);
    render(low, 1.0);
    CHECK(render(low, 3.0).rms < 0.7 * render(full, 3.0).rms);
}
