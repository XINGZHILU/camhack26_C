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

static std::string join(const std::vector<std::string>& lines) {
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) out += (i ? "\n" : "") + lines[i];
    return out;
}

static std::string strip(std::string s) {
    s.erase(0, s.find_first_not_of(" \n"));
    s.erase(s.find_last_not_of(" \n") + 1);
    return s;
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
    } else {  // testing mode shows power-ups in the physics panel
        auto lines = item_lines();
        lines.push_back(ui::rank_text(view));
        hud.rank.text = strip(join(lines));
    }
    auto [big, small] = session->banner();
    // The leaderboard has its own screen (ui::draw_results) instead of the banner's text box.
    results_.reset();
    if (!demo && view.state == RESULTS) {
        results_ = view;
        small.clear();
    }
    hud.banner(big, small);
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
            strf("[R] %s   [V] %s   [C] camera %s person", fx.relativistic ? "RELATIVISTIC" : "CLASSICAL (Galilean)",
                 fx.optical ? "OPTICAL (what the camera sees)" : "MEASURED (rest-frame snapshot)", first_person ? "1st" : "3rd"));
        legend.push_back(
            strf("[1] contraction %s [2] simultaneity %s%s[3] aberration %s%s[4] Doppler %s%s[5] beaming %s%s  * = no effect in this view",
                 on(fx.contraction), on(fx.simultaneity), na(!fx.optical), on(fx.aberration), na(fx.optical), on(fx.doppler),
                 na(fx.optical), on(fx.beaming), na(fx.optical)));
    }
    if (show_help && !demo) {
        legend.push_back(session->help);
        if (pads.connected()) {
            auto it = PAD_HELP.find(pads.kind());
            const auto& h = (it != PAD_HELP.end() ? it : PAD_HELP.find("xbox"))->second;
            legend.push_back(strf("pad: %s gas  %s brake  stick steer  %s item  %s back on track  %s camera  %s change c  "
                                  "D-pad up/down R/V  %s help  %s menu",
                                  h[7], h[8], h[0], h[2], h[3], h[4], h[5], h[6]));
        }
    }
    hud.legend.text = join(legend);
}

}  // namespace ls
