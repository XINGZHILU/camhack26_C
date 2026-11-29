// Race rounds, points, banners and the single-player session.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "world/sim.hpp"

namespace ls {

void Race::start(const std::vector<Car*>& cars) {
    double t = world.t;
    entrants = cars;
    results.clear();
    go.reset();
    for (size_t i = 0; i < entrants.size(); ++i) {
        auto [p, h] = world.grid_slot(int(i));
        entrants[i]->teleport(p, h, t);
        entrants[i]->lap->reset(*entrants[i], t);
    }
    world.reset_obstacles();
    world.hold = std::set<Car*>(entrants.begin(), entrants.end());
    state = COUNTDOWN;
    until = t + countdown;
}

bool Race::set_ready(Car* car) {
    if (state != LOBBY || ready.count(car)) return false;
    ready.insert(car);
    return true;
}

void Race::remove(Car* car) {
    ready.erase(car);
    std::erase(entrants, car);
    std::erase_if(results, [car](const RaceResult& r) { return r.car == car; });  // the car is deleted next
}

bool Race::finished(const Car* car) const {
    return std::any_of(results.begin(), results.end(), [car](const RaceResult& r) { return r.car == car; });
}

std::vector<Car*> Race::standings() const {
    std::vector<Car*> out, rest;
    for (const RaceResult& r : results) out.push_back(r.car);
    for (Car* c : entrants)
        if (!finished(c)) rest.push_back(c);
    std::vector<std::pair<double, Car*>> keyed;
    for (Car* c : rest) keyed.push_back({-c->lap->progress(*c), c});
    std::stable_sort(keyed.begin(), keyed.end(), [](auto& a, auto& b) { return a.first < b.first; });
    for (auto& [k, c] : keyed) out.push_back(c);
    return out;
}

// Advance the state machine; true when it changed (clients need to know).
bool Race::update() {
    double t = world.t;
    if (state == COUNTDOWN) {
        if (t >= until) {
            state = RACING;
            go = t;
            first_finish.reset();
            world.hold.clear();
            for (Car* car : entrants) {
                car->lap->reset(*car, t);
                tau0[car] = car->tau;
            }
            return true;
        }
    } else if (state == RACING) {
        bool changed = false;
        for (Car* car : entrants)
            if (car->lap->laps >= laps && !finished(car)) {
                results.push_back({car, t - *go, car->tau - tau0[car]});
                if (!first_finish) first_finish = t;
                changed = true;
            }
        bool timeout = first_finish && t > *first_finish + grace;
        if (std::all_of(entrants.begin(), entrants.end(), [this](Car* c) { return finished(c); }) || timeout) {
            for (Car* c : standings())
                if (!finished(c)) results.push_back({c, std::nullopt, std::nullopt});
            state = RESULTS;
            until = t + show;
            return true;
        }
        return changed;
    } else if (state == RESULTS && t >= until) {
        state = LOBBY;
        entrants.clear();
        ready.clear();
        return true;
    }
    return false;
}

// Points for a finished round by finishing position (track clock), plus a bonus for the
// youngest driver: the finisher whose own clock ran the least during the race.
std::pair<std::map<Car*, int>, Car*> award_points(const std::vector<RaceResult>& results) {
    std::map<Car*, int> pts;
    Car* youngest = nullptr;
    double best = INF;
    for (size_t i = 0; i < results.size(); ++i) {
        const RaceResult& r = results[i];
        pts[r.car] = (r.wt && i < std::size(POINTS)) ? POINTS[i] : 0;
        if (r.wt && *r.pt < best) {
            best = *r.pt;
            youngest = r.car;
        }
    }
    if (youngest) pts[youngest] += YOUTH_BONUS;
    return {pts, youngest};
}

static std::string fmt(const char* f, auto... args) {
    char buf[256];
    std::snprintf(buf, sizeof buf, f, args...);
    return buf;
}

// (big, small) centre-screen texts for a race view.
std::pair<std::string, std::string> banner_text(const RaceView& v) {
    if (v.state == COUNTDOWN && v.entered)
        return {std::to_string(std::max(1, int(std::ceil(v.until - v.now)))), v.level->name + "\n" + v.level->tagline};
    if (v.state == RACING && v.entered && v.t < 1.2) return {"GO!", ""};
    if (v.state == RESULTS) {
        std::vector<std::string> lines{"RESULTS  " + v.level->name, "t = track clock, tau = driver's own clock", ""};
        for (size_t i = 0; i < v.results.size(); ++i) {
            const ResultRow& r = v.results[i];
            std::string line = fmt("%s%zu. %-12s ", r.name == v.you ? ">" : " ", i + 1, r.name.c_str());
            line += r.wt ? fmt("t %6.1f s  tau %6.1f s", *r.wt, *r.pt) : "DNF";
            lines.push_back(line);
        }
        if (v.youngest && !v.youngest->empty())
            lines.push_back(fmt("youngest driver (least proper time): %s  +%d points", v.youngest->c_str(), YOUTH_BONUS));
        if (!v.cup.empty()) {
            lines.push_back("");
            lines.insert(lines.end(), v.cup.begin(), v.cup.end());
        }
        lines.push_back("");
        lines.push_back(v.next);
        std::string out;
        for (size_t i = 0; i < lines.size(); ++i) out += (i ? "\n" : "") + lines[i];
        return {"", out};
    }
    return {"", ""};
}

std::vector<std::pair<Vec3, Vec3>> Session::photons() {
    std::vector<std::pair<Vec3, Vec3>> out;
    for (const Photon& ph : world().photons) out.push_back({ph.pos, ph.dir});
    return out;
}

std::vector<Body*> Session::bodies() {
    World& w = world();
    std::vector<Body*> out;
    for (Car* c : w.cars()) out.push_back(c);
    for (auto& c : w.crates) out.push_back(c.get());
    for (auto& s : w.sliders) out.push_back(s.get());
    return out;
}

// ------------------------------------------------------------------ single player
static std::vector<const Level*> cup_order(int cup) {
    std::vector<const Level*> out;
    for (int i : circuits::cups()[size_t(cup)].levels) out.push_back(&circuits::levels()[size_t(i)]);
    return out;
}

LocalSession::LocalSession(const Config& cfg, int laps, std::optional<unsigned> seed, std::string mode_, int cup_)
    : rng(seed ? *seed : std::random_device{}()), mode(std::move(mode_)),
      cup(std::clamp(cup_, 0, int(circuits::cups().size()) - 1)) {
    help = "W/S drive  A/D steer  Space use item  [ ] change c  Backspace back on track  G post FX  H help  Esc menu";
    cup_levels = cup_order(cup);
    const Level* first = mode == "gp" ? cup_levels[0] : &circuits::random_level(rng);
    world_ = std::make_unique<World>(cfg, first);
    for (Car* car : world_->cars()) points[car] = 0;
    race = std::make_unique<Race>(*world_, laps);
    race->start(world_->cars());
}

void LocalSession::next_round() {
    World& w = *world_;
    const Level* lv;
    if (mode == "gp") {
        if (round >= int(cup_levels.size())) {  // cup over: the next cup starts
            round = 0;
            for (Car* car : w.cars()) points[car] = 0;
            cup = (cup + 1) % int(circuits::cups().size());
            cup_levels = cup_order(cup);
        }
        ++round;
        lv = cup_levels[round - 1];
    } else {
        lv = &circuits::random_level(rng, w.level);
    }
    w.load_level(*lv);
    for (Car* car : w.cars()) car->shards = 0;
    race->start(w.cars());
}

void LocalSession::switch_map(int direction) {
    const auto& levels = circuits::levels();
    int step = direction < 0 ? int(levels.size()) - 1 : 1;
    int next = (world_->level->index + step) % int(levels.size());
    world_->load_level(levels[size_t(next)]);
    for (Car* car : world_->cars()) car->shards = 0;
    race->start(world_->cars());
}

void LocalSession::advance(double real_dt, double throttle, double steer) {
    Car* p = player();
    p->throttle = throttle;
    p->steer = steer;
    world_->step(std::min(real_dt, 0.05));
    if (race->update() && race->state == RESULTS) {
        auto [pts, young] = award_points(race->results);
        youngest = young ? std::optional(young->kind) : std::nullopt;
        for (auto& [car, n] : pts) points[car] += n;
        if (mode == "gp" && round == int(cup_levels.size())) race->until += 6.0;  // longer podium after the final
    }
    if (race->state == LOBBY) next_round();
}

std::vector<std::string> LocalSession::cup_lines() const {
    std::vector<std::pair<Car*, int>> table(points.begin(), points.end());
    std::vector<Car*> order = world_->cars();  // stable tie order: insertion order of the cars
    std::stable_sort(table.begin(), table.end(), [&](auto& a, auto& b) {
        if (a.second != b.second) return a.second > b.second;
        return std::find(order.begin(), order.end(), a.first) < std::find(order.begin(), order.end(), b.first);
    });
    std::string head = "SEASON POINTS";
    int n = int(cup_levels.size());
    if (mode == "gp") {
        std::string title = circuits::cups()[size_t(cup)].name;
        std::transform(title.begin(), title.end(), title.begin(), ::toupper);
        head = fmt("%s  race %d/%d", title.c_str(), round, n);
        if (round == n && race->state == RESULTS && !table.empty()) {
            std::string name = table[0].first->kind;
            std::transform(name.begin(), name.end(), name.begin(), ::toupper);
            head = title + " CHAMPION: " + name + " !";
        }
    }
    std::vector<std::string> out{head};
    for (size_t i = 0; i < table.size(); ++i)
        out.push_back(fmt("%zu. %-12s %3d pts", i + 1, table[i].first->kind.c_str(), table[i].second));
    return out;
}

RaceView LocalSession::race_view() {
    Race& r = *race;
    World& w = *world_;
    Car* p = player();
    std::vector<Car*> order = r.standings();
    RaceView v;
    v.level = w.level;
    v.state = r.state;
    v.laps = r.laps;
    v.lap = std::min(p->lap->laps + 1, r.laps);
    auto it = std::find(order.begin(), order.end(), p);
    if (it != order.end()) v.position = int(it - order.begin()) + 1;
    v.count = int(r.entrants.size());
    v.entered = std::find(r.entrants.begin(), r.entrants.end(), p) != r.entrants.end();
    v.finished = r.finished(p);
    v.now = w.t;
    v.until = r.until;
    v.t = r.go ? w.t - *r.go : 0.0;
    v.tau = p->tau - (r.tau0.count(p) ? r.tau0[p] : p->tau);
    for (const RaceResult& res : r.results)  // finished: the clocks stop at the line
        if (res.car == p && res.wt && res.pt) {
            v.t = *res.wt;
            v.tau = *res.pt;
        }
    v.last_lap = p->lap->last;
    v.you = p->kind;
    v.cup = cup_lines();
    if (r.state == RESULTS) v.youngest = youngest;
    if (mode == "gp" && round < int(cup_levels.size())) v.next = "next race: " + cup_levels[round]->name;
    for (const RaceResult& res : r.results) v.results.push_back({res.car->kind, res.wt, res.pt});
    for (Car* c : order) v.standings.push_back({c->kind, c->colour, c == p});
    return v;
}

bool LocalSession::handle_key(const std::string& key) {
    if (key == "backspace")
        world_->respawn_on_track(*player());
    else if (key == "space")
        player()->use_item = true;
    else
        return false;
    return true;
}

std::vector<Car*> LocalSession::other_cars() {
    std::vector<Car*> out;
    for (auto& a : world_->ai) out.push_back(a.get());
    return out;
}

std::optional<std::string> LocalSession::label(const Body& body, double tau) {
    for (auto& a : world_->ai)
        if (a.get() == &body) return fmt("%s  tau %.1f", body.kind.c_str(), tau);
    return std::nullopt;
}

}  // namespace ls
