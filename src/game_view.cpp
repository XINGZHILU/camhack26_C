// Perception and rendering: where the player sees each body, the world pass through the
// relativistic shader, effects (pickups, photons, flashes, shadows, glare) and the UI.
#include <algorithm>
#include <cmath>

#include "game.hpp"

namespace ls {

using render::Mat4;
using render::model_matrix;

static double deg(double r) { return r * 180.0 / M_PI; }
static double rad(double d) { return d * M_PI / 180.0; }

// Camera event: rigidly attached to the car, so its offset is Lorentz-contracted in the world frame.
std::tuple<Vec3, Vec3, double> Game::observer() const {
    BodyState s = session->player()->state_at(world->t);
    Vec3 fwd{std::sin(s.heading), 0.0, std::cos(s.heading)};
    Vec3 off = first_person ? vadd(vscale(fwd, 0.6), {0, 1.45, 0}) : vadd(vscale(fwd, -12.0), {0, 4.4, 0});
    if (fx.relativistic && fx.contraction) off = rel::contract(off, s.vel, world->cfg->c);
    return {vadd(s.pos, off), s.vel, s.heading};
}

// CPU twin of the vertex shader (rel::observe) for labels, clock hands and markers.
std::pair<Vec3, double> Game::perceive(Vec3 d, Vec3 w) const {
    if (!fx.relativistic) return {d, 0.0};
    auto o = rel::observe(d, obs_vel_, world->cfg->c, w, {fx.optical, fx.simultaneity, fx.contraction, fx.aberration});
    return {o.pos, o.dt};
}

// World time of the event of `body` that is displayed for the observer.
double Game::anchor_time(const Body& body, Vec3 obs) const {
    const World& w = *world;
    if (body.vel == ZERO && !body.kinematic && (body.states.empty() || body.states[0].pos == body.pos))
        return w.t;  // never moved: every event looks the same
    if (fx.relativistic && fx.optical) return retarded_time(body, obs, w.t, w.cfg->c);  // past light cone
    if (fx.relativistic && fx.simultaneity) return simultaneous_time(body, obs, obs_vel_, w.t, w.cfg->c);  // S' "now"
    return w.t;  // S "now"
}

std::optional<ui::P2d> Game::screen(Vec3 p) const {
    const Mat4& m = viewproj_;
    double x = m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12];
    double y = m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13];
    double w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    if (w <= 1e-6) return std::nullopt;
    return ui::P2d{x / w, y / w};
}

void Game::set_theme_uniforms() {
    const Theme& th = level_->theme;
    auto v3 = [](const Colour& c) { return Vec3{c[0], c[1], c[2]}; };
    world_prog_.set("sun_dir", vnorm(v3(th.sun_dir)));
    world_prog_.set("sun_col", v3(th.sun));
    world_prog_.set("amb_sky", v3(th.amb_sky));
    world_prog_.set("amb_ground", v3(th.amb_ground));
    world_prog_.set("fog_col", v3(th.fog));
    world_prog_.set("fog_k", float(th.fog_density));
    world_prog_.set("mist_k", float(th.mist_density));
    world_prog_.set("mist_h", float(th.mist_height));
    world_prog_.set("sun_glow", float(th.sun_glow));
}

void Game::draw_object(const render::GpuMesh& mesh, const Mat4& model, Vec3 vel, double dt, std::array<float, 4> col) {
    world_prog_.set("u_model", model);
    world_prog_.set("obj_vel", vel);
    world_prog_.set("obj_dt", float(dt));
    world_prog_.set("u_colour_scale", col[0], col[1], col[2], col[3]);
    mesh.draw();
}

void Game::render_view() {
    World& w = *world;
    double c = w.cfg->c, t = w.t;
    auto [obs, v, heading] = observer();
    obs_ = obs;
    obs_vel_ = v;
    std::uniform_real_distribution<double> u(-1.0, 1.0);
    Vec3 jitter{u(rng_) * shake_, u(rng_) * shake_, u(rng_) * shake_};  // crash shake
    Vec3 eye = vadd(obs, vscale(jitter, 0.35));
    cam_pitch_ = rad((first_person ? 3.0 : 10.0) + jitter.x);
    cam_yaw_ = heading + rad(jitter.y);
    double aspect = double(width_) / std::max(height_, 1);
    viewproj_ = render::mul(render::perspective(FOV, aspect, 0.3, 5e5, view_shift_),
                            render::view_matrix(eye, cam_yaw_, cam_pitch_));

    target_.resize(width_, height_);
    target_.bind();
    const Colour& fog = level_->theme.fog;
    glClearColor(float(fog[0]), float(fog[1]), float(fog[2]), 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_CULL_FACE);  // double sided: aberration can show surfaces from behind
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);

    world_prog_.use();
    world_prog_.set("u_viewproj", viewproj_);
    world_prog_.set("obs_pos", obs);
    world_prog_.set("obs_vel", v);
    world_prog_.set("light_c", float(c));
    world_prog_.set("fx", fx.relativistic, fx.contraction, fx.simultaneity, fx.optical);
    world_prog_.set("fx2", fx.aberration, fx.doppler, fx.beaming, 0.0f);
    world_prog_.set("world_time", float(std::fmod(t, 3600.0)));
    world_prog_.set("shadow_k", 0.0f);
    world_prog_.set("particle_box", 0.0f);
    set_theme_uniforms();

    LevelGfx& g = levels_[level_->index];
    for (auto& [part, mesh] : g.parts) {
        if (part.depth_offset) {
            glEnable(GL_POLYGON_OFFSET_FILL);
            glPolygonOffset(-1.0f * part.depth_offset, -4.0f * part.depth_offset);
        }
        world_prog_.set("particle_box", float(part.particle_box));
        world_prog_.set("particle_height", float(part.particle_height));
        draw_object(mesh, render::identity(), part.particle_box > 0 ? part.air_velocity : ZERO, 0.0);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    world_prog_.set("particle_box", 0.0f);

    labels_.clear();
    struct Shadow {
        Mat4 model;
        Vec3 vel;
        double dt, k;
    };
    std::vector<Shadow> shadows;
    Car* me = session->player();
    for (auto& [body, ent] : entities_) {
        if (first_person && body == me) continue;
        double ta = anchor_time(*body, obs);
        BodyState s = body->state_at(ta);
        double pitch = 0.0, roll = 0.0;
        std::array<float, 4> col{1, 1, 1, 1};
        if (body->is_car()) {  // on the road: tilted to its surface; in the air: nose along the flight path
            auto* car = static_cast<const Car*>(body);
            const Track& tr = *w.track;
            if (s.pos.y - tr.height(s.pos.x, s.pos.z) < 0.3) {
                P2 grad = tr.height_grad(s.pos.x, s.pos.z);
                double fx = std::sin(s.heading), fz = std::cos(s.heading);
                pitch = std::atan(grad[0] * fx + grad[1] * fz);
                roll = std::atan(grad[0] * fz - grad[1] * fx);
            } else {
                pitch = std::atan2(s.vel.y, std::max(std::hypot(s.vel.x, s.vel.z), 1.0));
            }
            if (car->armoured()) col = {1.5f, 1.25f, 0.55f, 1};
            else if (car->tau < car->rocket_until) col = {1.3f, 1.1f, 1.0f, 1};
        }
        draw_object(ent.mesh, model_matrix(s.pos, s.heading, pitch, roll), s.vel, ta - t, col);
        // Soft shadow on the ground, cast away from the sun: it slides away and fades in the air.
        const Track& tr = *w.track;
        const Colour& sun = level_->theme.sun_dir;
        double above = std::max(0.0, s.pos.y - tr.height(s.pos.x, s.pos.z));
        double drop = (std::min(above, 25.0) + 0.8) / std::max(sun[1], 0.25);
        double gx = s.pos.x - sun[0] * drop, gz = s.pos.z - sun[2] * drop;
        bool is_car = body->is_car();
        double r = (is_car ? 2.6 : 1.3 * (body->kinematic ? 2.6 : body->radius)) * (1.0 + above / 25.0);
        P2 grad = tr.height_grad(gx, gz);
        double fx_ = std::sin(s.heading), fz = std::cos(s.heading);
        Mat4 sm = model_matrix({gx, tr.height(gx, gz) + 0.3, gz}, s.heading, std::atan(grad[0] * fx_ + grad[1] * fz),
                               std::atan(grad[0] * fz - grad[1] * fx_), {r, 1.0, r * (is_car ? 1.45 : 1.0)});
        double k = (level_->theme.night ? 0.5 : 0.8) * std::max(0.15, 1.0 - above / 20.0);
        shadows.push_back({sm, s.vel, ta - t, k});
        if (is_car && body != me) {  // other cars carry their own clocks
            auto* car = static_cast<const Car*>(body);
            Vec3 d0 = vsub(vsub(vadd(s.pos, {0, 4.0, 0}), obs), vscale(s.vel, ta - t));
            auto text = session->label(*body, s.tau);
            place_label(perceive(d0, s.vel).first, text.value_or(""), ui::rgb(car->colour[0], car->colour[1], car->colour[2]));
        }
    }
    // Synchronised track clocks: each shows world time at the displayed event.
    for (auto& [cp, right] : w.clocks) {
        double dt = perceive(vsub(cp, obs)).second;
        Vec3 hp{cp.x - 0.05 * right.x, cp.y, cp.z - 0.05 * right.z};
        draw_object(g.hand, model_matrix(hp, std::atan2(right.x, right.z), 0.0, -rad(std::fmod(6.0 * (t + dt), 360.0))),
                    ZERO, 0.0);  // one turn per 60 s
        Vec3 lp = perceive(vsub({cp.x, cp.y + 4.6, cp.z}, obs)).first;
        place_label(lp, ui::strf("%.1f", t + dt), ui::WHITE);
    }
    // Shadows only remove light: blended, no depth writes, pulled towards the camera.
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(-2.0f, -8.0f);
    for (auto& sh : shadows) {
        world_prog_.set("shadow_k", float(sh.k));
        draw_object(shadow_mesh_, sh.model, sh.vel, sh.dt);
    }
    world_prog_.set("shadow_k", 0.0f);
    glDisable(GL_POLYGON_OFFSET_FILL);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

void Game::place_label(Vec3 rel_pos, const std::string& text, ui::Col col) {
    double dist = vlen(rel_pos);
    if (dist > 4.0 && dist < 400.0 && !text.empty()) labels_.push_back({rel_pos, text, col});  // too small further away
}

}  // namespace ls
