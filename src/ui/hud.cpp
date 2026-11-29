#include "ui/hud.hpp"

#include <algorithm>

namespace ls::ui {

void Panel::draw(Draw& d, double x, double y) const {
    if (text.empty()) return;
    auto [w, h] = d.text_size(text, scale);
    const double pad = 0.02;
    double cx = x - ox * w, cy = y - oy * h;  // centre of the text block
    d.quad(cx, cy, w + pad, h + pad, BLACK66);
    d.text(text, x, y, scale, ox, oy, WHITE);
}

void MiniMap::set_track(const Track& track) {
    auto [x0, x1, z0, z1] = track.bbox;
    for (const Branch& b : track.branches) {
        x0 = std::min(x0, b.path->bbox[0]);
        x1 = std::max(x1, b.path->bbox[1]);
        z0 = std::min(z0, b.path->bbox[2]);
        z1 = std::max(z1, b.path->bbox[3]);
    }
    k_ = size / std::max(x1 - x0, z1 - z0);
    cx_ = (x0 + x1) / 2;
    cz_ = (z0 + z1) / 2;
    line_.clear();
    for (int i = 0; i <= 240; ++i) {
        Vec3 p = track.point(i * track.length / 240);
        line_.push_back(map(p.x, p.z));
    }
    branches_.clear();
    for (const Branch& b : track.branches) {
        branches_.emplace_back();
        int n = std::max(8, int(b.len / 8.0));
        for (int i = 0; i <= n; ++i) {
            Vec3 p = b.path->point(i * b.len / n);
            branches_.back().push_back(map(p.x, p.z));
        }
    }
    Vec3 s = track.point(0.0);
    start_ = map(s.x, s.z);
}

static void arrow(Draw& d, double x, double y, double scale, double heading, Col col) {
    double ca = std::cos(heading), sa = std::sin(heading);
    auto at = [&](double ax, double ay) {  // turned clockwise by the heading (0 = +z = up)
        return P2d{x + scale * (ax * ca + ay * sa), y + scale * (-ax * sa + ay * ca)};
    };
    d.tri(at(0, 1), at(-0.6, -0.7), at(0, -0.35), col);
    d.tri(at(0, 1), at(0, -0.35), at(0.6, -0.7), col);
}

void MiniMap::draw(Draw& d) const {
    double rx = d.right() - 0.03 - size / 2, ry = -0.5 + 0.17 + size / 2;
    if (backdrop) d.quad(rx, ry, size * 1.12, size * 1.12, BLACK66);
    std::vector<P2d> pts;
    for (auto [x, y] : line_) pts.push_back({rx + x, ry + y});
    d.line(pts, 3.0, rgb(0.85, 0.85, 0.9));
    for (const auto& line : branches_) {
        pts.clear();
        for (auto [x, y] : line) pts.push_back({rx + x, ry + y});
        d.line(pts, 2.5, rgb(0.7, 0.75, 0.85));
    }
    d.quad(rx + start_.first, ry + start_.second, 0.012, 0.012, WHITE);
    for (const MapCar& c : cars_) {
        if (c.me) continue;
        auto [x, y] = map(c.x, c.z);
        d.circle(rx + x, ry + y, 0.007, rgb(c.colour[0], c.colour[1], c.colour[2]), 16);
    }
    for (const MapCar& c : cars_) {
        if (!c.me) continue;
        auto [x, y] = map(c.x, c.z);
        arrow(d, rx + x, ry + y - 0.003, 0.03, c.heading, WHITE);
        arrow(d, rx + x, ry + y, 0.022, c.heading, rgb(c.colour[0], c.colour[1], c.colour[2]));
    }
}

static P2d dial_at(double f, double r) {
    double a = (-Dial::SWEEP + 2 * Dial::SWEEP * f) * M_PI / 180.0;  // clockwise from straight up
    return {r * std::sin(a), r * std::cos(a)};
}

static Col ramp(double f) { return rgb(0.2 + 0.8 * f, 0.8 - 0.5 * f, 1.0 - 0.8 * f); }

void Dial::draw(Draw& d, double x, double y, double r) const {
    d.circle(x, y, r * 1.15, BLACK90, 48);
    const int n = 60;
    std::vector<P2d> arc;
    std::vector<Col> cols;
    for (int i = 0; i <= n; ++i) {
        auto [ax, ay] = dial_at(double(i) / n, r);
        arc.push_back({x + ax, y + ay});
        cols.push_back(ramp(double(i) / n));
    }
    d.line(arc, 4.0, cols);
    for (auto& [v, label] : ticks) {
        double f = frac(v);
        auto [x0, y0] = dial_at(f, r * 0.86);
        auto [x1, y1] = dial_at(f, r);
        d.line({{x + x0, y + y0}, {x + x1, y + y1}}, 2.0, WHITE);
        auto [lx, ly] = dial_at(f, r * 0.7);
        d.text(label, x + lx, y + ly, 0.5, 0, 0, WHITE);
    }
    double f = std::clamp(frac(value), 0.0, 1.0);
    d.rotated_quad(x, y, 0.006, r * 0.95, 0, -0.5, -SWEEP + 2 * SWEEP * f, rgb(1.0, 0.35, 0.2));
    d.circle(x, y, 0.008, LIGHT_GRAY, 16);
    Panel{0, 0.5, 0.55, title}.draw(d, x, y - r * 1.2);
    d.text(value_text, x, y - r * 0.85, 0.85, 0, 0, WHITE, Font::Bold);
}

static std::string g_label(double b) {
    std::string s = strf("%gc", b);
    if (s.rfind("0.", 0) == 0) s = s.substr(1);
    return s;
}

Hud::Hud(bool testing)
    : testing(testing),
      minimap(testing),
      earth("EARTH FRAME  v = dx/dt",
            {{0, "0"}, {0.25, g_label(0.25)}, {0.5, g_label(0.5)}, {0.75, g_label(0.75)}, {1, "c"}},
            [](double b) { return b; }),
      car("CAR FRAME  u = dx/dtau",
          {{0, "0"}, {0.5, "0.5c"}, {1, "1c"}, {2, "2c"}, {5, "5c"}, {10, "10c"}, {20, "20c"}},
          [](double u) { return std::asinh(u) / std::asinh(PROPER_MAX); }) {}

void Hud::set_speed(double b, double g, bool relativistic, bool text) {
    beta = b;
    gamma = g;
    double u = relativistic ? b * g : b;
    earth.value = b;
    car.value = u;
    if (text) {
        speed_text = strf("%.4f c    gamma %.3f", b, g);
        earth.value_text = strf("%.3f c", b);
        car.value_text = strf("%.3f c", u);
    }
}

static void speed_bar(Draw& d, double beta, const std::string& label) {
    const double w = 0.62, y = -0.36;
    d.quad(0, y, w + 0.03, 0.075, BLACK66);
    double frac = std::min(std::atanh(std::min(beta, 0.99999)) / PHI_MAX, 1.0);
    d.rect(-w / 2, y - 0.012 - 0.011, -w / 2 + std::max(0.001, w * frac), y - 0.012 + 0.011, ramp(frac));
    for (double b : {0.5, 0.9, 0.99, 0.999}) {
        double x = -w / 2 + w * std::atanh(b) / PHI_MAX;
        d.quad(x, y - 0.012, 0.002, 0.03, WHITE);
        d.text(strf("%gc", b), x, y - 0.03, 0.55, b > 0.99 ? 0.5 : 0.0, 0.5, WHITE);
    }
    d.text(label, 0, y + 0.018, 0.85, 0, 0, WHITE, Font::Bold);
}

void Hud::draw(Draw& d) const {
    if (!visible) return;
    double left = d.left(), right = d.right();
    legend.draw(d, left + 0.015, -0.5 + 0.015);
    if (testing) {
        physics.draw(d, left + 0.015, 0.5 - 0.015);
        race.draw(d, right - 0.015, 0.5 - 0.015);
        speed_bar(d, beta, speed_text);
    } else {
        double r = 0.1, y = 0.5 - 0.02 - 1.15 * r, x = left + 0.025 + 1.15 * r;
        earth.draw(d, x, y, r);
        car.draw(d, x + 2.4 * r, y, r);
        double above = -0.5 + 0.015 + d.text_size(legend.text, legend.scale).second + 0.02;  // just above the legend
        rank.draw(d, left + 0.015, above);
    }
    small_banner.draw(d, 0, 0.06);
    d.text(big_banner, 0, 0.16, 5.0, 0, 0, WHITE, Font::BoldItalic);
    minimap.draw(d);
}

std::string rank_text(const RaceView& v) {
    std::vector<std::string> lines;
    if (v.note && !v.note->empty()) lines.push_back(*v.note);
    if (v.entered && (v.state == COUNTDOWN || v.state == RACING)) {
        std::string pos = v.position ? strf("%d/%d", *v.position, v.count) : "-";
        std::string lap = v.finished ? "FINISHED" : strf("LAP %d/%d", v.lap, v.laps);
        lines.push_back("POSITION " + pos + "   " + lap);
    }
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) out += (i ? "\n" : "") + lines[i];
    return out;
}

std::string race_text(const RaceView& v) {
    std::vector<std::string> lines;
    std::string name = v.level ? v.level->name : "";
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    lines.push_back(strf("%s  (level %d/3)", name.c_str(), v.level ? v.level->index + 1 : 1));
    if (v.note && !v.note->empty()) lines.push_back(*v.note);
    if (v.entered && (v.state == COUNTDOWN || v.state == RACING)) {
        std::string pos = v.position ? strf("%d/%d", *v.position, v.count) : "-";
        std::string lap = v.finished ? "FINISHED" : strf("LAP %d/%d", v.lap, v.laps);
        lines.push_back(lap + "    POSITION " + pos);
        lines.push_back(strf("race time  t %6.1f s   tau %6.1f s", v.t, v.tau));
    }
    if (v.last_lap) lines.push_back(strf("last lap   t %6.1f s   tau %6.1f s", v.last_lap->second, v.last_lap->first));
    if (!v.standings.empty()) {
        lines.push_back("");
        for (size_t i = 0; i < v.standings.size() && i < 8; ++i)
            lines.push_back(strf("%s %zu. %s", v.standings[i].you ? ">" : " ", i + 1, v.standings[i].name.c_str()));
    }
    if (v.network) {
        lines.push_back("");
        lines.push_back(*v.network);
    }
    std::string out;
    for (size_t i = 0; i < lines.size(); ++i) out += (i ? "\n" : "") + lines[i];
    return out;
}

}  // namespace ls::ui
