#include "ui/icons.hpp"

#include <algorithm>
#include <cmath>

namespace ls::ui {

Col fade(Col c, double a) { return {c.r, c.g, c.b, float(c.a * std::clamp(a, 0.0, 1.0))}; }

void outline(Draw& d, std::vector<P2d> pts, double px, Col col) {
    if (pts.empty()) return;
    pts.push_back(pts[0]);
    d.line(pts, px, col);
}

void ring(Draw& d, double x, double y, double r, double px, Col col, double from, double to) {
    int n = std::max(6, int(std::ceil(48 * std::abs(to - from))));
    std::vector<P2d> pts;
    for (int i = 0; i <= n; ++i) {
        double a = 2 * M_PI * (from + (to - from) * i / n);
        pts.push_back({x + r * std::sin(a), y + r * std::cos(a)});
    }
    d.line(pts, px, col);
}

void card(Draw& d, double x0, double y0, double x1, double y1, Col accent, double a) {
    d.rect(x0, y0, x1, y1, fade(BLACK66, a));
    d.rect(x0, y0, x0 + 0.004, y1, fade(accent, a));
}

double keycap_width(const Draw& d, const std::string& key, double scale) {
    auto [tw, th] = d.text_size(key, scale);
    return tw + 0.6 * th;
}

double keycap(Draw& d, const std::string& key, double x, double y, double scale, Col bg, Col fg) {
    double th = d.text_size(key, scale).second, w = keycap_width(d, key, scale), h = 1.3 * th;
    d.rect(x, y - h / 2, x + w, y + h / 2, bg);
    d.rect(x, y - h / 2, x + w, y - h / 2 + 0.15 * th, fade(BLACK66, bg.a));  // shaded lower edge
    d.text(key, x + w / 2, y, scale, 0, 0, fg);
    return w;
}

void warning_icon(Draw& d, double x, double y, double s, Col fill, double a) {
    double gy = y - s / 6;  // centroid: the border is the same triangle, scaled about it
    auto triangle = [&](double k, Col c) {
        d.tri({x, gy + 2 * s / 3 * k}, {x - 0.577 * s * k, gy - s / 3 * k}, {x + 0.577 * s * k, gy - s / 3 * k}, c);
    };
    triangle(1.22, fade(rgb(0.05, 0.02, 0.02), 0.85 * a));
    triangle(1.0, fade(fill, a));
    Col ink = fade(rgb(0.08, 0.03, 0.02), a);
    d.rect(x - 0.055 * s, y - 0.12 * s, x + 0.055 * s, y + 0.22 * s, ink);
    d.rect(x - 0.055 * s, y - 0.33 * s, x + 0.055 * s, y - 0.22 * s, ink);
}

void chevrons(Draw& d, double x, double y, double w, int n, double phase, Col col) {
    double h = 0.42 * w, t = 0.16 * w, gap = 0.36 * w;
    for (int i = 0; i < n; ++i) {
        double top = y - i * gap, tip = top - h;
        Col c = fade(col, 0.3 + 0.35 * (1.0 + std::cos(2 * M_PI * (phase - double(i) / n))));
        d.poly({{x - w / 2, top}, {x, tip}, {x, tip + t}, {x - w / 2, top + t}}, c);
        d.poly({{x + w / 2, top}, {x + w / 2, top + t}, {x, tip + t}, {x, tip}}, c);
    }
}

void rocket_icon(Draw& d, double x, double y, double s, double a) {
    const double ca = std::cos(M_PI / 4), sa = std::sin(M_PI / 4);
    auto at = [&](double u, double v) { return P2d{x + s * (u * ca + v * sa), y + s * (-u * sa + v * ca)}; };  // nose up-right
    Col red = fade(rgb(0.92, 0.25, 0.2), a);
    d.poly({at(-0.09, -0.25), at(0.09, -0.25), at(0, -0.52)}, fade(rgb(1.0, 0.55, 0.15), a));  // flame
    d.poly({at(-0.05, -0.25), at(0.05, -0.25), at(0, -0.4)}, fade(rgb(1.0, 0.92, 0.5), a));
    d.poly({at(-0.12, 0.0), at(-0.12, -0.24), at(-0.28, -0.3)}, red);  // fins
    d.poly({at(0.12, 0.0), at(0.28, -0.3), at(0.12, -0.24)}, red);
    d.poly({at(-0.12, -0.24), at(0.12, -0.24), at(0.12, 0.2), at(-0.12, 0.2)}, fade(rgb(0.92, 0.92, 0.96), a));
    d.poly({at(-0.12, 0.2), at(0.12, 0.2), at(0, 0.47)}, red);  // nose
    auto [wx, wy] = at(0, 0.05);
    d.circle(wx, wy, 0.065 * s, fade(rgb(0.2, 0.5, 0.85), a), 12);
}

void photon_icon(Draw& d, double x, double y, double s, double a) {
    Col col = fade(rgb(1.0, 0.95, 0.55), a);
    d.circle(x, y, 0.45 * s, fade(rgb(1.0, 0.9, 0.4), 0.15 * a), 20);
    std::vector<P2d> wave;
    for (int i = 0; i <= 28; ++i) {  // a wave packet heading right
        double u = i / 28.0;
        wave.push_back({x + s * (-0.45 + 0.7 * u), y + s * 0.17 * std::sin(4 * M_PI * u) * std::sin(M_PI * u)});
    }
    d.line(wave, std::max(1.5, 0.07 * s * d.height), col);
    d.tri({x + 0.25 * s, y + 0.14 * s}, {x + 0.25 * s, y - 0.14 * s}, {x + 0.47 * s, y}, col);
}

void shield_icon(Draw& d, double x, double y, double s, double a) {
    auto at = [&](double u, double v) { return P2d{x + s * u, y + s * v}; };
    d.poly({at(-0.36, 0.4), at(0.36, 0.4), at(0.36, 0.02), at(0, -0.46), at(-0.36, 0.02)}, fade(rgb(1.0, 0.8, 0.32), a));
    d.poly({at(-0.24, 0.29), at(0.24, 0.29), at(0.24, 0.02), at(0, -0.31), at(-0.24, 0.02)}, fade(rgb(0.72, 0.48, 0.12), a));
    d.poly({at(-0.24, 0.29), at(0, 0.29), at(0, -0.31), at(-0.24, 0.02)}, fade(rgb(0.85, 0.62, 0.2), a));  // lit half
}

void item_icon(Draw& d, const std::string& item, double x, double y, double s, double a) {
    if (item == "rocket") rocket_icon(d, x, y, s, a);
    else if (item == "photon") photon_icon(d, x, y, s, a);
    else if (item == "armour") shield_icon(d, x, y, s, a);
}

void flag_icon(Draw& d, double x, double y, double s, double a) {
    d.rect(x - 0.42 * s, y - 0.5 * s, x - 0.35 * s, y + 0.5 * s, fade(LIGHT_GRAY, a));
    double cw = 0.2 * s, ch = 0.16 * s, x0 = x - 0.35 * s, y1 = y + 0.5 * s;
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 3; ++j)
            d.rect(x0 + i * cw, y1 - (j + 1) * ch, x0 + (i + 1) * cw, y1 - j * ch,
                   fade((i + j) % 2 ? rgb(0.08, 0.08, 0.1) : WHITE, a));
}

void shard_icon(Draw& d, double x, double y, double s, bool filled, double a) {
    std::vector<P2d> gem{{x, y + 0.5 * s}, {x + 0.34 * s, y}, {x, y - 0.5 * s}, {x - 0.34 * s, y}};
    if (!filled) {
        outline(d, gem, 1.5, fade(DIM, 0.6 * a));
        return;
    }
    d.poly(gem, fade(rgb(0.3, 0.75, 0.95), a));
    d.tri(gem[0], gem[3], {x, y}, fade(rgb(0.8, 1.0, 1.0), a));  // lit facet
}

void clock_icon(Draw& d, double x, double y, double r, Col col, double hand) {
    d.circle(x, y, r, fade(BLACK90, col.a), 20);
    ring(d, x, y, 0.9 * r, std::max(1.2, 0.16 * r * d.height), col);
    d.rotated_quad(x, y, 0.16 * r, 0.75 * r, 0, -0.5, 360.0 * hand, col);
    d.rotated_quad(x, y, 0.2 * r, 0.45 * r, 0, -0.5, 30.0 * hand, col);
}

void jump_icon(Draw& d, double x, double y, double s, Col col) {
    double px = std::max(1.5, 0.06 * s * d.height), g = y - 0.38 * s;
    d.line({{x - 0.5 * s, g}, {x + 0.5 * s, g}}, px, fade(col, 0.6 * col.a));
    P2d p0{x - 0.18 * s, y - 0.14 * s}, c{x + 0.08 * s, y + 0.75 * s}, p2{x + 0.46 * s, g};
    d.tri({x - 0.48 * s, g}, {p0.first, g}, p0, col);  // ramp
    auto at = [&](double u) {
        double k0 = (1 - u) * (1 - u), k1 = 2 * u * (1 - u), k2 = u * u;
        return P2d{k0 * p0.first + k1 * c.first + k2 * p2.first, k0 * p0.second + k1 * c.second + k2 * p2.second};
    };
    for (int i = 0; i < 12; i += 2) d.line({at(i / 12.0), at((i + 1) / 12.0)}, px, col);  // dashed flight path
    double apex = (p0.second - c.second) / (p0.second - 2 * c.second + p2.second);
    auto [ax, ay] = at(apex);
    d.circle(ax, ay, 0.08 * s, col, 10);
}

void car_icon(Draw& d, double x, double y, double len, double wid, Col col, bool ghost) {
    double l = len / 2, w = wid / 2;
    std::vector<P2d> hull{{x - l, y - w}, {x + 0.55 * l, y - w}, {x + l, y - 0.45 * w},
                          {x + l, y + 0.45 * w}, {x + 0.55 * l, y + w}, {x - l, y + w}};
    if (ghost) {
        outline(d, hull, 1.5, col);
        return;
    }
    Col dark = rgb(col.r * 0.3, col.g * 0.3, col.b * 0.3, col.a);
    for (double sx : {-0.55, 0.5})
        for (double sy : {-1.0, 1.0})
            d.rect(x + (sx - 0.17) * l, y + sy * w - 0.2 * w, x + (sx + 0.17) * l, y + sy * w + 0.2 * w,
                   rgb(0.1, 0.1, 0.12, col.a));
    d.poly(hull, col);
    d.rect(x - 0.45 * l, y - 0.62 * w, x + 0.15 * l, y + 0.62 * w, dark);  // cabin
    d.rect(x - l, y - 1.12 * w, x - 0.82 * l, y + 1.12 * w, dark);        // rear wing
}

void threat_marker(Draw& d, double x, double y, double t_hit, bool looks_far, double time) {
    double urgency = std::clamp(1.0 - t_hit / 1.2, 0.0, 1.0);
    double s = 0.05 * (0.85 + 0.3 * urgency) * (1.0 + 0.12 * urgency * std::sin(18.0 * time));
    Col fill = rgb(1.0, 0.75 - 0.5 * urgency, 0.15);
    warning_icon(d, x, y, s, fill);
    std::string t = strf("%.1fs", t_hit);
    auto [tw, th] = d.text_size(t, 0.8, Font::Bold);
    double ty = y - s / 2 - 0.008 - th / 2;
    d.quad(x, ty, tw + 0.01, th + 0.004, BLACK66);
    d.text(t, x, ty, 0.8, 0, 0, WHITE, Font::Bold);
    if (looks_far) chevrons(d, x, ty - th / 2 - 0.008, 0.032, 3, std::fmod(1.6 * time, 1.0), fill);
}

}  // namespace ls::ui

