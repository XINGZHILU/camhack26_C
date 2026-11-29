// Effects (pickups, photon pulses, crash flashes, glare, threat markers), post-processing and the UI pass.
#include <algorithm>
#include <cmath>

#include "game.hpp"
#include "ui/icons.hpp"
#include "net/client.hpp"

namespace ls {

using render::model_matrix;

// What the pause screen shows about the current race.
static ui::PauseInfo pause_info(Session& session, const Level* level) {
    RaceView v = session.race_view();
    ui::PauseInfo info;
    info.track = level ? level->name : "";
    info.stats = v.entered && (v.state == COUNTDOWN || v.state == RACING);
    info.lap = v.finished ? "DONE" : ui::strf("%d / %d", v.lap, v.laps);
    info.position = v.position ? ui::strf("%d / %d", *v.position, v.count) : "-";
    double t = std::max(0.0, v.tau);  // race time on your own clock
    info.time = ui::strf("%d:%06.3f", int(t / 60), std::fmod(t, 60.0));
    if (auto* net = dynamic_cast<net::NetSession*>(&session)) {  // hosting: "room code K7QD"
        const std::string prefix = "room code ";
        if (net->invite.rfind(prefix, 0) == 0) info.room = net->invite.substr(prefix.size());
    }
    return info;
}

void Game::render_effects(double dt) {
    World& w = *world;
    double spin = 90.0 * w.t * M_PI / 180.0;
    world_prog_.use();
    for (const Collectible& pk : w.pickups)
        if (w.t >= pk.until)
            draw_object(pickup_mesh_, model_matrix({pk.pos.x, pk.pos.y + 0.3 * std::sin(2.0 * w.t + pk.pos.x), pk.pos.z}, spin), ZERO, 0.0);
    for (const Collectible& sh : w.shards)
        if (w.t >= sh.until)
            draw_object(shard_mesh_, model_matrix({sh.pos.x, sh.pos.y + 0.25 * std::sin(3.0 * w.t + sh.pos.z), sh.pos.z}, -2.0 * spin), ZERO, 0.0);
    for (auto& [pos, d] : session->photons())  // drawn just below c
        draw_object(photon_mesh_, model_matrix(pos, std::atan2(d.x, d.z)), vscale(d, 0.995 * w.cfg->c), 0.0);
    if (advanced_) {
        Vec3 me = session->player()->pos;
        std::vector<Flash> events = session->flash_events();  // a network session hands each out once
        for (const Flash& f : events) {  // crash / photon flashes
            if (f.energy > 20.0 && flashes_.size() < 16) {
                flashes_.push_back({vadd(f.pos, {0.0, 1.0, 0.0}), 0.0, 1.5 + 0.2 * std::cbrt(f.energy)});
                if (vlen(vsub(f.pos, me)) < 12.0) shake_ = std::max(shake_, std::min(2.5, f.energy / 1500.0));
            }
        }
        flash_sounds(events);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);  // additive light
    glDepthMask(GL_FALSE);
    for (FlashFx& f : flashes_) {
        if (advanced_) f.age += dt;
        double k = f.age / 0.45, s = f.size * (0.5 + 1.5 * k);  // expands ...
        float fade = float(std::pow(std::max(0.0, 1.0 - k), 1.5));  // ... and fades out
        draw_object(flash_mesh_, model_matrix(f.pos, cam_yaw_, -cam_pitch_, 0.0, {s, s, s}), ZERO, 0.0, {fade, fade, fade, 1});
    }
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    flashes_.erase(std::remove_if(flashes_.begin(), flashes_.end(), [](const FlashFx& f) { return f.age >= 0.45; }),
                   flashes_.end());
    if (advanced_) shake_ = std::max(0.0, shake_ - 4.0 * dt);
    glare();
    threats();
}

// Glare in the sky at high speed: the sky's light crowds into the direction of motion
// (aberration) and is beamed (D^4), so a blue-white glare grows there; the sun flares too.
void Game::glare() {
    double c = world->cfg->c, sp = vlen(obs_vel_);
    glare_a_ = glare_b_ = {0, 0, 0};
    const Theme& th = level_->theme;
    for (int i = 0; i < 3; ++i) glare_col_b_[i] = float(std::min(1.0, th.sun[i] * 1.6));
    if (!(fx.relativistic && fx.optical && post_fx && sp > 1.0)) return;
    double g = rel::gamma(std::min(sp, 0.99999 * c), c);
    double strength = std::clamp((g - 1.4) / 3.0, 0.0, 1.6);
    auto p = screen(vadd(obs_, vscale(obs_vel_, 1000.0 / sp)));
    if (p && strength > 0.0) glare_a_ = {float((p->first + 1) / 2), float((p->second + 1) / 2), float(strength)};
    auto seen = rel::observe(vscale(Vec3{th.sun_dir[0], th.sun_dir[1], th.sun_dir[2]}, 1e5), obs_vel_, c);
    p = screen(vadd(obs_, vscale(seen.pos, 1000.0 / vlen(seen.pos))));
    if (p)
        glare_b_ = {float((p->first + 1) / 2), float((p->second + 1) / 2),
                    float(th.sun_glow * std::min(2.0, std::pow(std::max(0.0, seen.D - 1.0), 1.3)) * 0.6)};
}

// At speed, aberration shows things ahead further away than they are: flag whatever the car
// will actually hit within 1.2 s (world-frame motion) at the spot where it *appears*.
void Game::threats() {
    threats_.clear();
    if (!fx.relativistic) return;
    Car* p = session->player();
    std::vector<std::pair<double, Body*>> found;
    for (Body* b : session->bodies()) {
        if (b == p) continue;
        Vec3 r = vsub(b->pos, p->pos), u = vsub(b->vel, p->vel);
        double uu = vdot(u, u), t_hit = uu > 1.0 ? -vdot(r, u) / uu : -1.0;
        if (t_hit > 0.05 && t_hit < 1.2 && vlen(vadd(r, vscale(u, t_hit))) < b->radius + p->radius + 1.0)
            found.push_back({t_hit, b});
    }
    std::sort(found.begin(), found.end(), [](auto& a, auto& b) { return a.first < b.first; });
    for (size_t k = 0; k < found.size() && k < 3; ++k) {
        auto [t_hit, b] = found[k];
        Vec3 lp = perceive(vadd(vsub(b->pos, obs_), {0.0, 2.5, 0.0}), b->vel).first;
        if (auto s = screen(vadd(obs_, lp))) {
            bool looks_far = vlen(lp) > 1.5 * vlen(vsub(b->pos, obs_));
            threats_.push_back({*s, t_hit, looks_far});
        }
    }
}

void Game::draw_ui() {
    const Theme& th = level_->theme;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(vx_, vy_, width_, height_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    post_prog_.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, target_.texture());
    post_prog_.set_int("tex", 0);
    post_prog_.set("texel", 1.0f / float(width_), 1.0f / float(height_));
    post_prog_.set("bloom", float(post_fx ? th.bloom : 0.0));
    post_prog_.set("vignette", post_fx ? 0.55f : 0.0f);
    post_prog_.set("grade", post_fx ? Vec3{th.grade[0], th.grade[1], th.grade[2]} : Vec3{1, 1, 1});
    post_prog_.set("aspect", float(width_) / float(std::max(height_, 1)));
    post_prog_.set("glare_a", Vec3{glare_a_[0], glare_a_[1], glare_a_[2]});
    post_prog_.set("glare_b", Vec3{glare_b_[0], glare_b_[1], glare_b_[2]});
    post_prog_.set("glare_col_a", Vec3{0.75, 0.85, 1.0});
    post_prog_.set("glare_col_b", Vec3{glare_col_b_[0], glare_col_b_[1], glare_col_b_[2]});
    post_quad_.draw();

    draw_.begin(width_, height_);
    double aspect = draw_.aspect, view_h = 2.0 * std::tan(FOV * M_PI / 360.0) / aspect;
    for (const Label& lab : labels_) {  // constant on-screen size up close, shrinking further away
        auto s = screen(vadd(obs_, lab.rel));
        if (!s) continue;
        double dist = vlen(lab.rel);
        draw_.text(lab.text, s->first * aspect / 2, s->second / 2, std::min(60.0, 1.5 * dist) / (dist * view_h), 0, 0, lab.col,
                   ui::Font::Bold);
    }
    if (paused) {
        pause_menu.info = pause_info(*session, level_);
        pause_menu.draw(draw_);
    } else if (results_ && !(home && home->enabled)) {
        ui::draw_results(draw_, *results_);
    } else {
        for (const Threat& tr : threats_)  // warning icon at the spot where it appears
            ui::threat_marker(draw_, tr.at.first * aspect / 2, tr.at.second / 2, tr.t_hit, tr.looks_far, real_time_);
        hud.draw(draw_);
        if (home && home->enabled) home->draw(draw_, real_time_);
    }
    draw_.text(ui::strf("%.0f", fps_), draw_.right() - 0.01, 0.5 - 0.01, 0.8, 0.5, 0.5, ui::rgb(0.6, 0.6, 0.6, 0.8));
    draw_.flush();
}

}  // namespace ls
