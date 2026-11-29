// Multiplayer wire protocol: newline-delimited JSON over TCP, compatible with the Python
// version of the game (protocol VERSION 2), so C++ and Python clients and servers mix.
//
// Client -> server
//   {"t": "hello", "v": VERSION, "name": str}
//   {"t": "input", "seq": int, "thr": -1..1, "steer": -1..1}    one per TICK of play
//   {"t": "ready"}  {"t": "respawn"}  {"t": "use"}
// Server -> client
//   {"t": "welcome", "v", "id", "cfg": {Config}, "level": index, "laps", "time"}
//   {"t": "error", "msg": str}
//   {"t": "players", "list": [[id, name, [r, g, b]], ...]}
//   {"t": "race", "state", "until", "go", "laps", "level", "ready": [ids], "entrants": [ids],
//                 "results": [[id, name, world_time | null, proper_time | null], ...], "youngest", "points"}
//   {"t": "snap", "ack", "time", "cars": [...], "crates": [...], "order": [ids], "photons", "pickups", "shards"}
//   {"t": "hit", ...collision report}   {"t": "lap", "laps", "proper", "world"}   {"t": "flash", "list"}
#pragma once

#include <nlohmann/json.hpp>
#include <string>
#include <utility>
#include <vector>

#include "world/sim.hpp"

namespace ls::net {

using json = nlohmann::json;

inline constexpr int VERSION = 2;
inline constexpr int DEFAULT_PORT = 50505;
inline constexpr double TICK = 1.0 / 60.0;  // world-time step of the authoritative simulation
inline constexpr int SNAP_EVERY = 2;        // one snapshot every 2 ticks (30 Hz)
inline constexpr size_t MAX_LINE = 1 << 16;

std::string encode(const json& msg);
json decode(const std::string& line);  // throws std::invalid_argument if not a JSON object
// "host", "host:port" or "[ipv6]:port" -> (host, port).
std::pair<std::string, int> parse_address(const std::string& text, int default_port = DEFAULT_PORT);
// This machine's IPv4 addresses that other computers on the local network can reach (no loopback or
// link-local), Wi-Fi/Ethernet interfaces first.
std::vector<std::string> lan_addresses();
// "join at 192.168.1.20:50505" for the host's lobby, or "" when the machine has no network address.
std::string join_hint(int port);

json config_to_json(const Config& cfg);
Config config_from_json(const json& j);
json collision_to_json(const CollisionInfo& info);
CollisionInfo collision_from_json(const json& j);
json vec_to_json(Vec3 v);
Vec3 vec_from_json(const json& j);

}  // namespace ls::net
