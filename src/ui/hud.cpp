#include "ui/hud.hpp"

#include <algorithm>
#include <sstream>

#include "ui/icons.hpp"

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
    contracted = g >= CONTRACTION_SHOW || (contracted && g > CONTRACTION_HIDE);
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

static std::vector<std::string> wrap(const std::string& s, size_t width) {
    std::vector<std::string> out;
    std::istringstream in(s);
    std::string word, line;
    while (in >> word) {
        if (!line.empty() && line.size() + 1 + word.size() > width) {
            out.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

// Top right: position and lap, race clocks, the item slot with running power-ups, shards.
void Hud::draw_status(Draw& d) const {
    const RaceStatus& s = status;
    const double r = d.right() - 0.02;
    double y = 0.455;  // top of the next widget
    if (s.show) {
        std::string pos = s.position ? strf("P%d", *s.position) : "P-", of = strf("/%d", s.count);
        std::string lap = s.finished ? "FINISHED" : strf("LAP %d/%d", s.lap, s.laps);
        std::string track_t = strf("%.1f s", s.t), own_t = strf("%.1f s", s.tau);
        auto [pw, ph] = d.text_size(pos, 2.6, Font::BoldItalic);
        auto [ow, oh] = d.text_size(of, 1.2, Font::Bold);
        auto [lw, lh] = d.text_size(lap, 0.95, Font::Bold);
        auto [tw, th] = d.text_size(track_t, 0.7);
        double mw = d.text_size(own_t, 0.7).first;
        double w = std::max({pw + ow + 0.01, lw + 0.035, tw + mw + 0.075}) + 0.025;
        double h = ph + lh + th + 0.03;
        card(d, r - w, y - h, r + 0.008, y, ACCENT);
        double top = y - 0.006;
        d.text(pos, r - ow - 0.006, top, 2.6, 0.5, 0.5, WHITE, Font::BoldItalic);
        d.text(of, r - 0.002, top - 0.897 * ph - 0.103 * oh, 1.2, 0.5, -0.5, LIGHT_GRAY, Font::Bold);  // on the same baseline
        double ly = top - ph - 0.002 - lh / 2;
        d.text(lap, r - 0.002, ly, 0.95, 0.5, 0, s.finished ? GOLD : WHITE, Font::Bold);
        flag_icon(d, r - 0.002 - lw - 0.016, ly, 0.022);
        double cy = ly - lh / 2 - 0.007 - th / 2, x = r - 0.002;  // race time on both clocks, right to left
        d.text(own_t, x, cy, 0.7, 0.5, 0, GOLD);
        clock_icon(d, x - mw - 0.011, cy, 0.008, GOLD, s.tau / 60.0);
        x -= mw + 0.04;
        d.text(track_t, x, cy, 0.7, 0.5, 0, ACCENT);
        clock_icon(d, x - tw - 0.011, cy, 0.008, ACCENT, s.t / 60.0);
        y -= h + 0.012;
    }
    if (!s.show && s.item.empty()) return;
    const double b = 0.07, sx = r - b / 2, sy = y - b / 2;  // item slot
    d.rect(sx - b / 2, sy - b / 2, sx + b / 2, sy + b / 2, BLACK66);
    outline(d, {{sx - b / 2, sy - b / 2}, {sx + b / 2, sy - b / 2}, {sx + b / 2, sy + b / 2}, {sx - b / 2, sy + b / 2}}, 1.5,
            s.item.empty() ? fade(DIM, 0.5) : GOLD);
    if (s.item.empty()) {
        d.text("ITEM", sx, sy, 0.6, 0, 0, DIM);
    } else {
        item_icon(d, s.item, sx, sy + 0.007, 0.048);
        std::string name = s.item;
        std::transform(name.begin(), name.end(), name.begin(), ::toupper);
        d.text(name, sx, sy - b / 2 + 0.009, 0.45, 0, 0, LIGHT_GRAY);
        double kw = keycap_width(d, s.item_key, 0.6);
        keycap(d, s.item_key, sx - kw / 2, sy - b / 2 - 0.013, 0.6, rgb(0.85, 0.85, 0.9), rgb(0.05, 0.05, 0.08));
    }
    double ex = r - b - 0.01;  // running power-ups, right to left
    auto running = [&](const std::string& item, double left, double total, const std::string& what) {
        const double e = 0.06, cx = ex - e / 2, y0 = sy - b / 2;
        d.rect(cx - e / 2, y0, cx + e / 2, sy + b / 2, BLACK66);
        d.text(what, cx, sy + b / 2 - 0.009, 0.5, 0, 0, LIGHT_GRAY);
        item_icon(d, item, cx, sy + 0.004, 0.036);
        double x0 = cx - e / 2 + 0.005, x1 = cx + e / 2 - 0.005;
        d.rect(x0, y0 + 0.016, x1, y0 + 0.022, rgb(1, 1, 1, 0.15));
        d.rect(x0, y0 + 0.016, x0 + (x1 - x0) * std::clamp(left / total, 0.0, 1.0), y0 + 0.022, GOLD);
        d.text(strf("%.1fs", left), cx, y0 + 0.008, 0.55, 0, 0, WHITE);
        ex -= e + 0.008;
    };
    if (s.rocket > 0) running("rocket", s.rocket, s.rocket_time, "0.999c");
    if (s.armour > 0) running("armour", s.armour, s.armour_time, strf("x%g mass", s.armour_factor));
    y -= b + 0.03;
    if (s.show && s.max_shards > 0) {  // rapidity shards: each raises the limiter
        const double step = 0.02, sh = y - 0.012;
        std::string lim = strf("limit %.4fc", s.limiter);
        auto [tw, th] = d.text_size(lim, 0.55);
        double w = s.max_shards * step + tw + 0.02;
        d.rect(r - w, sh - 0.014, r + 0.004, sh + 0.014, BLACK66);
        for (int i = 0; i < s.max_shards; ++i)
            shard_icon(d, r - 0.008 - (s.max_shards - 1 - i) * step, sh, 0.02, i < s.shards);
        d.text(lim, r - s.max_shards * step - 0.006, sh, 0.55, 0.5, 0, ACCENT);
        y -= 0.036;
    }
    if (!s.item_tip.empty()) {  // what a new power-up does
        auto colon = s.item_tip.find(": ");
        std::vector<std::string> lines{s.item_tip.substr(0, colon)};
        for (auto& l : wrap(colon == std::string::npos ? "" : s.item_tip.substr(colon + 2), 38)) lines.push_back(l);
        std::string text;
        for (size_t i = 0; i < lines.size(); ++i) text += (i ? "\n" : "") + lines[i];
        auto [tw, th] = d.text_size(text, 0.6);
        card(d, r - tw - 0.022, y - th - 0.014, r + 0.004, y, GOLD);
        d.text(text, r - 0.004, y - 0.007, 0.6, 0.5, 0.5, WHITE);
    }
}

// Top centre: air time on both clocks (time dilation), then after the apex the height and the
// jump's length in both frames (length contraction).
void Hud::draw_jump(Draw& d) const {
    const JumpCard& j = jump;
    if (!j.show || j.alpha <= 0.0) return;
    const double a = j.alpha, w = 0.56, x0 = -w / 2, x1 = w / 2, top = 0.475, row = 0.03;
    double h = (j.past_peak ? 6 : 3) * row + (j.past_peak ? 0.02 : 0.014);
    card(d, x0, top - h, x1, top, ACCENT, a);
    double y = top - 0.007 - row / 2, ix = x0 + 0.026;
    jump_icon(d, ix, y, 0.03, fade(ACCENT, a));
    d.text(j.live ? "AIRBORNE" : "AIR TIME", x0 + 0.05, y, 0.95, -0.5, 0, fade(WHITE, a), Font::Bold);
    d.text(strf("time dilation x%.2f", j.t / std::max(j.tau, 1e-6)), x1 - 0.012, y, 0.8, 0.5, 0, fade(GOLD, a));
    const double bx0 = x0 + 0.115, bx1 = x1 - 0.09;
    auto bar = [&](double y, const char* label, double frac, Col col, const std::string& value) {
        d.text(label, x0 + 0.05, y, 0.7, -0.5, 0, fade(LIGHT_GRAY, a));
        d.rect(bx0, y - 0.006, bx1, y + 0.006, fade(rgb(1, 1, 1, 0.12), a));
        d.rect(bx0, y - 0.006, bx0 + (bx1 - bx0) * std::clamp(frac, 0.0, 1.0), y + 0.006, fade(col, a));
        d.text(value, x1 - 0.012, y, 0.75, 0.5, 0, fade(WHITE, a));
    };
    double t_ref = std::max(j.t, 2.5);  // both clocks fill their bars at their own rates
    y -= row;
    clock_icon(d, ix, y, 0.011, fade(GOLD, a), j.tau);
    bar(y, "you", j.tau / t_ref, GOLD, strf("%.2f s", j.tau));
    y -= row;
    clock_icon(d, ix, y, 0.011, fade(ACCENT, a), j.t);
    bar(y, "track", j.t / t_ref, ACCENT, strf("%.2f s", j.t));
    if (!j.past_peak) return;
    y -= row / 2 + 0.003;
    d.rect(x0 + 0.015, y - 0.001, x1 - 0.015, y + 0.001, fade(rgb(1, 1, 1, 0.2), a));
    y -= row / 2 + 0.003;
    d.tri({ix, y + 0.009}, {ix - 0.009, y - 0.007}, {ix + 0.009, y - 0.007}, fade(WHITE, a));  // apex
    d.text(strf("PEAK %.1f m", j.peak), x0 + 0.05, y, 0.85, -0.5, 0, fade(WHITE, a), Font::Bold);
    d.text(strf("length contraction x%.2f", j.own_len / std::max(j.track_len, 1e-6)), x1 - 0.012, y, 0.8, 0.5, 0, fade(ACCENT, a));
    auto measure = [&](double y, double len, Col col) {  // |<->| ruler, shrunk for the driver
        double px = 2.0;
        d.line({{ix - len / 2, y}, {ix + len / 2, y}}, px, col);
        d.line({{ix - len / 2, y - 0.007}, {ix - len / 2, y + 0.007}}, px, col);
        d.line({{ix + len / 2, y - 0.007}, {ix + len / 2, y + 0.007}}, px, col);
    };
    double l_ref = std::max(j.track_len, 100.0);
    y -= row;
    measure(y, 0.032, fade(ACCENT, a));
    bar(y, "track", j.track_len / l_ref, ACCENT, strf("%.0f m", j.track_len));
    y -= row;
    measure(y, 0.032 * j.own_len / std::max(j.track_len, 1e-6), fade(GOLD, a));
    bar(y, "you", j.own_len / l_ref, GOLD, strf("%.0f m", j.own_len));
}

// Under the dials while gamma is high: the car at rest length and contracted, with numbers.
void Hud::draw_contraction(Draw& d) const {
    if (!contracted) return;
    const double k = 1.0 / gamma, x0 = d.left() + 0.015, x1 = x0 + 0.44, top = 0.21;
    bool drawn = contraction_note.empty();
    Col acc = drawn ? ACCENT : DIM;
    card(d, x0, top - 0.12, x1, top, acc);
    double y = top - 0.016;
    d.text("LENGTH CONTRACTION", x0 + 0.015, y, 0.8, -0.5, 0, acc, Font::Bold);
    d.text(drawn ? strf("gamma %.2f", gamma) : contraction_note, x1 - 0.012, y, 0.65, 0.5, 0, drawn ? LIGHT_GRAY : DIM);
    y -= 0.038;
    const double L = 0.17, wid = 0.03, cx = x0 + 0.02 + L / 2, nose = cx + L / 2;
    car_icon(d, cx, y, L, wid, fade(WHITE, 0.5), true);  // rest length
    car_icon(d, nose - L * k / 2, y, L * k, wid, car_colour);
    for (double dy : {-0.008, 0.0, 0.008}) {  // speed lines in the space it no longer fills
        double rear = nose - L * k - 0.008;
        if (rear - 0.035 > cx - L / 2) d.line({{rear - 0.035, y + dy}, {rear, y + dy}}, 1.5, fade(WHITE, 0.35));
    }
    d.text(strf("x%.2f", k), nose + 0.018, y, 1.5, -0.5, 0, WHITE, Font::Bold);
    d.text(strf("%.0f%% shorter", 100.0 * (1.0 - k)), x1 - 0.012, y, 0.62, 0.5, 0, LIGHT_GRAY);
    y -= 0.035;
    d.text(strf("100 m of track ahead = %.0f m for you", 100.0 * k), x0 + 0.015, y, 0.62, -0.5, 0, LIGHT_GRAY);
    y -= 0.018;
    d.text(strf("your %.1f m car = %.1f m to the track", CAR_LENGTH, CAR_LENGTH * k), x0 + 0.015, y, 0.62, -0.5, 0,
           LIGHT_GRAY);
}

// Bottom left: one chip per view toggle, lit when on, faded when it has no effect in this view.
double Hud::draw_toggles(Draw& d) const {
    const double h = 0.03, x0 = d.left() + 0.015, scale = 0.62;
    double y = -0.5 + 0.015 + h / 2, top = y;
    for (auto row = toggles.rbegin(); row != toggles.rend(); ++row, y += h + 0.006) {
        double x = x0;
        for (const Toggle& t : *row) {
            double a = t.na ? 0.4 : 1.0;
            auto [lw, lh] = d.text_size(t.label, scale);
            double kw = d.text_size(t.key, scale).first + 0.6 * lh, w = kw + lw + 0.018;
            d.rect(x, y - h / 2, x + w, y + h / 2, fade(BLACK66, a));
            keycap(d, t.key, x + 0.004, y, scale, fade(t.on ? ACCENT : rgb(0.35, 0.35, 0.4), a), fade(rgb(0.03, 0.05, 0.08), a));
            double lx = x + 0.004 + kw + 0.006;
            d.text(t.label, lx, y, scale, -0.5, 0, fade(t.on ? WHITE : DIM, a));
            if (!t.on) d.rect(lx, y - 0.0012, lx + lw, y + 0.0012, fade(DIM, a));  // struck through
            x += w + 0.006;
        }
        top = y + h / 2;
    }
    return top;
}

// What the icons mean (shown with the help text).
double Hud::draw_icon_key(Draw& d, double y) const {
    const double h = 0.034, cy = y + h / 2, scale = 0.6;
    const std::pair<int, const char*> items[] = {{0, "crash ahead in s"}, {1, "closer than it appears"},
                                                 {2, "faded: no effect in this view"}, {3, "your clock"}, {4, "track clock"}};
    double w = 0.012;
    for (auto& [_, text] : items) w += 0.03 + d.text_size(text, scale).first + 0.014;
    double x = d.left() + 0.015;
    d.rect(x, y, x + w, y + h, BLACK66);
    x += 0.012;
    for (auto& [icon, text] : items) {
        double ix = x + 0.012;
        if (icon == 0) warning_icon(d, ix, cy, 0.022, rgb(1.0, 0.5, 0.15));
        if (icon == 1) chevrons(d, ix, cy + 0.008, 0.02, 2, 0.0, rgb(1.0, 0.5, 0.15));
        if (icon == 2) d.rect(ix - 0.01, cy - 0.008, ix + 0.01, cy + 0.008, fade(ACCENT, 0.4));
        if (icon == 3) clock_icon(d, ix, cy, 0.009, GOLD, 0.1);
        if (icon == 4) clock_icon(d, ix, cy, 0.009, ACCENT, 0.3);
        d.text(text, x + 0.03, cy, scale, -0.5, 0, LIGHT_GRAY);
        x += 0.03 + d.text_size(text, scale).first + 0.014;
    }
    return y + h;
}

void Hud::draw(Draw& d) const {
    if (!visible) return;
    double left = d.left(), right = d.right();
    if (testing) {
        legend.draw(d, left + 0.015, -0.5 + 0.015);
        physics.draw(d, left + 0.015, 0.5 - 0.015);
        race.draw(d, right - 0.015, 0.5 - 0.015);
        speed_bar(d, beta, speed_text);
    } else {
        double r = 0.1, y = 0.5 - 0.02 - 1.15 * r, x = left + 0.025 + 1.15 * r;
        earth.draw(d, x, y, r);
        car.draw(d, x + 2.4 * r, y, r);
        draw_contraction(d);
        draw_status(d);
        draw_jump(d);
        y = draw_toggles(d) + 0.008;  // bottom left, stacked upwards: toggles, help, icon key, notes
        auto stack = [&](const Panel& p) {
            if (p.text.empty()) return;
            p.draw(d, left + 0.025, y + 0.01);
            y += d.text_size(p.text, p.scale).second + 0.028;
        };
        stack(help);
        if (icon_key) y = draw_icon_key(d, y) + 0.008;
        stack(rank);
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
