// lightspeed_server [--bind 0.0.0.0] [--port 50505] [--laps 2] [--c 100] [--max-beta 0.99]
#include <cstdio>
#include <cstring>
#include <string>

#include "net/server.hpp"

int main(int argc, char** argv) {
    std::string bind = "0.0.0.0";
    int port = ls::net::DEFAULT_PORT, laps = 2;
    ls::Config cfg;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto value = [&]() -> std::string {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "missing value for %s\n", a.c_str());
                std::exit(2);
            }
            return argv[++i];
        };
        if (a == "--bind") bind = value();
        else if (a == "--port") port = std::stoi(value());
        else if (a == "--laps") laps = std::stoi(value());
        else if (a == "--c") cfg.c = std::stod(value());
        else if (a == "--max-beta") cfg.max_beta = std::stod(value());
        else if (a == "-h" || a == "--help") {
            std::puts("usage: lightspeed_server [--bind ADDR] [--port N] [--laps N] [--c C] [--max-beta B]");
            return 0;
        } else {
            std::fprintf(stderr, "unknown argument %s\n", a.c_str());
            return 2;
        }
    }
    if (!(cfg.max_beta > 0.0 && cfg.max_beta < 1.0) || !(cfg.c >= 30.0 && cfg.c <= 1000.0) || laps < 1) {
        std::fprintf(stderr, "need 30 <= c <= 1000, 0 < max-beta < 1 and laps >= 1\n");
        return 2;
    }
    ls::net::Server server(cfg, laps);
    server.serve(bind, port);
}
