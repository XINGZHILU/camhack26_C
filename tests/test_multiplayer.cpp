// Tests for the multiplayer server, protocol and client (ported from tests/test_multiplayer.py).
#include <cctype>
#include <chrono>
#include <thread>

#include "helpers.hpp"
#include "net/client.hpp"
#include "net/server.hpp"

using namespace ls;
using namespace ls::net;
using namespace ls::test;

struct FakeLink : Link {
    std::vector<json> lines;
    void write(const std::string& data) override {
        size_t a = 0, b;
        while ((b = data.find('\n', a)) != std::string::npos) {
            lines.push_back(json::parse(data.substr(a, b - a)));
            a = b + 1;
        }
    }
    void close() override {}
    json last(const std::string& kind) const {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
            if ((*it)["t"] == kind) return *it;
        return nullptr;
    }
};

static void run_world(Server& srv, double seconds) {
    for (int i = 0; i < int(std::lround(seconds / TICK)); ++i) srv.tick();
}

TEST_CASE("protocol roundtrip and addresses", "[net]") {
    json msg{{"t", "input"}, {"seq", 3}, {"thr", 1.0}, {"steer", -0.25}};
    CHECK(decode(encode(msg)) == msg);
    CHECK(encode(msg).back() == '\n');
    CHECK_THROWS(decode("[1, 2]"));
    CHECK(parse_address("example.org") == std::pair<std::string, int>{"example.org", DEFAULT_PORT});
    CHECK(parse_address("10.0.0.5:1234") == std::pair<std::string, int>{"10.0.0.5", 1234});
    CHECK(parse_address("[::1]:99") == std::pair<std::string, int>{"::1", 99});
}

TEST_CASE("lan addresses are IPv4 addresses other machines can reach") {
    for (auto& ip : lan_addresses()) {
        std::error_code ec;
        auto addr = asio::ip::make_address_v4(ip, ec);
        CHECK(!ec);
        CHECK(!addr.is_loopback());
        CHECK(ip.rfind("169.254.", 0) != 0);
    }
}

TEST_CASE("room codes round-trip the host's address on the same network") {
    std::string code = room_code("172.20.1.95");
    CHECK(code.size() == 4);
    CHECK(room_address(code, "172.20.3.4") == "172.20.1.95:50505");
    CHECK(room_address(code, "172.16.0.9") == "172.20.1.95:50505");  // same /12
    CHECK(room_code("192.168.1.42", 50611).ends_with(":50611"));
    CHECK(room_address(room_code("192.168.1.42", 50611), "192.168.1.7") == "192.168.1.42:50611");
    std::string lower = code;
    for (auto& ch : lower) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    CHECK(room_address(lower, "172.20.3.4") == "172.20.1.95:50505");
    CHECK(room_address("0O1I", "10.0.0.1") == room_address("0011", "10.0.0.1"));
    for (std::string text : {"172.20.1.95", "example.org", "abc", "K7Q!", "K7QD:", "K7QD:x1", "ABCDE"})
        CHECK(!room_address(text, "172.20.3.4"));
    CHECK(room_code("example.org").empty());
    CHECK(resolve_room("example.org:99") == "example.org:99");
}

struct ServerFixture {
    Server srv{Config{}, 2};
    std::shared_ptr<FakeLink> wa = std::make_shared<FakeLink>(), wb = std::make_shared<FakeLink>();
    Client* a = srv.join("Alice", wa);
    Client* b = srv.join("Bob", wb);
};

TEST_CASE_METHOD(ServerFixture, "join messages and unique names", "[net]") {
    json welcome = wa->lines[0];
    CHECK(welcome["t"] == "welcome");
    CHECK(welcome["cfg"]["c"] == 100.0);
    CHECK(config_to_json(config_from_json(welcome["cfg"])) == config_to_json(*srv.world->cfg));
    json players = wb->last("players")["list"];
    CHECK(players[0][1] == "Alice");
    CHECK(players[1][1] == "Bob");
    Client* c = srv.join("Alice", std::make_shared<FakeLink>());
    CHECK(c->name != "Alice");
    std::set<int> colours;
    for (auto& [id, cl] : srv.clients) colours.insert(cl->colour);
    CHECK(colours.size() == 3);
}

TEST_CASE_METHOD(ServerFixture, "input validation", "[net]") {
    srv.on_message(a, {{"t", "input"}, {"seq", 1}, {"thr", 5.0}, {"steer", -9}});
    srv.on_message(a, {{"t", "input"}, {"seq", 2}, {"thr", nullptr}, {"steer", 0}});
    srv.on_message(a, {{"t", "input"}, {"seq", "x"}, {"thr", 1}, {"steer", 0}});
    srv.on_message(a, {{"t", "input"}, {"seq", 3}, {"thr", "1"}, {"steer", 0}});
    REQUIRE(a->inputs.size() == 1);
    CHECK(a->inputs[0] == std::tuple<int, double, double>{1, 1.0, -1.0});
    for (int k = 0; k < 20; ++k) srv.on_message(a, {{"t", "input"}, {"seq", 10 + k}, {"thr", 1}, {"steer", 0}});
    CHECK(a->inputs.size() <= MAX_QUEUE);
}

TEST_CASE_METHOD(ServerFixture, "inputs are applied once and acknowledged", "[net]") {
    for (int k = 1; k < 4; ++k) srv.on_message(a, {{"t", "input"}, {"seq", k}, {"thr", 1.0}, {"steer", 0.0}});
    srv.tick();
    srv.tick();
    json snap = wa->last("snap");
    CHECK(snap["ack"] == 2);
    CHECK(wb->last("snap")["ack"] == 0);
    for (auto& car : snap["cars"])
        if (car[0] == a->id) CHECK(car[4].get<double>() > 0.0);
    CHECK(snap["crates"].size() == srv.world->crates.size());
}

TEST_CASE_METHOD(ServerFixture, "race lifecycle", "[net]") {
    Race& race = *srv.race;
    srv.on_message(a, {{"t", "ready"}});
    srv.tick();
    CHECK(race.state == LOBBY);
    srv.on_message(b, {{"t", "ready"}});
    srv.tick();
    CHECK(race.state == COUNTDOWN);
    CHECK(wa->last("race")["state"] == "countdown");
    Vec3 grid = a->car->pos;
    srv.on_message(a, {{"t", "input"}, {"seq", 1}, {"thr", 1.0}, {"steer", 0.0}});
    run_world(srv, 1.0);
    CHECK(a->car->pos == grid);
    run_world(srv, 2.1);
    CHECK(race.state == RACING);
    run_world(srv, 0.5);
    b->car->lap->laps = 2;
    srv.tick();
    CHECK(race.results.size() == 1);
    run_world(srv, 0.5);
    a->car->lap->laps = 2;
    srv.tick();
    REQUIRE(race.state == RESULTS);
    json res = wa->last("race")["results"];
    CHECK(res[0][1] == "Bob");
    CHECK(res[1][1] == "Alice");
    double d = res[1][2].get<double>() - res[0][2].get<double>();
    CHECK(within(d, 0.5, TICK * 1.5));
    CHECK(res[0][2].get<double>() > 0.4);
    run_world(srv, race.show + 0.1);
    CHECK(race.state == LOBBY);
    CHECK(race.ready.empty());
}

TEST_CASE_METHOD(ServerFixture, "each round on a new random level", "[net]") {
    int start = srv.world->level->index;
    CHECK(wa->lines[0]["level"] == start);
    std::vector<int> seen;
    for (int i = 0; i < 4; ++i) {
        for (Client* c : {a, b}) srv.on_message(c, {{"t", "ready"}});
        srv.tick();
        json msg = wb->last("race");
        CHECK(msg["state"] == "countdown");
        CHECK(msg["level"] == srv.world->level->index);
        CHECK(a->car->track == srv.world->track);
        seen.push_back(msg["level"].get<int>());
        srv.race->state = LOBBY;
        srv.race->ready.clear();
    }
    CHECK(seen[0] != start);
    for (size_t i = 1; i < seen.size(); ++i) CHECK(seen[i] != seen[i - 1]);
}

TEST_CASE_METHOD(ServerFixture, "DNF after the grace period, and leaving", "[net]") {
    Race& race = *srv.race;
    race.grace = 1.0;
    for (Client* c : {a, b}) srv.on_message(c, {{"t", "ready"}});
    run_world(srv, race.countdown + 0.1);
    a->car->lap->laps = 2;
    run_world(srv, 1.5);
    REQUIRE(race.state == RESULTS);
    CHECK_FALSE(race.results.back().wt);
    CHECK_FALSE(race.results.back().pt);
    Car* bcar = b->car;
    srv.leave(b);
    for (auto& p : srv.world->players) CHECK(p.get() != bcar);
    json list = wa->last("players")["list"];
    REQUIRE(list.size() == 1);
    CHECK(list[0][1] == "Alice");
}

TEST_CASE_METHOD(ServerFixture, "a finisher leaving keeps the round going", "[net]") {
    Race& race = *srv.race;
    for (Client* c : {a, b}) srv.on_message(c, {{"t", "ready"}});
    run_world(srv, race.countdown + 0.1);
    a->car->lap->laps = 2;
    run_world(srv, 0.5);
    REQUIRE(race.results.size() == 1);
    srv.leave(a);
    run_world(srv, 0.5);
    CHECK(race.state == RACING);
    CHECK(race.results.empty());
}

TEST_CASE_METHOD(ServerFixture, "long names are cut by character and photons outlive no shooter", "[net]") {
    std::string name;
    for (int i = 0; i < 20; ++i) name += "\xc3\xa9";  // e-acute, two bytes each
    auto link = std::make_shared<FakeLink>();
    Client* c = srv.join(name, link);
    CHECK(c->name.size() == 32);
    CHECK(link->last("players").is_object());
    a->car->item = "photon";
    srv.on_message(a, {{"t", "use"}});
    srv.tick();
    REQUIRE_FALSE(srv.world->photons.empty());
    srv.leave(a);
    CHECK(srv.world->photons.empty());
    run_world(srv, 1.0);
}

TEST_CASE_METHOD(ServerFixture, "player collision reported to both", "[net]") {
    World& w = *srv.world;
    const Track& tr = *w.track;
    a->car->teleport(tr.point(100.0, 0.0), tr.heading(100.0), w.t);
    b->car->teleport(tr.point(103.0, 0.0), tr.heading(100.0, -1), w.t);
    a->car->set_velocity(vscale(a->car->forward(), 80.0));
    b->car->set_velocity(vscale(b->car->forward(), 80.0));
    srv.tick();
    json ha = wa->last("hit"), hb = wb->last("hit");
    REQUIRE(ha.is_object());
    REQUIRE(hb.is_object());
    CHECK(ha["other"] == "Bob");
    CHECK(hb["other"] == "Alice");
    double E0 = ha["E0"], E1 = ha["E1"], flash = ha["flash"];
    CHECK(within(E0, E1 + flash, 1e-9 * E0));
    Vec3 p0 = vec_from_json(ha["p0"]), p1 = vec_from_json(ha["p1"]), pf = vec_from_json(ha["pflash"]);
    CHECK(vlen(vsub(p0, vadd(p1, pf))) < 1e-9 * E0);
    CHECK(flash > 0.0);
}

static void play(const std::vector<NetSession*>& sessions, double seconds, const std::vector<std::pair<double, double>>& controls) {
    using clock = std::chrono::steady_clock;
    auto end = clock::now() + std::chrono::duration<double>(seconds);
    auto last = clock::now();
    while (clock::now() < end) {
        auto now = clock::now();
        double dt = std::chrono::duration<double>(now - last).count();
        for (size_t i = 0; i < sessions.size(); ++i) sessions[i]->advance(dt, controls[i].first, controls[i].second);
        last = now;
        std::this_thread::sleep_for(std::chrono::milliseconds(3));
    }
}

TEST_CASE("networked sessions: prediction, remote world lines and race", "[net][socket]") {
    Server srv(Config{}, 1);
    std::thread th([&] { srv.serve("127.0.0.1", 0); });
    for (int i = 0; i < 250 && srv.port == 0; ++i) std::this_thread::sleep_for(std::chrono::milliseconds(20));
    REQUIRE(srv.port != 0);
    {
        NetSession a("127.0.0.1", srv.port, "Alice");
        NetSession b("127.0.0.1", srv.port, "Bob");
        REQUIRE(b.remote.count(a.id));
        CHECK(b.remote[a.id]->kind == "Alice");
        play({&a, &b}, 1.5, {{1.0, 0.0}, {0.0, 0.0}});
        CHECK(a.player()->speed > 20.0);
        CHECK(a.player()->tau < a.world().t);  // Alice's clock runs slow
        Car& alice = *b.remote[a.id];
        CHECK(alice.times.size() > 20);
        Vec3 obs = b.player()->pos;
        double c = b.world().cfg->c;
        double t_seen = retarded_time(alice, obs, b.world().t, c);
        Vec3 x = alice.state_at(t_seen).pos;
        CHECK(within(b.world().t - t_seen, vlen(vsub(x, obs)) / c, 1e-4));
        a.handle_key("enter");
        b.handle_key("enter");
        play({&a, &b}, 0.5, {{1.0, 0.0}, {1.0, 0.0}});
        CHECK(a.race["state"] == "countdown");
        CHECK(a.frozen());
        std::string big = a.banner().first;
        CHECK((big == "1" || big == "2" || big == "3"));
        CHECK(a.player()->speed < 1e-6);
        play({&a, &b}, 3.0, {{1.0, 0.0}, {1.0, 0.0}});
        CHECK(b.race["state"] == "racing");
        CHECK(b.player()->speed > 1.0);
        RaceView v = b.race_view();
        CHECK(v.lap == 1);
        CHECK(v.laps == 1);
        int aid = a.id;
        a.close();
        play({&b}, 0.5, {{0.0, 0.0}});
        CHECK_FALSE(b.remote.count(aid));
    }
    {  // version mismatch is rejected
        asio::io_context io;
        asio::ip::tcp::socket sock(io);
        sock.connect({asio::ip::make_address("127.0.0.1"), asio::ip::port_type(srv.port.load())});
        asio::write(sock, asio::buffer(encode({{"t", "hello"}, {"v", -1}, {"name", "old"}})));
        asio::streambuf buf;
        asio::read_until(sock, buf, '\n');
        std::string line{std::istreambuf_iterator<char>(&buf), {}};
        CHECK(decode(line.substr(0, line.find('\n')))["t"] == "error");
    }
    srv.stop();
    th.join();
}
