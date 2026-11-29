// Headless multiplayer server: one authoritative world clock for everybody.
//
// In multiplayer, real time is world time: one second on every screen is one second of
// track time, so each driver's own clock visibly runs slow at speed.  The server steps the
// same relativistic simulation as single player at 60 Hz, resolves every collision with
// exact four-momentum conservation, runs the race and streams snapshots at 30 Hz.
#pragma once

#include <asio.hpp>
#include <atomic>
#include <deque>
#include <map>
#include <memory>
#include <random>
#include <tuple>

#include "net/protocol.hpp"

namespace ls::net {

inline const Colour COLOURS[] = {{0.9, 0.2, 0.1},   {0.2, 0.45, 0.95}, {0.95, 0.85, 0.15}, {0.2, 0.8, 0.35},
                                 {0.6, 0.25, 0.85}, {0.95, 0.5, 0.1},  {0.1, 0.8, 0.85},   {0.95, 0.4, 0.7}};
inline constexpr int MAX_PLAYERS = 8;
inline constexpr size_t MAX_QUEUE = 8;      // inputs accepted ahead of the simulation
inline constexpr size_t JITTER_BUFFER = 3;  // inputs kept for the next ticks (50 ms)
int item_code(const std::string& item);

// Where a client's messages go: a TCP connection, or a recorder in the tests.
class Link {
public:
    virtual ~Link() = default;
    virtual void write(const std::string& data) = 0;
    virtual void close() = 0;
    virtual size_t buffered() const { return 0; }
};

struct Client {
    int id;
    std::string name;
    int colour;
    Car* car;
    std::shared_ptr<Link> link;
    std::deque<std::tuple<int, double, double>> inputs;
    std::pair<double, double> last_input{0.0, 0.0};
    int ack = 0;
    void send(const json& msg) { send_raw(encode(msg)); }
    void send_raw(const std::string& data);
};

class Server {
public:
    explicit Server(const Config& cfg = {}, int laps = 2, const Level* level = nullptr,
                    std::optional<unsigned> seed = {});
    ~Server();

    std::mt19937_64 rng;
    std::unique_ptr<World> world;
    std::unique_ptr<Race> race;
    std::map<int, std::unique_ptr<Client>> clients;
    std::map<Car*, int> net_id;
    int next_id = 1;
    long ticks = 0;
    std::atomic<int> port{0};  // set once listening (resolved if 0 was requested)
    std::map<std::string, int> points;
    std::optional<std::string> youngest;

    Client* join(const std::string& name, std::shared_ptr<Link> link);  // throws std::invalid_argument when full
    void leave(Client* client);
    json race_message() const;
    void on_message(Client* client, const json& msg);
    void tick();
    void send_snapshots();
    void broadcast(const json& msg);
    void broadcast_players();
    // Listen and run the 60 Hz loop on this thread until stop().
    void serve(const std::string& host, int port);
    void stop();

private:
    asio::io_context io_;
    friend class Connection;
};

}  // namespace ls::net
