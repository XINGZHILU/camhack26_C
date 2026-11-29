// Gameplay, power-up and cup tests (ported from tests/test_sim.py).
#include "helpers.hpp"
#include "world/sim.hpp"

using namespace ls;
using namespace ls::test;
namespace r = ls::rel;

static std::unique_ptr<World> lone_world(int level = 0) {
    auto w = std::make_unique<World>(Config{}, &circuits::levels()[level], false);
    w->crates.clear();
    w->sliders.clear();
    return w;
}

TEST_CASE("barrier keeps cars on track and absorbs energy", "[gameplay]") {
    auto w = lone_world();
    Car* p = w->player;
    const Track& tr = *w->track;
    double c = w->cfg->c;
    p->teleport(tr.point(100.0, 0.0), tr.heading(100.0) + 0.6, w->t);  // aimed at the outer wall
    p->set_velocity(vscale(p->forward(), 0.9 * c));
    double e0 = r::energy(p->mass, p->vel, c);
    for (int i = 0; i < 60; ++i) {
        w->advance(1.0 / 60.0);
        CHECK(std::abs(tr.project(p->pos.x, p->pos.z).second) <= tr.wall - p->radius + 1e-6);
        CHECK(vlen(p->vel) < c);
    }
    REQUIRE(p->wall_hit);
    CHECK((*p->wall_hit)[1] < (*p->wall_hit)[0]);
    CHECK(r::energy(p->mass, p->vel, c) < e0);
}

TEST_CASE("boost pad adds rapidity once", "[gameplay]") {
    auto w = lone_world();
    Car* p = w->player;
    const Track& tr = *w->track;
    double c = w->cfg->c;
    const Pad& pad = tr.pads[0];
    p->teleport(tr.point(pad.s0 - 30.0, (pad.lat0 + pad.lat1) / 2), tr.heading(pad.s0 - 30.0), w->t);
    p->set_velocity(vscale(p->forward(), 0.986 * c));
    double phi0 = r::rapidity(p->speed, c);
    for (int i = 0; i < 60; ++i) w->advance(1.0 / 120.0);
    REQUIRE(p->boost);
    auto [before, kick, after, tau] = *p->boost;
    CHECK(almost(r::rapidity(after, c) - r::rapidity(before, c), w->cfg->boost_rapidity, 9));
    CHECK(p->speed > w->cfg->max_beta * c);
    CHECK(p->speed < c);
    CHECK(r::rapidity(p->speed, c) < phi0 + w->cfg->boost_rapidity + 1e-9);
}

TEST_CASE("prediction code matches the world", "[gameplay]") {
    for (int level = 0; level < 3; ++level) {
        auto w = lone_world(level);
        Car* p = w->player;
        Car twin(w->cfg, w->track, 0.0, 0.0);
        twin.teleport(p->pos, p->heading, w->t);
        for (int k = 0; k < 600; ++k) {
            for (Car* car : {p, &twin}) {
                car->throttle = 1.0;
                car->steer = std::sin(k / 40.0);
            }
            w->advance(1.0 / 60.0);
            drive_alone(twin, *w->track, 1.0 / 60.0);
        }
        CHECK(vlen(vsub(p->pos, twin.pos)) < 1e-9);
        CHECK(p->speed == twin.speed);
        CHECK(p->heading == twin.heading);
        CHECK(p->tau == twin.tau);
    }
}

TEST_CASE("AI racers lap every level", "[gameplay]") {
    for (const Level& lv : circuits::levels()) {
        INFO(lv.name);
        World w(Config{}, &lv, true, false);
        const Track& tr = *w.track;
        bool inside = true;
        while (w.t < 110.0) {
            w.advance(1.0 / 30.0);
            for (auto& car : w.ai) {
                Projection p = tr.project_near(car->pos.x, car->pos.z, car->seg);
                inside = inside && std::abs(p.lateral) <= tr.wall_of(p);
            }
        }
        CHECK(inside);
        int min_laps = 99;
        for (auto& car : w.ai) min_laps = std::min(min_laps, car->lap->laps);
        CHECK(min_laps >= 1);
    }
}

TEST_CASE("Grand Prix races its cup in order", "[cup]") {
    LocalSession s(Config{}, 1, 3u, "gp", 2);
    const circuits::Cup& cup = circuits::cups()[2];
    REQUIRE(s.cup_levels.size() == 4);
    for (int i = 0; i < 4; ++i) CHECK(s.cup_levels[size_t(i)]->index == cup.levels[size_t(i)]);
    CHECK(s.world().level == s.cup_levels[0]);
    CHECK(s.cup_lines()[0] == "DOPPLER CUP  race 1/4");
    for (int round = 2; round <= 4; ++round) {
        s.next_round();
        CHECK(s.world().level->index == cup.levels[size_t(round - 1)]);
    }
    s.next_round();  // the next cup
    CHECK(s.cup == 3);
    CHECK(s.world().level->index == circuits::cups()[3].levels[0]);
}

TEST_CASE("single player rounds change level", "[gameplay]") {
    LocalSession s(Config{}, 1, 2u);
    World& w = s.world();
    Race& race = *s.race;
    const Level* first = w.level;
    CHECK(race.state == COUNTDOWN);
    CHECK(race.entrants == w.cars());
    Vec3 grid = w.player->pos;
    for (int i = 0; i < 60; ++i) s.advance(1.0 / 60, 1.0, 0.0);
    CHECK(w.player->pos == grid);  // held during the countdown
    while (race.state != RACING) s.advance(1.0 / 60, 1.0, 0.0);
    for (Car* car : race.entrants) car->lap->laps = 1;  // everybody "finishes"
    s.advance(1.0 / 60, 0.0, 0.0);
    REQUIRE(race.state == RESULTS);
    std::string small = s.banner().second;
    CHECK(small.substr(0, small.find('\n')) == "RESULTS  " + first->name);
    while (race.state == RESULTS) s.advance(1.0 / 20, 0.0, 0.0);
    CHECK(race.state == COUNTDOWN);
    CHECK(w.level != first);
    CHECK(w.player->track == &w.level->track());
}

TEST_CASE("race clocks stop when you finish", "[gameplay]") {
    LocalSession s(Config{}, 1, 2u);
    Race& race = *s.race;
    while (race.state != RACING) s.advance(1.0 / 60, 1.0, 0.0);
    for (int i = 0; i < 60; ++i) s.advance(1.0 / 60, 1.0, 0.0);
    s.player()->lap->laps = 1;  // only you finish; the round goes on
    s.advance(1.0 / 60, 0.0, 0.0);
    REQUIRE(race.state == RACING);
    RaceView at_line = s.race_view();
    REQUIRE(at_line.finished);
    for (int i = 0; i < 120; ++i) s.advance(1.0 / 60, 0.0, 0.0);
    RaceView later = s.race_view();
    CHECK(later.t == at_line.t);
    CHECK(later.tau == at_line.tau);
    CHECK(later.tau == *race.results[0].pt);
}

TEST_CASE("local session can cycle maps", "[gameplay]") {
    LocalSession s(Config{}, 1, 2u);
    int count = int(circuits::levels().size());
    int initial = s.world().level->index;

    for (int i = 1; i <= count; ++i) {
        s.switch_map(1);
        CHECK(s.world().level->index == (initial + i) % count);
    }
    CHECK(s.race->state == COUNTDOWN);

    for (int i = 1; i <= count; ++i) {
        s.switch_map(-1);
        CHECK(s.world().level->index == (initial + count - i % count) % count);
    }
}

TEST_CASE("photon blast conserves four-momentum and boosts the shooter", "[powerups]") {
    auto w = lone_world();
    Car* p = w->player;
    double c = w->cfg->c;
    p->set_velocity(vscale(p->forward(), 0.8 * c));
    double E0 = r::energy(p->mass, p->vel, c);
    Vec3 p0 = r::momentum(p->mass, p->vel, c);
    w->fire_photon(*p);
    const Photon& ph = w->photons.back();
    CHECK(almost(ph.energy, w->cfg->photon_energy * std::sqrt(0.2 / 1.8), 6));
    CHECK(p->speed > 0.8 * c);
    CHECK(p->speed < c);
    Vec3 expected = r::velocity_from_energy_momentum(E0 - ph.energy, vsub(p0, vscale(ph.dir, ph.energy / c)), c);
    CHECK(vlen(vsub(p->vel, expected)) < 1e-9);
}

TEST_CASE("photon punch depends on the target's frame", "[powerups]") {
    auto w = lone_world();
    double c = w->cfg->c;
    std::vector<double> results;
    for (double beta : {0.9, -0.9}) {
        Crate target(w->cfg, {0.0, 0.0, 0.0}, 3.0, 1.0);
        target.set_velocity({0.0, 0.0, beta * c});
        Photon ph{w->player, {0.0, 1.0, 50.0}, {0.0, 0.0, -1.0}, 2000.0, w->t};
        Vec3 v0 = target.vel;
        w->absorb(ph, target);
        results.push_back(std::abs(r::rapidity(target.vel.z, c) - r::rapidity(v0.z, c)));
        CHECK(vlen(target.vel) < c);
    }
    CHECK(results[0] > 10.0 * results[1]);  // D^2 = (1+b)/(1-b): 361x more energy
}

TEST_CASE("knocked car keeps heading and slides", "[powerups]") {
    auto w = lone_world();
    Car* p = w->player;
    double c = w->cfg->c, h = p->heading;
    p->set_velocity(vscale(p->forward(), 0.5 * c));
    p->set_velocity(vadd(p->vel, vscale(p->right(), 20.0)));  // a shove from the left
    CHECK(std::abs(p->heading - h) < 0.2);
    CHECK(p->slip > 0.0);
    for (int i = 0; i < 120; ++i) w->advance(1.0 / 60.0);
    CHECK(p->slip == 0.0);
    CHECK(vlen(p->vel) < c);
}

TEST_CASE("pickups give items and items work", "[powerups]") {
    auto w = lone_world();
    Car* p = w->player;
    Collectible& pk = w->pickups[0];
    p->teleport({pk.pos.x, 0.0, pk.pos.z}, p->heading, w->t);
    w->advance(1.0 / 60.0);
    CHECK((p->item == "rocket" || p->item == "photon" || p->item == "armour"));
    CHECK(pk.until > w->t);
    p->item = "armour";
    p->use_item = true;
    w->advance(1.0 / 60.0);
    CHECK(p->armoured());
    CHECK(p->inertia() == p->mass * w->cfg->armour_factor);
    p->item = "rocket";
    p->use_item = true;
    p->throttle = 1.0;
    w->advance(1.0 / 60.0);
    CHECK(p->rocket_until > p->tau);
}

TEST_CASE("points and youngest driver bonus", "[cup]") {
    World w(Config{}, &circuits::levels()[0]);
    auto cs = w.cars();
    auto [pts, young] = award_points({{cs[0], 50.0, 30.0}, {cs[1], 51.0, 25.0}, {cs[2], 60.0, 40.0},
                                      {cs[3], std::nullopt, std::nullopt}});
    CHECK(young == cs[1]);
    CHECK(pts[cs[0]] == 10);
    CHECK(pts[cs[1]] == 7 + YOUTH_BONUS);
    CHECK(pts[cs[2]] == 5);
    CHECK(pts[cs[3]] == 0);
}

TEST_CASE("shards add rapidity with diminishing speed", "[cup]") {
    World w(Config{}, &circuits::levels()[0], false);
    Car* p = w.player;
    double c = w.cfg->c;
    std::vector<double> speeds;
    for (int n = 0; n <= w.cfg->max_shards; ++n) {
        p->shards = n;
        speeds.push_back(p->top_speed());
        CHECK(almost(r::rapidity(p->top_speed(), c) - r::rapidity(w.cfg->max_beta * c, c), n * w.cfg->shard_rapidity, 9));
    }
    for (size_t i = 2; i < speeds.size(); ++i) CHECK(speeds[i] - speeds[i - 1] < speeds[i - 1] - speeds[i - 2]);
    CHECK(speeds.back() < c);
}

TEST_CASE("ramp launches a fast car and it lands", "[cup]") {
    const Level& lv = circuits::levels()[0];
    World w(Config{}, &lv, false);
    w.crates.clear();
    w.sliders.clear();
    Car* p = w.player;
    const Track& tr = *w.track;
    double s_ramp = lv.ramps[0].frac * tr.length;
    p->teleport(tr.point(s_ramp - 120.0), tr.heading(s_ramp - 120.0), w.t);
    p->set_velocity(vscale(p->forward(), 0.9 * w.cfg->c));
    bool flew = false, above = true;
    for (int i = 0; i < 400; ++i) {
        w.advance(1.0 / 60.0);
        flew = flew || p->air;
        above = above && p->pos.y >= tr.height(p->pos.x, p->pos.z) - 1e-6;
        CHECK(vlen(p->vel) < w.cfg->c);
    }
    CHECK(above);
    CHECK(flew);
    CHECK_FALSE(p->air);
    REQUIRE(p->last_air);
    CHECK((*p->last_air)[1] > (*p->last_air)[0]);  // longer in track time: time dilation
}

TEST_CASE("cars hug hilly roads and only fly briefly", "[world]") {
    for (const Level& lv : circuits::levels()) {
        World w(Config{}, &lv, true, false);
        const Track& tr = *w.track;
        long frames = 0, air = 0;
        double highest = 0.0;
        while (w.t < 40.0) {
            w.advance(1.0 / 60.0);
            for (auto& car : w.ai) {
                ++frames;
                air += car->air;
                highest = std::max(highest, car->pos.y - tr.height(car->pos.x, car->pos.z));
            }
        }
        INFO(lv.name);
        CHECK(double(air) / frames < 0.1);
        CHECK(highest < 12.0);
    }
}
