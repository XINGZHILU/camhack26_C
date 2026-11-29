// HUD texts: power-up lines, the physics panel (testing mode), race / rank panels and the legend.
#include <algorithm>
#include <cmath>

#include "game.hpp"

namespace ls {

using ui::strf;

static const std::map<std::string, std::string> ITEM_TEXT = {
    {"rocket", "RAPIDITY ROCKET: +0.6 rapidity in 1.5 s, limiter raised to 0.999c"},
    {"photon", "PHOTON BLAST: fire light backwards - recoil boosts you, Doppler punch hits chasers"},
    {"armour", "REST-MASS ARMOUR: store energy as rest mass (m = E/c^2), x8 inertia for 6 s"}};

// a, b, x, y, shoulders, back, start, right trigger, left trigger
static const std::map<std::string, std::array<const char*, 9>> PAD_HELP = {
    {"xbox", {"A", "B", "X", "Y", "LB/RB", "View", "Menu", "RT", "LT"}},
    {"playstation", {"Cross", "Circle", "Square", "Triangle", "L1/R1", "Create", "Options", "R2", "L2"}}};

static const std::array<const char*, 9>& pad_names(const ui::Pads& pads) {
    auto it = PAD_HELP.find(pads.kind());
    return (it != PAD_HELP.end() ? it : PAD_HELP.find("xbox"))->second;
}

static std::string join(const std::vector<std::string>& lines) {
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) out += (i ? "\n" : "") + lines[i];
    return out;
}

std::vector<std::string> Game::item_lines() const {
    const Car* p = session->player();
    std::vector<std::string> lines;
    if (!p->item.empty()) lines.push_back("ITEM      [Space] " + ITEM_TEXT.at(p->item));
    if (p->tau < p->rocket_until) lines.push_back(strf("ROCKET    burning, %.1f s left (limiter 0.999c)", p->rocket_until - p->tau));
    if (p->armoured())
        lines.push_back(strf("ARMOUR    x%.0f inertia, %.1f s left", world->cfg->armour_factor, p->armour_until - p->tau));
    return lines;
}

std::string Game::physics_text() const {
    const World& w = *world;
    Car* p = session->player();
    double c = w.cfg->c, m = p->mass;
    double v = std::min(vlen(obs_vel_), 0.99999 * c), b = v / c, g = rel::gamma(v, c);
    std::vector<std::string> lines = {
        strf("SPEED     %7.2f u/s = %6.2f %% of c      c = %.0f u/s", v, 100 * b, c),
        strf("LORENTZ   gamma = %.4f   rapidity = %.3f", g, rel::rapidity(v, c)),
        strf("TIME      your clock tau = %8.2f s   world t = %8.2f s", p->tau, w.t),
        strf("ENERGY    E = gamma m c^2 = %9.1f  kinetic %9.1f  (Newton %.1f)", g * m * c * c, (g - 1) * m * c * c, 0.5 * m * v * v),
        strf("MOMENTUM  p = gamma m v = %8.1f  (Newton m v = %.1f)", g * m * v, m * v)};
    if (b > 0.001)
        lines.push_back(strf("OPTICS    Doppler ahead x%.2f, behind x%.2f; abeam seen %.1f deg ahead", std::sqrt((1 + b) / (1 - b)),
                             std::sqrt((1 - b) / (1 + b)), std::acos(b) * 180.0 / M_PI));
    auto others = session->other_cars();
    if (!others.empty()) {
        Car* car = *std::min_element(others.begin(), others.end(), [p](Car* a, Car* o) {
            return vlen(vsub(a->pos, p->pos)) < vlen(vsub(o->pos, p->pos));
        });
        double rv = vlen(rel::velocity_in_frame(car->vel, p->vel, c)), gal = vlen(vsub(car->vel, p->vel));
        lines.push_back(strf("NEAREST   %s: %.3f c in your frame (Galilean %.3f c)", car->kind.c_str(), rv / c, gal / c));
    }
    lines.push_back(strf("SHARDS    %d/%d: limiter %.4fc (+%.2f rapidity - equal steps, ever smaller gains)", p->shards,
                         w.cfg->max_shards, p->top_speed() / c, w.cfg->shard_rapidity * p->shards));
    for (auto& l : item_lines()) lines.push_back(l);
    if (p->air) {
        lines.push_back(strf("AIRBORNE  %.2f s on your clock, %.2f s on the track's", p->airtime.first, p->airtime.second));
    } else if (p->last_air && p->tau - (*p->last_air)[2] < EVENT_TIME) {
        auto& la = *p->last_air;
        lines.push_back(strf("AIRTIME   %.2f s your clock = %.2f s track time (time dilation kept you up %.1fx longer)", la[0],
                             la[1], la[1] / std::max(la[0], 1e-6)));
    }
    if (p->boost && p->tau - (*p->boost)[3] < EVENT_TIME) {
        auto [v0, kick, v1, _] = *p->boost;
        lines.push_back(strf("BOOST     rapidity +%.2f: %.3fc (+) %.3fc = %.3fc   (Galilean sum %.3fc)", w.cfg->boost_rapidity,
                             v0 / c, kick / c, v1 / c, (v0 + kick) / c));
    }
    if (p->wall_hit && p->tau - (*p->wall_hit)[2] < EVENT_TIME)
        lines.push_back(strf("BARRIER   hit at %.3fc, bounced off at %.3fc (inelastic: the wall absorbs energy)",
                             (*p->wall_hit)[0] / c, (*p->wall_hit)[1] / c));
    if (p->last_collision) {
        const CollisionInfo& lc = *p->last_collision;
        if (lc.photon) {
            std::string who = lc.target ? "HIT BY PHOTON from " + lc.other : "PHOTON hit " + lc.other;
            lines.push_back(strf("PHOTON    %s: E = %.0f in the target's frame (Doppler x%.2f vs the shooter's frame)", who.c_str(),
                                 lc.E_target, lc.doppler));
        } else if (lc.kinematic) {
            lines.push_back("COLLISION " + lc.other + ": bounced off in its rest frame (moving mirror), crumple zone took the energy");
        } else if (lc.energy) {
            lines.push_back(strf("COLLISION %s: total E %.1f -> %.1f, p (%.1f, %.1f) -> (%.1f, %.1f)", lc.other.c_str(), lc.E0, lc.E1,
                                 lc.p0.x, lc.p0.z, lc.p1.x, lc.p1.z));
            lines.push_back(strf("          + flash of heat & light %.0f (= mass %.3f via E = mc^2); it left at %.3f c", lc.flash,
                                 lc.flash / (c * c), lc.other_speed / c));
        }
    }
    return join(lines);
}

void Game::update_hud() {
    RaceView view = session->race_view();
    if (testing) {
        hud.physics.text = physics_text();
        hud.race.text = ui::race_text(view);
    } else {  // the rest is drawn as widgets; testing mode shows power-ups in the physics panel
        hud.rank.text = view.note.value_or("");
        const Car* p = session->player();
        const Config& cfg = *world->cfg;
        ui::RaceStatus& s = hud.status;
        s.show = view.entered && (view.state == COUNTDOWN || view.state == RACING);
        s.position = view.position;
        s.count = view.count;
        s.lap = view.lap;
        s.laps = view.laps;
        s.finished = view.finished;
        s.t = view.t;
        s.tau = view.tau;
        s.item_key = pads.connected() ? pad_names(pads)[0] : "SPACE";
        s.rocket_time = cfg.rocket_time;
        s.armour_time = cfg.armour_time;
        s.armour_factor = cfg.armour_factor;
        s.shards = p->shards;
        s.max_shards = cfg.max_shards;
        s.limiter = p->top_speed() / cfg.c;
    }
    auto [big, small] = session->banner();
    // The leaderboard has its own screen (ui::draw_results) instead of the banner's text box.
    results_.reset();
    if (!demo && view.state == RESULTS) {
        results_ = view;
        small.clear();
    }
    hud.banner(big, small);
    std::vector<std::string> help;
    if (show_help && !demo) {
        help.push_back(session->help);
        if (pads.connected()) {
            const auto& h = pad_names(pads);
            help.push_back(strf("pad: %s gas  %s brake  stick steer  %s item  %s back on track  %s camera  %s change c  "
                                "D-pad up/down R/V  %s help  %s menu",
                                h[7], h[8], h[0], h[2], h[3], h[4], h[5], h[6]));
        }
    }
    if (!testing) {
        bool rel = fx.relativistic, opt = fx.optical;
        hud.toggles.clear();
        if (demo)  // on autopilot the chips' keys do nothing (except M / N): say how to take over instead
            help = {"AUTOPILOT DRIVING - T resumes control; [ / ] switch map"};
        else
            hud.toggles = {{{"R", rel ? "RELATIVISTIC" : "CLASSICAL", rel, false},
                            {"V", opt ? "OPTICAL" : "MEASURED", true, !rel},
                            {"C", first_person ? "1ST PERSON" : "3RD PERSON", true, false},
                            {"M", "music", music_on, false},
                            {"N", "sound", sound_on, false}},
                           {{"1", "contraction", fx.contraction, !rel},
                            {"2", "simultaneity", fx.simultaneity, !rel || opt},
                            {"3", "aberration", fx.aberration, !rel || !opt},
                            {"4", "Doppler", fx.doppler, !rel || !opt},
                            {"5", "beaming", fx.beaming, !rel || !opt}}};
        hud.help.text = join(help);
        hud.icon_key = show_help && !demo;
        return;
    }
    auto on = [](bool f) { return f ? "ON " : "off"; };
    auto na = [](bool used) { return used ? " " : "*"; };
    std::vector<std::string> legend;
    if (demo) {
        legend.push_back("AUTOPILOT DRIVING - T resumes control; [ / ] switch map");
        legend.push_back(
            strf("%s | %s | contraction %s | simultaneity %s | aberration %s | Doppler %s | beaming %s",
                 fx.relativistic ? "RELATIVISTIC" : "CLASSICAL (Galilean)",
                 fx.optical ? "OPTICAL (what the camera sees)" : "MEASURED (rest-frame snapshot)", on(fx.contraction),
                 on(fx.simultaneity), on(fx.aberration), on(fx.doppler), on(fx.beaming)));
    } else {
        legend.push_back(
            strf("[R] %s   [V] %s   [C] camera %s person   [M] music %s [N] sound %s",
                 fx.relativistic ? "RELATIVISTIC" : "CLASSICAL (Galilean)",
                 fx.optical ? "OPTICAL (what the camera sees)" : "MEASURED (rest-frame snapshot)", first_person ? "1st" : "3rd",
                 on(music_on), on(sound_on)));
        legend.push_back(
            strf("[1] contraction %s [2] simultaneity %s%s[3] aberration %s%s[4] Doppler %s%s[5] beaming %s%s  * = no effect in this view",
                 on(fx.contraction), on(fx.simultaneity), na(!fx.optical), on(fx.aberration), na(fx.optical), on(fx.doppler),
                 na(fx.optical), on(fx.beaming), na(fx.optical)));
    }
    for (auto& l : help) legend.push_back(l);
    hud.legend.text = join(legend);
}

void Game::live_hud() {
    const Car* p = session->player();
    ui::RaceStatus& s = hud.status;
    s.item = p->item;
    s.rocket = std::max(0.0, p->rocket_until - p->tau);
    s.armour = p->armoured() ? p->armour_until - p->tau : 0.0;
    if (p->item != item_seen_) {  // explain a new power-up for a few seconds
        item_seen_ = p->item;
        item_at_ = real_time_;
    }
    auto it = ITEM_TEXT.find(p->item);
    s.item_tip = it != ITEM_TEXT.end() && real_time_ - item_at_ < 5.0 ? it->second : "";
    hud.contraction_note = !fx.relativistic ? "classical view [R]" : !fx.contraction ? "not drawn [1]" : "";
    hud.car_colour = ui::rgb(p->colour[0], p->colour[1], p->colour[2]);
    track_jump(*p);
}

// Jumps: the car's clock runs slow, so its air time is 1/gamma of the track's, and the stretch of
// track flown over is 1/gamma as long for the driver.
void Game::track_jump(const Car& p) {
    ui::JumpCard &f = flight_, &j = hud.jump;
    double c = world->cfg->c, g = rel::gamma(std::min(std::abs(p.speed), 0.99999 * c), c);
    if (p.air) {
        if (!airborne_) {
            airborne_ = true;
            f = {};
            jump_last_ = p.pos;
        }
        double step = std::hypot(p.pos.x - jump_last_.x, p.pos.z - jump_last_.z);
        jump_last_ = p.pos;
        f.track_len += step;
        f.own_len += step / g;
        f.tau = p.airtime.first;
        f.t = p.airtime.second;
        if (!f.past_peak && p.vy <= 0.0) {
            f.past_peak = true;
            f.peak = std::max(0.0, p.pos.y - world->track->height(p.pos.x, p.pos.z));
        }
        if (f.tau > 0.12) {  // a real jump, not a bump in the road: it replaces the last card
            j = f;
            j.show = j.live = true;
            j.alpha = 1.0;
            return;
        }
    } else if (airborne_) {  // touchdown: a jump long enough to report (see last_air) leaves a summary
        airborne_ = false;
        bool shown = j.live;
        j.live = false;
        if (p.last_air && p.tau - (*p.last_air)[2] < 0.2) {
            j = f;
            j.tau = (*p.last_air)[0];
            j.t = (*p.last_air)[1];
            landed_at_ = real_time_;
        } else if (shown) {
            landed_at_ = -1e9;
        }
    }
    double age = real_time_ - landed_at_;
    j.show = age < JUMP_TIME;
    j.alpha = std::clamp((JUMP_TIME - age) / 0.6, 0.0, 1.0);
}

}  // namespace ls
