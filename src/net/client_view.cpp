// NetSession: the game-facing side (what the HUD and renderer read).
#include <algorithm>
#include <cstdio>

#include "net/client.hpp"

namespace ls::net {

std::vector<Flash> NetSession::flash_events() {
    std::vector<Flash> out;
    out.swap(flash_queue_);
    return out;
}

// Extrapolate: light moves at exactly c.
std::vector<std::pair<Vec3, Vec3>> NetSession::photons() {
    double dt = world_->t - t_server, c = world_->cfg->c;
    std::vector<std::pair<Vec3, Vec3>> out;
    for (auto& [p, d] : photon_list_) out.push_back({vadd(p, vscale(d, c * dt)), d});
    return out;
}

std::vector<Car*> NetSession::other_cars() {
    std::vector<Car*> out;
    for (auto& [cid, car] : remote)
        if (!car->times.empty()) out.push_back(car.get());
    return out;
}

std::vector<Body*> NetSession::bodies() {
    std::vector<Body*> out{player_.get()};
    for (Car* c : other_cars()) out.push_back(c);
    for (auto& c : world_->crates) out.push_back(c.get());
    for (auto& s : world_->sliders) out.push_back(s.get());
    return out;
}

std::optional<std::string> NetSession::label(const Body& body, double tau) {
    for (auto& [cid, car] : remote)
        if (car.get() == &body) {
            char buf[64];
            std::snprintf(buf, sizeof buf, "%s  tau %.1f", body.kind.c_str(), tau);
            return std::string(buf);
        }
    return std::nullopt;
}

bool NetSession::handle_key(const std::string& key) {
    if (key == "space" && !player_->item.empty()) {
        if (player_->item == "rocket") player_->rocket_until = player_->tau + world_->cfg->rocket_time;  // predict at once
        send({{"t", "use"}});
    } else if (key == "enter") {
        send({{"t", "ready"}});
    } else if (key == "backspace") {
        send({{"t", "respawn"}});
    } else {
        return false;
    }
    return true;
}

double NetSession::tau_at_go() {
    if (race["go"].is_null()) return tau_go_.second;
    double go = race["go"].get<double>();
    Car& p = *player_;
    if (tau_go_.first != go && !p.times.empty() && p.times.front() <= go && go <= world_->t)
        tau_go_ = {go, p.state_at(go).tau};
    return tau_go_.second;
}

static bool contains(const json& arr, int id) {
    return arr.is_array() && std::find(arr.begin(), arr.end(), json(id)) != arr.end();
}

RaceView NetSession::race_view() {
    World& w = *world_;
    Car& p = *player_;
    std::string state = race.value("state", LOBBY);
    std::map<int, std::pair<std::string, Colour>> names{{id, {p.kind, p.colour}}};
    for (auto& [cid, c] : remote) names[cid] = {c->kind, c->colour};
    std::vector<int> ord;
    for (int cid : order)
        if (names.count(cid)) ord.push_back(cid);
    bool entered = contains(race["entrants"], id);
    std::optional<double> go;
    if (race.contains("go") && race["go"].is_number()) go = race["go"].get<double>();
    RaceView v;
    char buf[160];
    if (state == LOBBY) {
        std::snprintf(buf, sizeof buf, "press Enter when ready (%zu/%zu ready)", race.value("ready", json::array()).size(),
                      names.size());
        v.note = std::string(buf) + (contains(race["ready"], id) ? " - you are ready" : "");
        if (!invite.empty()) *v.note += "  |  " + invite;
    } else if (!entered && (state == COUNTDOWN || state == RACING)) {
        v.note = "round in progress - you start in the next one";
    }
    double lag = pending.size() * TICK * 1000;
    v.level = w.level;
    v.state = state;
    v.laps = laps;
    v.lap = std::min(my_laps + 1, laps);
    if (auto it = std::find(ord.begin(), ord.end(), id); it != ord.end()) v.position = int(it - ord.begin()) + 1;
    v.count = int(race.value("entrants", json::array()).size());
    v.entered = entered;
    std::optional<double> my_wt, my_pt;
    for (auto& r : race.value("results", json::array())) {
        std::optional<double> wt, pt;
        if (r[2].is_number()) wt = r[2].get<double>();
        if (r[3].is_number()) pt = r[3].get<double>();
        if (r[0].get<int>() == id && wt) {
            v.finished = true;
            my_wt = wt;
            my_pt = pt;
        }
        v.results.push_back({r[1].get<std::string>(), wt, pt});
    }
    v.now = w.t;
    v.until = race.value("until", 0.0);
    v.t = my_wt ? *my_wt : go ? w.t - *go : 0.0;  // finished: the clocks stop at the line
    v.tau = my_pt ? *my_pt : go ? p.tau - tau_at_go() : 0.0;
    v.last_lap = last_lap;
    v.you = p.kind;
    std::snprintf(buf, sizeof buf, "%zu player(s), inputs confirmed after ~%.0f ms", names.size(), lag);
    v.network = std::string(buf) + (connected ? "" : " - DISCONNECTED");
    if (state == RESULTS && race.contains("youngest") && race["youngest"].is_string())
        v.youngest = race["youngest"].get<std::string>();
    v.cup = {"SEASON POINTS"};
    int i = 1;
    for (auto& e : race.value("points", json::array())) {
        std::snprintf(buf, sizeof buf, "%d. %-12s %3d pts", i++, e[0].get<std::string>().c_str(), e[1].get<int>());
        v.cup.push_back(buf);
    }
    for (int cid : ord) v.standings.push_back({names[cid].first, names[cid].second, cid == id});
    return v;
}

std::pair<std::string, std::string> NetSession::banner() {
    if (error || !connected) return {"", error.value_or("Disconnected from server")};
    return banner_text(race_view());
}

}  // namespace ls::net
