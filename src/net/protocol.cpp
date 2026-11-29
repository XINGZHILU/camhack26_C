#include "net/protocol.hpp"

#include <algorithm>
#include <stdexcept>

#ifdef _WIN32
#include <asio.hpp>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#endif

namespace ls::net {

std::string encode(const json& msg) { return msg.dump() + "\n"; }

json decode(const std::string& line) {
    json msg = json::parse(line, nullptr, false);
    if (msg.is_discarded()) throw std::invalid_argument("invalid JSON");
    if (!msg.is_object()) throw std::invalid_argument("message is not a JSON object");
    return msg;
}

std::pair<std::string, int> parse_address(const std::string& text, int default_port) {
    if (!text.empty() && text[0] == '[') {
        size_t close = text.find(']');
        std::string host = text.substr(1, close - 1);
        std::string rest = close == std::string::npos ? "" : text.substr(close + 1);
        return {host, !rest.empty() && rest[0] == ':' ? std::stoi(rest.substr(1)) : default_port};
    }
    if (std::count(text.begin(), text.end(), ':') == 1) {
        size_t colon = text.find(':');
        return {text.substr(0, colon), std::stoi(text.substr(colon + 1))};
    }
    return {text, default_port};
}

static bool reachable(const std::string& ip) { return ip.rfind("127.", 0) != 0 && ip.rfind("169.254.", 0) != 0; }

std::vector<std::string> lan_addresses() {
    std::vector<std::pair<int, std::string>> found;  // (rank, address); rank 0 = Wi-Fi/Ethernet
#ifdef _WIN32
    asio::io_context io;
    asio::ip::tcp::resolver resolver(io);
    std::error_code ec;
    for (auto& e : resolver.resolve(asio::ip::tcp::v4(), asio::ip::host_name(), "", ec))
        found.push_back({0, e.endpoint().address().to_string()});
#else
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (ifaddrs* a = list; a; a = a->ifa_next) {
            if (!a->ifa_addr || a->ifa_addr->sa_family != AF_INET) continue;
            if (!(a->ifa_flags & IFF_UP) || (a->ifa_flags & IFF_LOOPBACK)) continue;
            char buf[INET_ADDRSTRLEN];
            if (!inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(a->ifa_addr)->sin_addr, buf, sizeof buf)) continue;
            std::string name = a->ifa_name ? a->ifa_name : "";
            bool physical = name.rfind("en", 0) == 0 || name.rfind("eth", 0) == 0 || name.rfind("wl", 0) == 0;
            found.push_back({physical ? 0 : 1, buf});
        }
        freeifaddrs(list);
    }
#endif
    std::stable_sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
    std::vector<std::string> out;
    for (auto& [rank, ip] : found)
        if (reachable(ip) && std::find(out.begin(), out.end(), ip) == out.end()) out.push_back(ip);
    return out;
}

std::string join_hint(int port) {
    auto ips = lan_addresses();
    if (ips.empty()) return "";
    std::string hint = "join at " + ips[0] + ":" + std::to_string(port);
    for (size_t i = 1; i < ips.size() && i < 3; ++i) hint += " or " + ips[i] + ":" + std::to_string(port);
    return hint;
}

#define LS_CONFIG_FIELDS(X)                                                                                      \
    X(c) X(max_beta) X(engine_accel) X(brake_accel) X(reverse_speed) X(rolling_decel) X(grass_drag)              \
    X(min_turn_radius) X(max_yaw_rate) X(crate_friction) X(car_mass) X(wall_restitution) X(car_restitution)     \
    X(crate_restitution) X(tyre_grip) X(boost_rapidity) X(rocket_accel) X(rocket_time) X(armour_time)           \
    X(armour_factor) X(photon_energy) X(gravity) X(shard_rapidity) X(max_shards) X(history_span)

json config_to_json(const Config& cfg) {
    json j;
#define X(f) j[#f] = cfg.f;
    LS_CONFIG_FIELDS(X)
#undef X
    return j;
}

Config config_from_json(const json& j) {
    Config cfg;
#define X(f) \
    if (j.contains(#f) && j[#f].is_number()) cfg.f = j[#f].get<decltype(cfg.f)>();
    LS_CONFIG_FIELDS(X)
#undef X
    return cfg;
}

json vec_to_json(Vec3 v) { return json::array({v.x, v.y, v.z}); }
Vec3 vec_from_json(const json& j) { return {j.at(0).get<double>(), j.at(1).get<double>(), j.at(2).get<double>()}; }

json collision_to_json(const CollisionInfo& i) {
    json j{{"other", i.other}, {"kinematic", i.kinematic}};
    if (i.energy) {
        j.update({{"E0", i.E0}, {"E1", i.E1}, {"flash", i.flash}, {"other_speed", i.other_speed},
                  {"newton_speed", i.newton_speed}, {"p0", vec_to_json(i.p0)}, {"p1", vec_to_json(i.p1)},
                  {"pflash", vec_to_json(i.pflash)}});
    }
    if (i.photon) j.update({{"photon", true}, {"E_target", i.E_target}, {"doppler", i.doppler}, {"target", i.target}});
    return j;
}

CollisionInfo collision_from_json(const json& j) {
    CollisionInfo i;
    i.other = j.value("other", std::string());
    i.kinematic = j.value("kinematic", false);
    if (j.contains("E0")) {
        i.energy = true;
        i.E0 = j.value("E0", 0.0);
        i.E1 = j.value("E1", 0.0);
        i.flash = j.value("flash", 0.0);
        i.other_speed = j.value("other_speed", 0.0);
        i.newton_speed = j.value("newton_speed", 0.0);
        i.p0 = vec_from_json(j.at("p0"));
        i.p1 = vec_from_json(j.at("p1"));
        i.pflash = vec_from_json(j.at("pflash"));
    }
    i.photon = j.value("photon", false);
    i.E_target = j.value("E_target", 0.0);
    i.doppler = j.value("doppler", 0.0);
    i.target = j.value("target", false);
    return i;
}

}  // namespace ls::net
