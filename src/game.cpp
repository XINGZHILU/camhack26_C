#include "game.hpp"

#include <algorithm>
#include <cmath>

#include "audio/device.hpp"

namespace ls {

static const std::map<std::string, std::string> PAD_KEYS = {
    {"pad a", "space"}, {"pad x", "backspace"}, {"pad y", "c"},      {"pad lb", "["},  {"pad rb", "]"},
    {"pad up", "r"},    {"pad down", "v"},      {"pad back", "h"},   {"pad r3", "g"},  {"pad start", "escape"}};

static render::GpuMesh quad_mesh() {  // full-screen quad: NDC positions, uv in the normals
    render::MeshBuilder mb;
    Vec3 P[4] = {{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}}, U[4] = {{0, 0, 0}, {1, 0, 0}, {1, 1, 0}, {0, 1, 0}};
    for (int i = 0; i < 4; ++i) mb.vert(P[i], U[i], render::RGBA{1, 1, 1, 1});
    mb.t = {0, 1, 2, 0, 2, 3};
    return render::GpuMesh(mb);
}

Game::Game(std::unique_ptr<Session> s, bool demo_, std::function<void()> esc, bool testing_)
    : session(std::move(s)), world(&session->world()), demo(demo_), testing(testing_), on_escape(std::move(esc)),
      hud(testing_),
      pause_menu([this] { toggle_pause(); }, [this] { go_home(); }, [this] { quit = true; }) {
    world_prog_ = render::Program(render::read_asset("shaders/world.vert"), render::read_asset("shaders/world.frag"));
    post_prog_ = render::Program(render::read_asset("shaders/post.vert"), render::read_asset("shaders/post.frag"));
    draw_.init();
    post_quad_ = quad_mesh();
    shadow_mesh_ = render::GpuMesh(render::shadow_mesh());
    flash_mesh_ = render::GpuMesh(render::flash_mesh());
    pickup_mesh_ = render::GpuMesh(render::pickup_mesh());
    shard_mesh_ = render::GpuMesh(render::shard_mesh());
    photon_mesh_ = render::GpuMesh(render::photon_mesh());
    hud.visible = !demo;
    audio_ = std::make_unique<audio::Device>();
    if (!audio_->ok()) audio_.reset();
    apply_level();
    sync_bodies();
    update_hud();
}

Game::~Game() {
    if (session) session->close();
}

void Game::apply_level() {
    const Level* lv = world->level;
    if (!levels_.count(lv->index)) {
        LevelGfx g;
        for (auto& part : render::build_static(*world)) {
            render::GpuMesh m(part.mesh);
            part.mesh = {};
            g.parts.emplace_back(std::move(part), std::move(m));
        }
        g.hand = render::GpuMesh(render::clock_hand_mesh(lv->theme.night));
        levels_[lv->index] = std::move(g);
    }
    level_ = lv;
    entities_.clear();  // obstacles are rebuilt for the new level's style
    hud.minimap.set_track(*world->track);
}

void Game::sync_bodies() {
    auto bodies = session->bodies();
    std::map<const Body*, Entity> keep;
    for (Body* b : bodies) {
        std::string sig = b->kind;
        render::MeshBuilder mb;
        if (b->is_car()) {
            auto* car = static_cast<Car*>(b);
            sig += ui::strf("/%.3f/%.3f/%.3f", car->colour[0], car->colour[1], car->colour[2]);
        }
        auto it = entities_.find(b);
        if (it != entities_.end() && it->second.sig == sig) {
            keep[b] = std::move(it->second);
            continue;
        }
        if (b->is_car()) {
            auto* car = static_cast<Car*>(b);
            mb = render::car_mesh(car->colour);
        } else if (auto* sl = dynamic_cast<Slider*>(b)) {
            (void)sl;
            mb = render::obstacle_mesh("slider", level_->decor, {4.4, 4.4, 4.4});
        } else {
            double size = static_cast<Crate*>(b)->size;
            mb = render::obstacle_mesh(b->mass > 1 ? "heavy" : "crate", level_->decor, {size, size, size});
        }
        keep[b] = Entity{render::GpuMesh(mb), sig};
    }
    entities_ = std::move(keep);
}

void Game::set_session(std::unique_ptr<Session> s, bool demo_) {
    if (session && session.get() != s.get()) session->close();
    session = std::move(s);
    world = &session->world();
    demo = demo_;
    autopilot = false;
    if (paused) toggle_pause();
    hud.visible = !demo;
    flashes_.clear();
    airborne_ = false;
    landed_at_ = -1e9;
    flight_ = hud.jump = {};
    heard_.valid = false;
    engine_cars_.fill(nullptr);
    apply_level();
    sync_bodies();
    update_hud();
}

void Game::toggle_pause() {
    paused = !paused;
    sfx(audio::Sfx::Click, 0.6);
    if (paused) {
        bool local = dynamic_cast<LocalSession*>(session.get()) != nullptr;
        pause_menu.show(on_escape != nullptr && !demo, !local, !demo);
    } else {
        pause_menu.enabled = false;
        resumed_at_ = frame_;  // the pad button that resumed must not also act in the race
    }
}

void Game::go_home() {
    toggle_pause();
    if (on_escape) on_escape();
}

void Game::input(std::string key) {
    bool pad = key.rfind("pad ", 0) == 0;
    if (pad && resumed_at_ == frame_) return;
    if (key == "escape" || key == "pad start") {
        toggle_pause();
        return;
    }
    if (paused) {
        if (pad || key == "enter" || key == "space") pause_menu.input(key == "enter" || key == "space" ? "pad a" : key);
        return;
    }
    if (home && home->enabled) {
        home->input(key);
        return;
    }
    if (pad) {
        RaceView view = session->race_view();
        bool lobby = session->multiplayer && view.state == LOBBY;
        auto it = PAD_KEYS.find(key);
        key = key == "pad a" && lobby ? "enter" : it != PAD_KEYS.end() ? it->second : key;  // online lobby: ready
    }
    if (key == "m" || key == "n") {  // music / sound: in every mode
        bool& on = key == "m" ? music_on : sound_on;
        on = !on;
        sfx(audio::Sfx::Click, 0.6);
        update_hud();
        return;
    }
    if (key == "t") {
        if (auto* local = dynamic_cast<LocalSession*>(session.get()); local && local->mode == "quick") {
            sfx(audio::Sfx::Click, 0.6);
            if (demo)  // --demo quick race: take over the wheel
                demo = false;
            else
                autopilot = !autopilot;
            update_hud();
            return;
        }
    }
    if (demo) {
        if (key == "[" || key == "]") {
            if (auto* local = dynamic_cast<LocalSession*>(session.get())) {
                local->switch_map(key == "[" ? -1 : 1);
                apply_level();
                sync_bodies();
                update_hud();
            }
        }
        return;
    }
    if (key == "r") {
        fx.relativistic = !fx.relativistic;
    } else if (key == "v") {
        fx.optical = !fx.optical;
    } else if (key == "1") {
        fx.contraction = !fx.contraction;
    } else if (key == "2") {
        fx.simultaneity = !fx.simultaneity;
    } else if (key == "3") {
        fx.aberration = !fx.aberration;
    } else if (key == "4") {
        fx.doppler = !fx.doppler;
    } else if (key == "5") {
        fx.beaming = !fx.beaming;
    } else if (key == "c") {
        first_person = !first_person;
    } else if ((key == "[" || key == "]") && session->can_change_c) {
        session->set_c(std::clamp(world->cfg->c * (key == "[" ? 0.8 : 1.25), C_MIN, C_MAX));
    } else if (key == "h") {
        show_help = !show_help;
    } else if (key == "g") {
        post_fx = !post_fx;
    } else if (!session->handle_key(key)) {
        return;
    }
    if (key == "backspace") sfx(audio::Sfx::Respawn);
    else if (key != "space" && key != "enter") sfx(audio::Sfx::Click, 0.6);
    update_hud();
}

static std::string key_name(SDL_Keycode k) {
    switch (k) {
        case SDLK_ESCAPE: return "escape";
        case SDLK_SPACE: return "space";
        case SDLK_BACKSPACE: return "backspace";
        case SDLK_RETURN: case SDLK_KP_ENTER: return "enter";
        case SDLK_TAB: return "tab";
        default: break;
    }
    if (k >= 32 && k < 127) return std::string(1, char(k));
    return "";
}

void Game::handle_event(const SDL_Event& ev) {
    pads.handle_event(ev);
    auto ui_pos = [this](int px, int py, int ww, int wh) {  // window coords -> UI coords inside the letterbox
        Viewport vp = letterbox(ww, wh);
        double aspect = double(vp.w) / vp.h;
        return std::pair{(double(px - vp.x) / vp.w - 0.5) * aspect, 0.5 - double(py - vp.y) / vp.h};
    };
    if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
        std::string k = key_name(ev.key.keysym.sym);
        if (!k.empty()) input(k);
    } else if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_BACKSPACE && home && home->typing()) {
        home->input("backspace");
    } else if (ev.type == SDL_TEXTINPUT) {
        if (home && home->enabled && !paused) home->text_input(ev.text.text);
    } else if (ev.type == SDL_MOUSEMOTION || ev.type == SDL_MOUSEBUTTONDOWN) {
        int ww, wh;
        SDL_GetWindowSize(SDL_GetWindowFromID(ev.type == SDL_MOUSEMOTION ? ev.motion.windowID : ev.button.windowID), &ww, &wh);
        auto [x, y] = ev.type == SDL_MOUSEMOTION ? ui_pos(ev.motion.x, ev.motion.y, ww, wh)
                                                 : ui_pos(ev.button.x, ev.button.y, ww, wh);
        bool click = ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT;
        if (paused) {
            click ? pause_menu.click(x, y) : pause_menu.mouse_move(x, y);
        } else if (home && home->enabled) {
            click ? home->click(x, y) : home->mouse_move(x, y);
        }
    }
}

void Game::update(double dt) {
    advanced_ = false;
    const Uint8* k = SDL_GetKeyboardState(nullptr);
    bool typing = home && home->enabled && home->typing();
    double target = typing ? 0.0 : double(k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) - double(k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT]);
    double throttle = typing ? 0.0 : double(k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]) - double(k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]);
    for (const std::string& key : pads.poll()) input(key);
    if (pads.connected()) {  // analog stick / triggers, added to the keys
        target = std::clamp(target + pads.steer, -1.0, 1.0);
        throttle = std::clamp(throttle + pads.throttle, -1.0, 1.0);
    }
    double rate = (target != 0.0 ? 3.0 : 6.0) * std::min(dt, 0.05);
    steer_ += std::clamp(target - steer_, -rate, rate);
    double st = steer_;
    if (paused) {
        if (dynamic_cast<LocalSession*>(session.get())) return;  // the world stands still
        throttle = 0.0;  // an online race can't wait for us
        st = steer_ = 0.0;
    } else if (demo || autopilot) {  // attract mode / autopilot: the AI drives our car too
        Car* p = session->player();
        p->ai_beta = 0.97;
        p->plan();
        p->autopilot();
        throttle = p->throttle;
        st = steer_ = p->steer;
        p->ai_beta = -1.0;
        if (!p->item.empty()) p->use_item = true;
    }
    session->advance(dt, throttle, st);
    advanced_ = true;
    throttle_ = throttle;
    Car* p = session->player();
    double wall = p->wall_hit ? (*p->wall_hit)[2] : -1.0;
    std::string hit;
    if (p->last_collision) {
        const auto& lc = *p->last_collision;
        hit = lc.other + ui::strf("%.6g/%.6g/%.6g/%.6g/%.6g", lc.E0, lc.E1, lc.p1.x, lc.p1.z, lc.E_target);
    }
    bool new_wall = wall != wall_tau_ && wall >= 0, new_hit = !hit.empty() && hit != last_hit_;
    if (!demo && (new_wall || new_hit)) pads.rumble(0.8, 200);
    sound_events(*p, new_wall, new_hit);
    wall_tau_ = wall;
    last_hit_ = hit;
    if (world->level != level_) apply_level();
    sync_bodies();
}

void Game::frame(double dt, Viewport vp) {
    width_ = vp.w;
    height_ = vp.h;
    vx_ = vp.x;
    vy_ = vp.y;
    real_time_ += dt;
    fps_ += (1.0 / std::max(dt, 1e-4) - fps_) * 0.05;
    update(dt);
    // On the home screen the race is seen through the left of the slash: shift the picture so the car sits
    // there, easing back to the centre when a race starts.
    double shift_target = home && home->enabled ? -0.15 : 0.0;
    view_shift_ += (shift_target - view_shift_) * (frame_ == 0 ? 1.0 : std::min(1.0, dt * 4.0));
    render_view();
    render_effects(std::min(dt, 0.05));
    double c = world->cfg->c, sp = vlen(obs_vel_);
    hud.set_speed(std::min(sp / c, 0.99999), rel::gamma(std::min(sp, 0.99999 * c), c), fx.relativistic, frame_ % 3 == 0);
    if (frame_ % 2 == 0) {
        std::vector<ui::MapCar> cars;
        for (Body* b : session->bodies())
            if (b->is_car()) {
                auto* car = static_cast<Car*>(b);
                cars.push_back({car->pos.x, car->pos.z, car->heading, car->colour, car == session->player()});
            }
        hud.minimap.update(std::move(cars));
    }
    if (frame_ % 6 == 3) update_hud();
    live_hud();
    draw_ui();
    audio_frame();
    ++frame_;
}

}  // namespace ls
