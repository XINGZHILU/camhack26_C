// Multiplayer client: connection, client-side prediction and remote world lines.
//
// Every TICK of play the client samples the controls, sends them with a sequence number and
// immediately applies them to its own car with the code the server runs (drive_alone).  Each
// snapshot says which input the server applied last; the client resets its car to the
// server's state and replays the inputs still in flight.
//
// Other cars and crates are known only at snapshot times.  Their states go into the same
// world-line histories used in single player, and the renderer shows them at the events on
// the player's past light cone, so the finite speed of light hides the network lag.
#pragma once

#include <asio.hpp>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <tuple>

#include "net/protocol.hpp"

namespace ls::net {

class NetSession : public Session {
public:
    NetSession(const std::string& host, int port, const std::string& name, double timeout = 5.0);
    ~NetSession() override;

    bool connected = true;
    std::optional<std::string> error;
    int id = 0, laps = 2;
    std::unique_ptr<World> world_;
    std::unique_ptr<Car> player_;
    std::map<int, std::unique_ptr<Car>> remote;  // id -> car of another player
    json race;
    std::vector<int> order;
    int my_laps = 0;
    std::optional<LapTime> last_lap;
    std::deque<std::tuple<int, double, double>> pending;  // (seq, throttle, steer) not yet acknowledged
    int seq = 0;
    double acc = 0.0, t_local = 0.0, t_server = 0.0;
    bool got_players = false;
    std::string invite;  // host only: where other players can join, shown in the lobby

    World& world() override { return *world_; }
    Car* player() override { return player_.get(); }
    void send(const json& msg);
    void poll();
    void close() override;
    bool frozen() const;
    void advance(double real_dt, double throttle, double steer) override;
    RaceView race_view() override;
    std::pair<std::string, std::string> banner() override;
    bool handle_key(const std::string& key) override;
    std::vector<Flash> flash_events() override;
    std::vector<std::pair<Vec3, Vec3>> photons() override;
    std::vector<Car*> other_cars() override;
    std::vector<Body*> bodies() override;
    std::optional<std::string> label(const Body& body, double tau) override;

private:
    asio::io_context io_;
    asio::ip::tcp::socket sock_{io_};
    std::thread reader_;
    std::mutex mu_;
    std::deque<json> inbox_;
    std::vector<Flash> flash_queue_;
    std::vector<std::pair<Vec3, Vec3>> photon_list_;
    std::pair<std::optional<double>, double> tau_go_{std::nullopt, 0.0};

    void read_loop_with(std::string text);
    void predict(double thr, double st);
    void handle(const json& m);
    void on_snap(const json& m);
    void on_players(const json& m);
    void on_race(const json& m);
    double tau_at_go();
};

}  // namespace ls::net
