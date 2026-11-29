// Lightspeed Racing - special relativity at 100 u/s.  The game client.
#include <SDL.h>

#include <asio.hpp>
#include <cctype>
#include <chrono>
#include <cstring>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <thread>

#ifdef _WIN32
#include <process.h>
#else
#include <signal.h>
#include <spawn.h>
extern char** environ;
#endif

#include "circuits/circuits.hpp"
#include "game.hpp"
#include "net/client.hpp"

using namespace ls;

namespace {

struct Args {
    double c = 100.0, max_beta = 0.99;
    bool host = false, testing = false, demo = false, mute = false;
    std::string join, name, race;
    int port = net::DEFAULT_PORT, laps = 2, cup = 1;
};

const char* USAGE =
    "usage: lightspeed [--c C] [--max-beta B] [--host] [--join CODE|HOST[:PORT]] [--name NAME]\n"
    "                  [--race {quick,gp}] [--cup N] [--demo] [--port PORT] [--laps N] [--testing] [--mute]\n\n"
    "Lightspeed Racing - special relativity at 100 u/s\n\n"
    "  --c C              speed of light in units/s (default 100)\n"
    "  --max-beta B       engine top speed as a fraction of c, must be < 1 (default 0.99)\n"
    "  --race {quick,gp}  skip the home screen: quick race or Grand Prix\n"
    "  --demo             watch a third-person autoplay race (combine with --race to choose its mode)\n"
    "  --cup N            Grand Prix cup 1-4: Photon, Lorentz, Doppler, Event Horizon (default 1; implies --race gp)\n"
    "  --laps N           laps per round (default 2; multiplayer: set by the host)\n"
    "  --testing          testing mode: the original HUD with the full physics panel instead of the speedometer dials\n"
    "  --mute             start with music and sound effects off (M / N toggle them in game)\n\n"
    "multiplayer:\n"
    "  --host             start a race server here and join it\n"
    "  --join CODE|HOST[:PORT]\n"
    "                     join a race server by room code (same network) or address\n"
    "  --name NAME        your driver name\n"
    "  --port PORT        server port (default 50505)\n";

[[noreturn]] void fail(const std::string& msg) {
    std::cerr << USAGE << "\nlightspeed: error: " << msg << "\n";
    std::exit(2);
}

Args parse(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        std::string k = argv[i];
        auto val = [&]() -> std::string {
            if (i + 1 >= argc) fail("argument " + k + ": expected one argument");
            return argv[++i];
        };
        try {
            if (k == "-h" || k == "--help") {
                std::cout << USAGE;
                std::exit(0);
            } else if (k == "--c") a.c = std::stod(val());
            else if (k == "--max-beta") a.max_beta = std::stod(val());
            else if (k == "--host") a.host = true;
            else if (k == "--join") a.join = val();
            else if (k == "--name") a.name = val();
            else if (k == "--race") {
                a.race = val();
                if (a.race != "quick" && a.race != "gp") fail("argument --race: invalid choice: '" + a.race + "'");
            } else if (k == "--demo") {
                a.demo = true;
            } else if (k == "--cup") {
                a.cup = std::stoi(val());
                if (a.cup < 1 || a.cup > int(circuits::cups().size())) fail("argument --cup: must be between 1 and 4");
                if (a.race.empty()) a.race = "gp";
            } else if (k == "--port") a.port = std::stoi(val());
            else if (k == "--laps") a.laps = std::stoi(val());
            else if (k == "--testing") a.testing = true;
            else if (k == "--mute") a.mute = true;
            else fail("unrecognized arguments: " + k);
        } catch (const std::logic_error&) {
            fail("argument " + k + ": invalid value");
        }
    }
    if (!(a.max_beta > 0.0 && a.max_beta < 1.0)) fail("--max-beta must be between 0 and 1");
    if (a.c < C_MIN || a.c > C_MAX) fail("--c must be between 30 and 1000");
    if (a.host && !a.join.empty()) fail("use either --host or --join");
    if (a.demo && (a.host || !a.join.empty())) fail("--demo cannot be combined with --host or --join");
    if (a.name.empty()) {
        const char* u = std::getenv("USER");
        if (!u) u = std::getenv("USERNAME");
        a.name = u ? u : "Driver";
    }
    return a;
}

#ifndef _WIN32
pid_t server_pid = 0;
void stop_server() {
    if (server_pid > 0) kill(server_pid, SIGTERM);
}
#endif

// --host: run lightspeed_server in a child process next to this executable.
void start_server(const Args& a) {
    {
        asio::io_context io;
        asio::ip::tcp::acceptor probe(io);
        asio::error_code ec;
        probe.open(asio::ip::tcp::v4(), ec);
        probe.bind({asio::ip::address_v4::any(), asio::ip::port_type(a.port)}, ec);
        if (ec) throw std::runtime_error("Port " + std::to_string(a.port) + " is already in use (another server running?). Try --port.");
    }
    std::string dir;
    if (char* base = SDL_GetBasePath()) {
        dir = base;
        SDL_free(base);
    }
#ifdef _WIN32
    std::string exe = dir + "lightspeed_server.exe";
#else
    std::string exe = dir + "lightspeed_server";
#endif
    std::vector<std::string> args = {exe, "--port", std::to_string(a.port), "--laps", std::to_string(a.laps),
                                     "--c", ui::strf("%g", a.c), "--max-beta", ui::strf("%g", a.max_beta)};
    std::vector<char*> argv;
    for (auto& s : args) argv.push_back(s.data());
    argv.push_back(nullptr);
#ifdef _WIN32
    if (_spawnv(_P_NOWAIT, exe.c_str(), argv.data()) == -1) throw std::runtime_error("could not start " + exe);
#else
    if (posix_spawn(&server_pid, exe.c_str(), nullptr, nullptr, argv.data(), environ) != 0)
        throw std::runtime_error("could not start " + exe);
    std::atexit(stop_server);
#endif
}

std::unique_ptr<Session> connect(const std::string& host, int port, const std::string& name, double wait = 0.0) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(wait);
    while (true) {
        try {
            return std::make_unique<net::NetSession>(host, port, name);
        } catch (const std::exception&) {
            if (std::chrono::steady_clock::now() > deadline) throw;
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }
}

// This machine's room code (from its Wi-Fi/LAN IPv4 address); "" without a network.
std::string local_room(int port) {
    auto ips = net::lan_addresses();
    return ips.empty() ? "" : net::room_code(ips[0], port);
}

std::unique_ptr<Session> host_session(const Args& a, const std::string& name) {
    auto s = connect("127.0.0.1", a.port, name, 10.0);
    std::string room = local_room(a.port);
    static_cast<net::NetSession&>(*s).invite = room.empty() ? "" : "room code " + room;
    return s;
}

std::unique_ptr<Session> local(double c, double max_beta, int laps, const std::string& mode, int cup = 0) {
    Config cfg;
    cfg.c = c;
    cfg.max_beta = max_beta;
    return std::make_unique<LocalSession>(cfg, laps, std::nullopt, mode, cup);
}

std::unique_ptr<Session> demo_session(int cup) { return local(100.0, 0.99, 3, "gp", cup); }

}  // namespace

int main(int argc, char** argv) {
    Args args = parse(argc, argv);
    std::unique_ptr<Session> session;
    if (args.demo || args.host || !args.join.empty() || !args.race.empty()) {
        try {
            if (args.demo) {
                session = local(args.c, args.max_beta, args.laps, args.race.empty() ? "quick" : args.race, args.cup - 1);
            } else if (args.host) {
                start_server(args);
                session = host_session(args, args.name);
            } else if (!args.join.empty()) {
                auto [h, p] = net::parse_address(net::resolve_room(args.join), args.port);
                session = connect(h, p, args.name);
            } else {
                session = local(args.c, args.max_beta, args.laps, args.race, args.cup - 1);
            }
        } catch (const std::exception& e) {
            std::cerr << "Could not connect: " << e.what() << "\n";
            return 1;
        }
    }

    // Render at the real pixel resolution on Windows instead of being bitmap-stretched by display scaling.
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }
    // Core profile everywhere (macOS only offers GL 2.1 otherwise, which rejects our shaders).
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    // Fixed-size 16:9 window: the largest that fits in ~85% of the screen, at most 1600 x 900.
    int win_w = 1600, win_h = 900;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(0, &usable) == 0) {
        Viewport fit = letterbox(int(usable.w * 0.85), int(usable.h * 0.85));
        if (fit.w < win_w) {
            win_w = fit.w;
            win_h = fit.h;
        }
    }
    SDL_Window* window = SDL_CreateWindow("Lightspeed Racing", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, win_w, win_h,
                                          SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    if (!window) {
        std::cerr << "Could not open window: " << SDL_GetError() << "\n";
        return 1;
    }
    SDL_SetWindowMinimumSize(window, 640, 360);
    int snap_w = win_w, snap_h = win_h;  // last 16:9 size, to tell which edge the user dragged
    SDL_GLContext gl = SDL_GL_CreateContext(window);
    if (!gl) {
        std::cerr << "Could not create an OpenGL 3.3 core context: " << SDL_GetError() << "\n";
        return 1;
    }
    if (!ls::render::load_gl()) {
        std::cerr << "Could not load the OpenGL 3.3 functions: " << SDL_GetError() << "\n";
        return 1;
    }
    SDL_GL_SetSwapInterval(1);
    std::cout << "OpenGL " << glGetString(GL_VERSION) << " (" << glGetString(GL_RENDERER) << ")\n";
    SDL_StartTextInput();

    int code = 0;
    try {
        std::unique_ptr<Game> game;
        Game* g = nullptr;  // the menu callbacks below outlive the branch that creates them
        bool server_started = false;
        if (session) {
            game = std::make_unique<Game>(std::move(session), args.demo, nullptr, args.testing);
            if (args.demo) game->hud.visible = true;
        } else {  // home screen over an AI race
            auto back_home = [&] {
                g->set_session(demo_session(g->home->cup()), true);
                g->home->enabled = true;
            };
            game = std::make_unique<Game>(demo_session(args.cup - 1), true, back_home, args.testing);
            g = game.get();
            auto start = [&](const std::string& mode, const std::string& driver, const std::string& address, double c,
                             int laps, int cup) -> std::optional<std::string> {
                std::unique_ptr<Session> s;
                try {
                    if (mode == "gp" || mode == "quick") {
                        s = local(c, args.max_beta, laps, mode, cup);
                        s->player()->kind = driver;
                    } else if (mode == "host") {
                        if (!server_started) {
                            args.c = c;
                            args.laps = laps;
                            start_server(args);
                            server_started = true;
                        }
                        s = host_session(args, driver);
                    } else {
                        auto [h, p] = net::parse_address(address.empty() ? "127.0.0.1" : net::resolve_room(address), args.port);
                        s = connect(h, p, driver);
                    }
                } catch (const std::exception& e) {
                    return std::string("could not start: ") + e.what();
                }
                g->home->enabled = false;
                g->set_session(std::move(s));
                return std::nullopt;
            };
            game->home = std::make_unique<ui::HomeScreen>(start, args.name, !args.join.empty() ? args.join : !local_room(args.port).empty() ? local_room(args.port) : "127.0.0.1",
                                                          args.c, args.laps, args.cup - 1);
            game->home->cup_changed = [&](int cup) {  // the demo race behind the menu follows the cup
                if (g->demo) g->set_session(demo_session(cup), true);
            };
        }
        game->music_on = game->sound_on = !args.mute;
        // Automated visual checks: LIGHTSPEED_KEYS="frame:key,..." presses keys at given frames,
        // LIGHTSPEED_SCREENSHOT="file.bmp[:frame]" saves that frame (default 180) and quits.
        std::vector<std::pair<long, std::string>> script;
        if (const char* keys = std::getenv("LIGHTSPEED_KEYS")) {
            std::stringstream ss(keys);
            std::string item;
            while (std::getline(ss, item, ','))
                if (auto colon = item.find(':'); colon != std::string::npos)
                    script.push_back({std::stol(item.substr(0, colon)), item.substr(colon + 1)});
        }
        std::string shot;
        long shot_frame = 180, frame = 0;
        if (const char* env = std::getenv("LIGHTSPEED_SCREENSHOT")) {
            shot = env;
            if (auto colon = shot.rfind(':'); colon != std::string::npos && colon + 1 < shot.size() &&
                                               std::isdigit(static_cast<unsigned char>(shot[colon + 1]))) {
                shot_frame = std::stol(shot.substr(colon + 1));
                shot.resize(colon);
            }
        }
        auto last = std::chrono::steady_clock::now();
        while (!game->quit) {
            for (auto& [f, key] : script)
                if (f == frame) game->input(key);
            SDL_Event ev;
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) game->quit = true;
                // Resizable, but snapped back to 16:9. Maximised / fullscreen windows keep their size and
                // the picture is letterboxed instead.
                if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED &&
                    !(SDL_GetWindowFlags(window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN))) {
                    int w = ev.window.data1, h = ev.window.data2;
                    bool by_width = std::abs(w - snap_w) >= std::abs(h - snap_h) * ASPECT;
                    int tw = by_width ? w : int(h * ASPECT + 0.5), th = by_width ? int(w / ASPECT + 0.5) : h;
                    if (std::abs(tw - w) > 1 || std::abs(th - h) > 1) SDL_SetWindowSize(window, tw, th);
                    snap_w = tw;
                    snap_h = th;
                }
                game->handle_event(ev);
            }
            auto now = std::chrono::steady_clock::now();
            double dt = std::chrono::duration<double>(now - last).count();
            last = now;
            int w, h;
            SDL_GL_GetDrawableSize(window, &w, &h);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);  // black bars around the 16:9 picture, if any
            glViewport(0, 0, w, h);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            game->frame(std::min(dt, 0.25), letterbox(std::max(w, 1), std::max(h, 1)));
            if (g && g->demo && g->home) {  // keep the demo inside the selected cup
                const std::array<int, 4>& in = circuits::cups()[size_t(g->home->cup())].levels;
                int idx = game->world->level ? game->world->level->index : -1;
                if (std::find(in.begin(), in.end(), idx) == in.end())
                    g->set_session(demo_session(g->home->cup()), true);
            }
            if (!shot.empty() && frame == shot_frame) {
                std::vector<unsigned char> px(size_t(w) * h * 4);
                glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
                SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
                for (int y = 0; y < h; ++y)  // GL rows start at the bottom
                    std::memcpy(static_cast<unsigned char*>(surf->pixels) + size_t(y) * surf->pitch,
                                px.data() + size_t(h - 1 - y) * w * 4, size_t(w) * 4);
                SDL_SaveBMP(surf, shot.c_str());
                SDL_FreeSurface(surf);
                game->quit = true;
            }
            SDL_GL_SwapWindow(window);
            ++frame;
        }
    } catch (const std::exception& e) {
        std::cerr << "lightspeed: " << e.what() << "\n";
        code = 1;
    }
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return code;
}
