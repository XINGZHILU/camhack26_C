// The game client: renders any Session (LocalSession or net::NetSession) through the
// relativistic shader, with the HUD, the pause menu and (from main) the home screen.
#pragma once

#include <SDL.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "render/gl.hpp"
#include "render/scenery.hpp"
#include "ui/controller.hpp"
#include "ui/draw.hpp"
#include "ui/hud.hpp"
#include "ui/menu.hpp"
#include "world/sim.hpp"

namespace ls {

struct Effects {
    bool relativistic = true;  // false: classical (Galilean) rendering of the same physics
    bool optical = true;       // true: what the camera sees; false: rest-frame measurement
    bool contraction = true, simultaneity = true, aberration = true, doppler = true, beaming = true;
};

inline constexpr double C_MIN = 30.0, C_MAX = 1000.0;
inline constexpr double EVENT_TIME = 3.0;  // proper seconds that boost / barrier messages stay on screen
inline constexpr double FOV = 100.0;       // horizontal field of view, degrees
inline constexpr double ASPECT = 16.0 / 9.0;  // the game always renders at this shape

// The largest ASPECT rectangle centred in a w x h surface; the rest is black bars.
struct Viewport { int x, y, w, h; };
inline Viewport letterbox(int w, int h) {
    int vw = w, vh = int(w / ASPECT + 0.5);
    if (vh > h) { vh = h; vw = int(h * ASPECT + 0.5); }
    vw = vw < 1 ? 1 : vw;
    vh = vh < 1 ? 1 : vh;
    return {(w - vw) / 2, (h - vh) / 2, vw, vh};
}

class Game {
public:
    Game(std::unique_ptr<Session> session, bool demo, std::function<void()> on_escape, bool testing);
    ~Game();

    std::unique_ptr<Session> session;
    World* world = nullptr;
    bool demo, testing, paused = false, quit = false;
    std::function<void()> on_escape;
    ui::Pads pads;
    ui::Hud hud;
    ui::PauseMenu pause_menu;
    std::unique_ptr<ui::HomeScreen> home;
    Effects fx;
    bool first_person = false, show_help = true, post_fx = true;

    void set_session(std::unique_ptr<Session> s, bool demo = false);
    void toggle_pause();
    void go_home();
    void input(std::string key);
    void handle_event(const SDL_Event& ev);
    void frame(double dt, Viewport vp);  // simulate, render and draw the UI into vp of the window

private:
    struct Entity {
        render::GpuMesh mesh;
        std::string sig;
    };
    struct LevelGfx {
        std::vector<std::pair<render::StaticPart, render::GpuMesh>> parts;
        render::GpuMesh hand;
    };
    struct FlashFx {
        Vec3 pos;
        double age, size;
    };
    struct Label {
        Vec3 rel;  // where it appears, relative to the observer
        std::string text;
        ui::Col col;
    };

    render::Program world_prog_, post_prog_;
    render::GpuMesh post_quad_, shadow_mesh_, flash_mesh_, pickup_mesh_, shard_mesh_, photon_mesh_;
    render::RenderTarget target_;
    ui::Draw draw_;
    std::map<int, LevelGfx> levels_;
    const Level* level_ = nullptr;
    std::map<const Body*, Entity> entities_;
    std::vector<FlashFx> flashes_;
    std::vector<Label> labels_;
    std::vector<std::pair<ui::P2d, std::string>> threats_;
    double steer_ = 0.0, shake_ = 0.0, real_time_ = 0.0, fps_ = 60.0;
    long frame_ = 0, resumed_at_ = -1;
    std::mt19937_64 rng_{3};
    Vec3 obs_{}, obs_vel_{};
    double cam_yaw_ = 0.0, cam_pitch_ = 0.0;
    double view_shift_ = 0.0;  // lens shift of the 3D view (screen widths); left of the home screen's panel
    render::Mat4 viewproj_ = render::identity();
    std::array<float, 3> glare_a_{}, glare_b_{}, glare_col_b_{1.0f, 0.9f, 0.7f};
    bool advanced_ = false;  // the session moved on this frame
    double wall_tau_ = -1.0;
    std::string last_hit_;
    std::optional<RaceView> results_;  // set while the end-of-race leaderboard is up
    int width_ = 1280, height_ = 720, vx_ = 0, vy_ = 0;

    void apply_level();
    void sync_bodies();
    void update(double dt);
    std::tuple<Vec3, Vec3, double> observer() const;
    std::pair<Vec3, double> perceive(Vec3 d, Vec3 w = ZERO) const;
    double anchor_time(const Body& body, Vec3 obs) const;
    std::optional<ui::P2d> screen(Vec3 world_point) const;  // in -1..1 (x right, y up), or none if behind
    void render_view();
    void draw_object(const render::GpuMesh& mesh, const render::Mat4& model, Vec3 vel, double dt,
                     std::array<float, 4> colour = {1, 1, 1, 1});
    void render_effects(double dt);
    void glare();
    void threats();
    void place_label(Vec3 rel_pos, const std::string& text, ui::Col col);
    std::vector<std::string> item_lines() const;
    std::string physics_text() const;
    void update_hud();
    void draw_ui();
    void set_theme_uniforms();
};

}  // namespace ls
