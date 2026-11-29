#include "net/server.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>

namespace ls::net {

int item_code(const std::string& item) {
    return item == "rocket" ? 1 : item == "photon" ? 2 : item == "armour" ? 3 : 0;
}

void Client::send_raw(const std::string& data) {
    if (link->buffered() > (1u << 21)) {  // hopelessly behind: drop the client
        link->close();
        return;
    }
    link->write(data);
}

static std::string clean_name(const std::string& name) {
    std::string out;
    for (unsigned char ch : name)
        if (ch >= 0x20 && ch != 0x7f) out += char(ch);
    size_t a = out.find_first_not_of(' '), b = out.find_last_not_of(' ');
    out = a == std::string::npos ? "" : out.substr(a, b - a + 1);
    size_t chars = 0, end = 0;  // first 16 characters (not bytes), keeping UTF-8 valid
    for (; end < out.size(); ++end)
        if ((static_cast<unsigned char>(out[end]) & 0xC0) != 0x80 && ++chars > 16) break;
    return out.substr(0, end);
}

static double clamp1(double x) { return std::max(-1.0, std::min(1.0, x)); }
static double rnd(double x, int places) {
    double k = std::pow(10.0, places);
    return std::round(x * k) / k;
}

Server::Server(const Config& cfg, int laps, const Level* level, std::optional<unsigned> seed)
    : rng(seed ? *seed : std::random_device{}()) {
    if (!level) level = &circuits::random_level(rng);
    world = std::make_unique<World>(cfg, level, false, false);
    race = std::make_unique<Race>(*world, laps);
}

Server::~Server() { stop(); }

// ------------------------------------------------------------------ players
Client* Server::join(const std::string& raw_name, std::shared_ptr<Link> link) {
    if (int(clients.size()) >= MAX_PLAYERS)
        throw std::invalid_argument("server full (" + std::to_string(MAX_PLAYERS) + " players)");
    std::set<int> used;
    std::set<std::string> names;
    for (auto& [cid, c] : clients) {
        used.insert(c->colour);
        names.insert(c->name);
    }
    int colour = 0;
    while (used.count(colour)) ++colour;
    std::string name = clean_name(raw_name);
    if (name.empty()) name = "player" + std::to_string(next_id);
    while (names.count(name)) name += "'";
    World& w = *world;
    Car* car = w.add_player(name, COLOURS[colour]);
    if (race->state != LOBBY) {  // round running: wait at the back of the grid
        auto [p, h] = w.grid_slot(int(race->entrants.size()) + colour);
        car->teleport(p, h, w.t);
    }
    car->lap->reset(*car, w.t);
    net_id[car] = next_id;
    auto client = std::make_unique<Client>(Client{next_id, name, colour, car, std::move(link), {}, {0.0, 0.0}, 0});
    Client* c = client.get();
    clients[next_id++] = std::move(client);
    c->send({{"t", "welcome"}, {"v", VERSION}, {"id", c->id}, {"laps", race->laps}, {"time", w.t},
             {"cfg", config_to_json(*w.cfg)}, {"level", w.level->index}});
    broadcast_players();
    broadcast(race_message());
    return c;
}

void Server::leave(Client* client) {
    auto it = clients.find(client->id);
    if (it == clients.end() || it->second.get() != client) return;
    std::unique_ptr<Client> keep = std::move(it->second);
    clients.erase(it);
    race->remove(keep->car);
    net_id.erase(keep->car);
    world->remove_player(keep->car);
    broadcast_players();
    broadcast(race_message());
}

json Server::race_message() const {
    const Race& r = *race;
    auto ids = [this](auto& cars) {
        json out = json::array();
        for (Car* c : cars) out.push_back(net_id.count(c) ? net_id.at(c) : 0);
        return out;
    };
    json results = json::array();
    for (const RaceResult& res : r.results)
        results.push_back({net_id.count(res.car) ? net_id.at(res.car) : 0, res.car->kind,
                           res.wt ? json(*res.wt) : json(nullptr), res.pt ? json(*res.pt) : json(nullptr)});
    std::vector<std::pair<std::string, int>> pts(points.begin(), points.end());
    std::stable_sort(pts.begin(), pts.end(), [](auto& a, auto& b) { return a.second > b.second; });
    if (pts.size() > 8) pts.resize(8);
    json jp = json::array();
    for (auto& [n, p] : pts) jp.push_back({n, p});
    return {{"t", "race"}, {"state", r.state}, {"until", r.until}, {"go", r.go ? json(*r.go) : json(nullptr)},
            {"laps", r.laps}, {"level", world->level->index}, {"ready", ids(r.ready)}, {"entrants", ids(r.entrants)},
            {"results", results}, {"youngest", youngest ? json(*youngest) : json(nullptr)}, {"points", jp}};
}

void Server::on_message(Client* client, const json& msg) {
    std::string kind = msg.value("t", "");
    if (kind == "input") {
        auto finite = [&](const char* k) { return msg.contains(k) && msg[k].is_number() && std::isfinite(msg[k].get<double>()); };
        if (msg.contains("seq") && msg["seq"].is_number_integer() && finite("thr") && finite("steer")) {
            client->inputs.push_back({msg["seq"].get<int>(), clamp1(msg["thr"].get<double>()), clamp1(msg["steer"].get<double>())});
            while (client->inputs.size() > MAX_QUEUE) client->inputs.pop_front();
        }
    } else if (kind == "ready") {
        if (race->set_ready(client->car)) broadcast(race_message());
    } else if (kind == "use") {
        client->car->use_item = true;
    } else if (kind == "respawn" && !world->hold.count(client->car)) {
        world->respawn_on_track(*client->car);
    }
}

// ------------------------------------------------------------------- tick
// One authoritative step of world time (TICK).
void Server::tick() {
    World& w = *world;
    for (auto& [cid, c] : clients) {
        while (c->inputs.size() > JITTER_BUFFER) {  // client ran ahead: drop the oldest
            c->ack = std::get<0>(c->inputs.front());
            c->inputs.pop_front();
        }
        if (!c->inputs.empty()) {  // one input per tick; repeat the last if late
            auto [s, thr, st] = c->inputs.front();
            c->inputs.pop_front();
            c->ack = s;
            c->last_input = {thr, st};
        }
        c->car->throttle = c->last_input.first;  // the world holds cars on the grid
        c->car->steer = c->last_input.second;
    }
    std::vector<Car*> lapped = w.advance(TICK);
    std::map<Car*, Client*> by_car;
    for (auto& [cid, c] : clients) by_car[c->car] = c.get();
    for (Car* car : lapped)
        if (by_car.count(car) && car->lap->last)
            by_car[car]->send({{"t", "lap"}, {"laps", car->lap->laps}, {"proper", car->lap->last->first},
                               {"world", car->lap->last->second}});
    for (auto& [car, info] : w.events)
        if (by_car.count(car)) {
            json m = collision_to_json(info);
            m["t"] = "hit";
            by_car[car]->send(m);
        }
    if (!w.flashes.empty()) {  // crash and photon flashes, for everybody
        json list = json::array();
        for (const Flash& f : w.flashes)
            if (f.energy > 20.0) list.push_back({rnd(f.pos.x, 2), rnd(f.pos.z, 2), rnd(f.energy, 1)});
        broadcast({{"t", "flash"}, {"list", list}});
    }
    bool changed = race->update();
    if (changed && race->state == RESULTS) {  // season points, youngest-driver bonus
        auto [pts, young] = award_points(race->results);
        youngest = young ? std::optional(young->kind) : std::nullopt;
        for (auto& [car, p] : pts) points[car->kind] += p;
    }
    bool all_ready = !w.players.empty();
    for (auto& p : w.players) all_ready = all_ready && race->ready.count(p.get());
    if (race->state == LOBBY && all_ready) {  // everybody is ready: a new round on a random level
        w.load_level(circuits::random_level(rng, w.level));
        std::vector<Car*> ps;
        for (auto& p : w.players) {
            p->shards = 0;
            ps.push_back(p.get());
        }
        race->start(ps);
        std::printf("round on %s with %zu player(s)\n", w.level->name.c_str(), ps.size());
        std::fflush(stdout);
        changed = true;
    }
    if (changed) broadcast(race_message());
    if (++ticks % SNAP_EVERY == 0) send_snapshots();
}

void Server::send_snapshots() {
    World& w = *world;
    json cars = json::array(), crates = json::array(), order = json::array(), photons = json::array();
    for (auto& [cid, c] : clients) {
        Car& k = *c->car;
        cars.push_back({cid, rnd(k.pos.x, 5), rnd(k.pos.z, 5), rnd(k.heading, 6), rnd(k.speed, 6), rnd(k.tau, 6), k.gen,
                        k.lap->laps, rnd(k.slip, 5), item_code(k.item), rnd(std::max(0.0, k.rocket_until - k.tau), 4),
                        rnd(std::max(0.0, k.armour_until - k.tau), 4), rnd(k.pos.y, 4), rnd(k.vy, 4), int(k.air),
                        k.shards});
    }
    for (auto& b : w.crates)
        crates.push_back({rnd(b->pos.x, 3), rnd(b->pos.z, 3), rnd(b->vel.x, 3), rnd(b->vel.z, 3), rnd(b->heading, 4),
                          rnd(b->tau, 3), b->gen});
    if (race->state == RACING || race->state == RESULTS)
        for (Car* c : race->standings()) order.push_back(net_id.count(c) ? net_id[c] : 0);
    for (const Photon& ph : w.photons)
        photons.push_back({rnd(ph.pos.x, 3), rnd(ph.pos.z, 3), rnd(ph.dir.x, 5), rnd(ph.dir.z, 5)});
    json pickups = json::array(), shards = json::array();
    for (auto& pk : w.pickups) pickups.push_back(int(w.t >= pk.until));
    for (auto& sh : w.shards) shards.push_back(int(w.t >= sh.until));
    json body{{"time", w.t}, {"cars", cars}, {"crates", crates}, {"order", order}, {"photons", photons},
              {"pickups", pickups}, {"shards", shards}};
    std::string text = body.dump();
    std::vector<Client*> cs;
    for (auto& [cid, c] : clients) cs.push_back(c.get());
    for (Client* c : cs) c->send_raw("{\"t\":\"snap\",\"ack\":" + std::to_string(c->ack) + "," + text.substr(1) + "\n");
}

void Server::broadcast(const json& msg) {
    std::string data = encode(msg);
    std::vector<Client*> cs;
    for (auto& [cid, c] : clients) cs.push_back(c.get());
    for (Client* c : cs) c->send_raw(data);
}

void Server::broadcast_players() {
    json list = json::array();
    for (auto& [cid, c] : clients) {
        const Colour& col = COLOURS[c->colour];
        list.push_back({cid, c->name, {col[0], col[1], col[2]}});
    }
    broadcast({{"t", "players"}, {"list", list}});
}

}  // namespace ls::net
