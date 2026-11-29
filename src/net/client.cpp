#include "net/client.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>

namespace ls::net {

static const char* const ITEM_NAMES[] = {"", "rocket", "photon", "armour"};

NetSession::NetSession(const std::string& host, int port, const std::string& name, double timeout) {
    multiplayer = true;
    can_change_c = false;
    help = "W/S drive  A/D steer  Space use item  Enter ready  Backspace respawn  G post FX  H help  Esc menu";
    asio::ip::tcp::resolver resolver(io_);
    auto endpoints = resolver.resolve(host, std::to_string(port));
    // Connect with a timeout: run the asynchronous connect for at most `timeout` seconds.
    std::error_code ec = asio::error::would_block;
    asio::async_connect(sock_, endpoints, [&](const std::error_code& e, const auto&) { ec = e; });
    io_.run_for(std::chrono::milliseconds(int(timeout * 1000)));
    if (ec) {
        sock_.close();
        if (ec == asio::error::would_block)
            throw std::runtime_error("connection timed out\ncheck the address; the host's firewall or the Wi-Fi may "
                                     "be blocking it");
#ifdef __APPLE__
        if (ec == asio::error::host_unreachable)
            throw std::runtime_error(ec.message() + "\nallow your terminal app in System Settings > Privacy & "
                                     "Security > Local Network");
#endif
        if (ec == asio::error::connection_refused)
            throw std::runtime_error(ec.message() + "\nno race server there: use the \"join at\" address from "
                                     "the host's lobby");
        throw std::runtime_error(ec.message());
    }
    io_.restart();
    sock_.set_option(asio::ip::tcp::no_delay(true));
    send({{"t", "hello"}, {"v", VERSION}, {"name", name}});
    asio::streambuf buf;
    asio::read_until(sock_, buf, '\n');
    std::string line{std::istreambuf_iterator<char>(&buf), {}};
    size_t nl = line.find('\n');
    std::string rest = line.substr(nl + 1);
    json welcome = decode(line.substr(0, nl));
    if (welcome.value("t", "") != "welcome" || welcome.value("v", 0) != VERSION)
        throw std::runtime_error(welcome.value("msg", "incompatible server (need protocol v" + std::to_string(VERSION) + ")"));
    id = welcome.at("id").get<int>();
    laps = welcome.at("laps").get<int>();
    Config cfg = config_from_json(welcome.at("cfg"));
    world_ = std::make_unique<World>(cfg, &circuits::levels().at(welcome.at("level").get<int>()), false, false);
    world_->t = t_local = t_server = welcome.at("time").get<double>();
    player_ = std::make_unique<Car>(world_->cfg, world_->track, 0.0, 0.0, -1.0, name);
    player_->respawn(world_->t);
    player_->gen = -1;  // the first snapshot replaces this history
    race = {{"state", "lobby"}, {"until", 0.0}, {"go", nullptr}, {"laps", laps}, {"ready", json::array()},
            {"entrants", json::array()}, {"results", json::array()}, {"level", welcome.at("level")}};
    std::string leftover = rest;
    reader_ = std::thread([this, leftover] {
        std::string pending_text = leftover;
        size_t p;
        while ((p = pending_text.find('\n')) != std::string::npos) {
            try {
                std::lock_guard lock(mu_);
                inbox_.push_back(decode(pending_text.substr(0, p)));
            } catch (const std::exception&) {
            }
            pending_text.erase(0, p + 1);
        }
        read_loop_with(pending_text);
    });
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);  // the player list follows
    while (!got_players && std::chrono::steady_clock::now() < deadline) {
        poll();
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
}

NetSession::~NetSession() {
    close();
    if (reader_.joinable()) reader_.join();
    std::error_code ec;
    sock_.close(ec);
}

void NetSession::read_loop_with(std::string text) {
    try {
        char chunk[4096];
        while (true) {
            size_t p;
            while ((p = text.find('\n')) != std::string::npos) {
                json m = decode(text.substr(0, p));
                text.erase(0, p + 1);
                std::lock_guard lock(mu_);
                inbox_.push_back(std::move(m));
            }
            if (text.size() > MAX_LINE) break;
            size_t n = sock_.read_some(asio::buffer(chunk));
            text.append(chunk, n);
        }
    } catch (const std::exception&) {
    }
    std::lock_guard lock(mu_);
    inbox_.push_back({{"t", "_closed"}});
}

void NetSession::send(const json& msg) {
    if (!connected) return;
    std::string data = encode(msg);
    std::error_code ec;
    asio::write(sock_, asio::buffer(data), ec);
    if (ec) connected = false;
}

void NetSession::poll() {
    while (true) {
        json m;
        {
            std::lock_guard lock(mu_);
            if (inbox_.empty()) return;
            m = std::move(inbox_.front());
            inbox_.pop_front();
        }
        try {
            handle(m);
        } catch (const std::exception&) {  // malformed message: ignore it
        }
    }
}

void NetSession::close() {
    connected = false;
    std::error_code ec;
    sock_.shutdown(asio::ip::tcp::socket::shutdown_both, ec);  // wakes the reader thread
}

void NetSession::handle(const json& m) {
    std::string t = m.value("t", "");
    if (t == "snap")
        on_snap(m);
    else if (t == "players")
        on_players(m);
    else if (t == "race")
        on_race(m);
    else if (t == "hit")
        player_->last_collision = collision_from_json(m);
    else if (t == "flash")
        for (auto& f : m.at("list")) flash_queue_.push_back({{f[0].get<double>(), 1.0, f[1].get<double>()}, f[2].get<double>()});
    else if (t == "lap")
        last_lap = LapTime{m.at("proper").get<double>(), m.at("world").get<double>()};
    else if (t == "error")
        error = m.value("msg", std::string("error"));
    else if (t == "_closed")
        connected = false;
}

// ---------------------------------------------------------------- simulation
bool NetSession::frozen() const {
    if (race.value("state", "") != "countdown") return false;
    auto& e = race.at("entrants");
    return std::find(e.begin(), e.end(), json(id)) != e.end();
}

void NetSession::predict(double thr, double st) {
    player_->throttle = thr;
    player_->steer = st;
    drive_alone(*player_, *world_->track, TICK);
}

// Shared world clock: one real second is one second of world time.
void NetSession::advance(double real_dt, double throttle, double steer) {
    poll();
    if (connected) {
        acc += std::min(real_dt, 0.1);  // after a long hitch, don't burst inputs
        while (acc >= TICK) {
            acc -= TICK;
            bool fz = frozen();
            double thr = fz ? 0.0 : throttle, st = fz ? 0.0 : steer;
            ++seq;
            pending.push_back({seq, thr, st});
            if (pending.size() > 600) pending.pop_front();  // server unresponsive for 10 s
            send({{"t", "input"}, {"seq", seq}, {"thr", thr}, {"steer", st}});
            predict(thr, st);
            t_local += TICK;
            player_->record(t_local);
        }
    }
    world_->t = t_local + acc;  // draw between ticks by extrapolation
}

void set_state(Car& body, const json& a, size_t k, double t) {
    // a[k..]: x, z, heading, speed, tau, gen, laps, then optional slip, item, rocket, armour, y, vy, air, shards
    auto num = [&](size_t i, double def) { return i < a.size() ? a[i].get<double>() : def; };
    double x = num(k, 0), z = num(k + 1, 0), heading = num(k + 2, 0), speed = num(k + 3, 0), tau = num(k + 4, 0);
    int gen = a.at(k + 5).get<int>();
    size_t e = k + 7;  // after gen comes laps
    if (gen != body.gen) {  // teleported: its world line restarts
        body.gen = gen;
        body.times.clear();
        body.states.clear();
    }
    body.pos = {x, num(e + 4, 0.0), z};
    body.heading = heading;
    body.speed = speed;
    body.tau = tau;
    body.slip = num(e, 0.0);
    body.vy = num(e + 5, 0.0);
    body.air = num(e + 6, 0.0) != 0.0;
    body.shards = int(num(e + 7, 0.0));
    int item = int(num(e + 1, 0.0));
    body.item = item >= 0 && item < 4 ? ITEM_NAMES[item] : "";
    body.rocket_until = tau + num(e + 2, 0.0) - 1e-9;
    body.armour_until = tau + num(e + 3, 0.0) - 1e-9;
    body.compose();
    body.record(t);
}

void NetSession::on_snap(const json& m) {
    double t = m.at("time").get<double>();
    const json* mine = nullptr;
    for (auto& a : m.at("cars")) {
        int cid = a.at(0).get<int>();
        if (cid == id) {
            mine = &a;
            my_laps = a.at(7).get<int>();
        } else if (auto it = remote.find(cid); it != remote.end()) {
            set_state(*it->second, a, 1, t);
        }
    }
    t_server = t;
    photon_list_.clear();
    for (auto& p : m.value("photons", json::array()))
        photon_list_.push_back({{p[0].get<double>(), 1.0, p[1].get<double>()}, {p[2].get<double>(), 0.0, p[3].get<double>()}});
    json pk = m.value("pickups", json::array()), sh = m.value("shards", json::array());
    for (size_t i = 0; i < world_->pickups.size() && i < pk.size(); ++i) world_->pickups[i].until = pk[i].get<int>() ? 0.0 : INF;
    for (size_t i = 0; i < world_->shards.size() && i < sh.size(); ++i) world_->shards[i].until = sh[i].get<int>() ? 0.0 : INF;
    const json& crates = m.at("crates");
    for (size_t i = 0; i < world_->crates.size() && i < crates.size(); ++i) {
        Crate& cr = *world_->crates[i];
        const json& c = crates[i];
        int gen = c.at(6).get<int>();
        if (gen != cr.gen) {
            cr.gen = gen;
            cr.times.clear();
            cr.states.clear();
        }
        double x = c[0].get<double>(), z = c[1].get<double>();
        cr.pos = {x, world_->track->height(x, z), z};
        cr.vel = {c[2].get<double>(), 0.0, c[3].get<double>()};
        cr.heading = c[4].get<double>();
        cr.tau = c[5].get<double>();
        cr.record(t);
    }
    order = m.value("order", std::vector<int>{});
    if (!mine) return;
    // Reconciliation: server state at its time t, then replay the unacknowledged inputs.
    int ack = m.value("ack", 0);
    while (!pending.empty() && std::get<0>(pending.front()) <= ack) pending.pop_front();
    Car& p = *player_;
    if ((*mine).at(6).get<int>() == p.gen) {  // keep the history up to t, redo the rest
        size_t k = std::upper_bound(p.times.begin(), p.times.end(), t) - p.times.begin();
        p.times.resize(k);
        p.states.resize(k);
    }
    set_state(p, *mine, 1, t);
    Projection pr = p.track->project_near(p.pos.x, p.pos.z, -1);
    p.seg = pr.seg;
    p.on_pad = p.track->pads.empty() ? -1 : p.track->pad_at(pr.s, pr.lateral);  // as on the server
    for (auto& [s, thr, st] : pending) {
        predict(thr, st);
        t += TICK;
        p.record(t);
    }
    t_local = t;
}

void NetSession::on_players(const json& m) {
    std::set<int> ids;
    for (auto& e : m.at("list")) {
        int cid = e[0].get<int>();
        std::string name = e[1].get<std::string>();
        Colour colour{e[2][0].get<double>(), e[2][1].get<double>(), e[2][2].get<double>()};
        ids.insert(cid);
        if (cid == id) {
            player_->kind = name;
            player_->colour = colour;
        } else if (!remote.count(cid)) {
            auto car = std::make_unique<Car>(world_->cfg, world_->track, 0.0, 0.0, -1.0, name, colour);
            car->gen = -1;  // drawn once a snapshot arrives
            car->times.clear();
            car->states.clear();
            remote[cid] = std::move(car);
        }
    }
    std::erase_if(remote, [&](auto& kv) { return !ids.count(kv.first); });
    got_players = true;
}

void NetSession::on_race(const json& m) {
    race = m;
    int level = m.value("level", world_->level->index);
    if (level != world_->level->index) {  // a new round on another level
        world_->load_level(circuits::levels().at(level));
        player_->track = world_->track;
        player_->seg = -1;
        for (auto& [cid, car] : remote) {
            car->track = world_->track;
            car->seg = -1;
        }
    }
}

}  // namespace ls::net
