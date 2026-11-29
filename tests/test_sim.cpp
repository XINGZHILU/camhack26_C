// Tests for the engine-independent simulation (ported from tests/test_sim.py): tracks, levels,
// world, observation times.
#include <set>

#include "helpers.hpp"
#include "world/sim.hpp"

using namespace ls;
using namespace ls::test;
namespace r = ls::rel;

// Tiny autopilot for the player: follow the lane at full throttle.
static void lane_keeping(World& w, double lateral = 4.0) {
    Car* p = w.player;
    const Track& tr = *w.track;
    double s = tr.project(p->pos.x, p->pos.z).first;
    double u = std::abs(p->speed) * r::gamma(p->speed, w.cfg->c);
    Vec3 tp = tr.point(s + 20.0 + 0.3 * u, lateral);
    p->steer = clampd(3.0 * wrap_angle(std::atan2(tp.x - p->pos.x, tp.z - p->pos.z) - p->heading), -1.0, 1.0);
    p->throttle = 1.0;
}

TEST_CASE("project inverts point on every level", "[track]") {
    for (const Level& lv : circuits::levels()) {
        const Track& tr = lv.track();
        int hint = -1;
        for (int k = 0; k < 300; ++k) {
            double s = (k + 0.37) * tr.length / 300, lat = (k % 9) - 4.0;
            Vec3 p = tr.point(s, lat);
            Projection near = tr.project_near(p.x, p.z, hint);
            for (auto [s2, lat2] : {tr.project(p.x, p.z), std::pair{near.s, near.lateral}}) {
                double ds = pymod(std::abs(s2 - s), tr.length);
                CHECK(std::min(ds, tr.length - ds) < 0.15);
                CHECK(within(lat2, lat, 0.05));
            }
            hint = near.seg;
        }
    }
}

TEST_CASE("levels are drivable", "[track]") {
    for (const Level& lv : circuits::levels()) {
        const Track& tr = lv.track();
        CHECK(vlen(vsub(tr.point(0.0), tr.point(tr.length))) < 1e-6);
        CHECK(1.0 / *std::max_element(tr.curv.begin(), tr.curv.end()) > tr.wall + 15.0);
        bool overlap = false;
        for (int a = 0; a < tr.n; a += 10)
            for (int b = 0; b < tr.n; b += 10) {
                double ds = std::abs(tr.cum[a] - tr.cum[b]);
                if (std::min(ds, tr.length - ds) > 250.0 &&
                    std::hypot(tr.xs[a] - tr.xs[b], tr.zs[a] - tr.zs[b]) <= 2.0 * tr.wall + 30.0)
                    overlap = true;
            }
        CHECK_FALSE(overlap);
        for (const Pad& p : tr.pads) {
            CHECK(tr.pad_at((p.s0 + p.s1) / 2, (p.lat0 + p.lat1) / 2) >= 0);
            CHECK(std::max(std::abs(p.lat0), std::abs(p.lat1)) < tr.half_width);
        }
    }
}

TEST_CASE("random level never repeats", "[track]") {
    std::mt19937_64 rng(4);
    const Level* lv = &circuits::levels()[0];
    std::set<int> seen;
    for (int i = 0; i < 300; ++i) {
        const Level* nxt = &circuits::random_level(rng, lv);
        CHECK(nxt != lv);
        seen.insert(nxt->index);
        lv = nxt;
    }
    CHECK(int(seen.size()) == int(circuits::levels().size()));
}

TEST_CASE("sixteen levels in four cups of four", "[track]") {
    const auto& lv = circuits::levels();
    REQUIRE(lv.size() == 16);
    for (size_t i = 0; i < lv.size(); ++i) CHECK(lv[i].index == int(i));
    REQUIRE(circuits::cups().size() == 4);
    std::set<int> all;
    for (const circuits::Cup& cup : circuits::cups()) {
        std::set<int> mine(cup.levels.begin(), cup.levels.end());
        CHECK(mine.size() == 4);
        all.insert(mine.begin(), mine.end());
    }
    CHECK(all.size() == 16);
}

TEST_CASE("new levels have branches and gradients", "[track]") {
    for (const Level& lv : circuits::levels()) {
        INFO(lv.name);
        const Track& tr = lv.track();
        if (lv.index >= 3) CHECK(!tr.branches.empty());
        double lo = 1e9, hi = -1e9;
        for (double s = 0.0; s < tr.length; s += 5.0) {
            Vec3 p = tr.point(s);
            double h = tr.height(p.x, p.z);
            REQUIRE(std::isfinite(h));
            lo = std::min(lo, h);
            hi = std::max(hi, h);
        }
        if (lv.index >= 3) CHECK(hi - lo > 3.0);
        for (int k = 0; k < int(tr.branches.size()); ++k) {
            const Branch& b = tr.branches[size_t(k)];
            const Track& path = *b.path;
            CHECK(vlen(vsub(path.point(0.0), tr.point(b.s0))) < 1.0);       // leaves the main road
            CHECK(vlen(vsub(path.point(b.len), tr.point(b.s1))) < 1.0);     // and rejoins it
            CHECK(b.len < pymod(b.s1 - b.s0, tr.length));                  // a shortcut
            for (double f : {0.3, 0.5, 0.7}) {
                Vec3 p = path.point(f * b.len, 2.0);
                Projection pr = tr.project_near(p.x, p.z, -1);
                CHECK(pr.route == k);
                CHECK(std::abs(pr.lateral - 2.0) < 0.5);
                CHECK(tr.wall_of(pr) == path.wall);
                double span = pymod(b.s1 - b.s0, tr.length), along = pymod(pr.s - b.s0, tr.length);
                CHECK(std::abs(along - f * span) < 5.0);  // laps measure progress on the main loop
            }
        }
    }
}

TEST_CASE("time dilation, speed limit and laps", "[world]") {
    World w;
    double c = w.cfg->c;
    Car* p = w.player;
    double tau_integral = 0.0;
    bool subluminal = true;
    for (int i = 0; i < 60 * 40; ++i) {
        lane_keeping(w);
        double t0 = w.t;
        w.step(1.0 / 60.0);
        subluminal = subluminal && std::abs(p->speed) < c;
        tau_integral += (w.t - t0) / r::gamma(p->speed, c);
        for (Body* b : w.movers()) subluminal = subluminal && vlen(b->vel) < c;
    }
    CHECK(subluminal);
    CHECK(w.t > p->tau);  // moving clocks run slow
    CHECK(within(p->tau, 40.0, 0.15));
    CHECK(within(tau_integral, p->tau, 0.05 * p->tau));
    CHECK(p->lap->laps >= 1);
    REQUIRE(p->lap->last);
    auto [lap_tau, lap_t] = *p->lap->last;
    CHECK(lap_t > lap_tau);
    CHECK(lap_t > w.track->length / c);  // nothing laps faster than light
}

TEST_CASE("engine gives hyperbolic motion and never reaches c", "[world]") {
    Config cfg;
    cfg.rolling_decel = 0.0;
    cfg.max_beta = 0.999;
    Track tr = stadium();
    Car car(&cfg, &tr, 0.0, 0.0);
    car.throttle = 1.0;
    double c = cfg.c, a = cfg.engine_accel, t = 0.0;
    while (car.tau < 5.0) {
        double h = 1e-3 * r::gamma(car.speed, c);
        car.drive(h, true);
        t += h;
    }
    CHECK(almost(car.speed / c, std::tanh(a * car.tau / c), 6));
    CHECK(within(t, c / a * std::sinh(a * car.tau / c), 1e-3));
    bool below = true;
    for (int i = 0; i < 20000; ++i) {
        car.drive(0.01, true);
        below = below && car.speed < c;
    }
    CHECK(below);
    CHECK(almost(car.speed, cfg.max_beta * c));
}

TEST_CASE("collision in game conserves energy and momentum", "[world]") {
    World w;
    Car* p = w.player;
    Crate& crate = *w.crates[0];
    crate.home = {vadd(p->pos, vscale(p->forward(), 30.0)), 0.0};
    crate.respawn(0.0);
    p->speed = 0.9 * w.cfg->c;
    p->vel = vscale(p->forward(), p->speed);
    std::optional<CollisionInfo> lc;
    for (int i = 0; i < 60 && !lc; ++i) {
        w.step(1.0 / 60.0);
        for (auto& [car, info] : w.events)
            if (car == p) lc = info;
    }
    REQUIRE(lc);
    CHECK_FALSE(lc->kinematic);
    CHECK(within(lc->E0, lc->E1 + lc->flash, 1e-9 * lc->E0));
    CHECK(vlen(vsub(lc->p0, vadd(lc->p1, lc->pflash))) < 1e-9 * lc->E0);
    CHECK(lc->flash > 0.0);
    CHECK(lc->other_speed < w.cfg->c);
}

TEST_CASE("set_c keeps everything subluminal", "[world]") {
    World w;
    w.player->set_velocity(vscale(w.player->forward(), 95.0));
    w.set_c(40.0);
    CHECK(vlen(w.player->vel) < 40.0);
    CHECK(std::abs(w.player->speed) < 40.0);
}

struct ObsFixture {
    World w;
    Vec3 obs;
    ObsFixture() {
        for (int i = 0; i < 240; ++i) w.step(1.0 / 60.0);  // build up world-line histories
        obs = vadd(w.player->pos, {0.0, 4.8, -13.0});
    }
};

TEST_CASE_METHOD(ObsFixture, "retarded time is on the past light cone", "[observe]") {
    double c = w.cfg->c;
    std::vector<Body*> bodies;
    for (auto& a : w.ai) bodies.push_back(a.get());
    for (auto& s : w.sliders) bodies.push_back(s.get());
    for (size_t i = 0; i < 3; ++i) bodies.push_back(w.crates[i].get());
    for (Body* b : bodies) {
        double t = retarded_time(*b, obs, w.t, c);
        Vec3 x = b->state_at(t).pos;
        CHECK(t <= w.t);
        CHECK(within(c * (w.t - t), vlen(vsub(x, obs)), 1e-3));
    }
}

TEST_CASE_METHOD(ObsFixture, "simultaneous time is on the observer's now slice", "[observe]") {
    double c = w.cfg->c;
    Vec3 v{0.0, 0.0, 0.95 * c};
    std::vector<Body*> bodies;
    for (auto& a : w.ai) bodies.push_back(a.get());
    for (auto& s : w.sliders) bodies.push_back(s.get());
    for (Body* b : bodies) {
        double t = simultaneous_time(*b, obs, v, w.t, c);
        Vec3 x = b->state_at(t).pos;
        CHECK(within(r::lorentz_boost(t - w.t, vsub(x, obs), v, c).t, 0.0, 1e-5));
    }
}

TEST_CASE("crate prediction matches integration", "[observe]") {
    Config cfg;
    Crate cr(&cfg, {0.0, 0.0, 0.0}, 3.0, 0.4);
    cr.set_velocity({0.0, 0.0, 0.95 * cfg.c});
    cr.record(0.0);
    BodyState pred = cr.predict(3.0);
    double h = 1e-3;
    for (int i = 0; i < 3000; ++i) {
        cr.drive(h, true);
        cr.pos = vadd(cr.pos, vscale(cr.vel, h));
    }
    CHECK(within(pred.pos.z, cr.pos.z, 0.5));
    CHECK(within(pred.vel.z, cr.vel.z, 0.1));
    CHECK(within(pred.tau, cr.tau, 1e-2));
}

TEST_CASE("static clock readings", "[observe]") {
    double c = 100.0;
    Vec3 v{0.0, 0.0, 90.0}, d{0.0, 0.0, 200.0};
    CHECK(almost(r::observe(d, v, c, ZERO, {.light_delay = false}).dt, 90.0 * 200.0 / (c * c)));
    CHECK(almost(r::observe(d, v, c).dt, -2.0));
    CHECK(almost(r::observe(d, v, c, ZERO, {.light_delay = false}).pos.z, 200.0 / r::gamma(90.0, c)));
}
