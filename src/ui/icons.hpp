// Small vector icons for the HUD, built from Draw's solid shapes.  Positions and sizes are in
// UI units; (x, y) is the centre of the icon unless noted otherwise.
#pragma once

#include <string>
#include <vector>

#include "ui/draw.hpp"

namespace ls::ui {

inline const Col ACCENT{0.45f, 0.85f, 1.0f, 1}, GOLD{1.0f, 0.78f, 0.3f, 1}, DIM{0.6f, 0.6f, 0.68f, 1};

Col fade(Col c, double a);                                      // alpha scaled by a
void poly(Draw& d, const std::vector<P2d>& pts, Col col);       // convex polygon
void outline(Draw& d, std::vector<P2d> pts, double px, Col col);  // closed polyline
void ring(Draw& d, double x, double y, double r, double px, Col col, double from = 0.0, double to = 1.0);  // clockwise from 12
// Dark panel with a coloured strip down its left edge.
void card(Draw& d, double x0, double y0, double x1, double y1, Col accent, double a = 1.0);
// Key cap with a label, left edge at x; returns its width.
double keycap(Draw& d, const std::string& key, double x, double y, double scale, Col bg, Col fg);

void warning_icon(Draw& d, double x, double y, double s, Col fill, double a = 1.0);  // s = height
// n stacked "v" chevrons pointing down from y; phase (0..1) runs a highlight down them.
void chevrons(Draw& d, double x, double y, double w, int n, double phase, Col col);
void rocket_icon(Draw& d, double x, double y, double s, double a = 1.0);
void photon_icon(Draw& d, double x, double y, double s, double a = 1.0);
void shield_icon(Draw& d, double x, double y, double s, double a = 1.0);
void item_icon(Draw& d, const std::string& item, double x, double y, double s, double a = 1.0);
void flag_icon(Draw& d, double x, double y, double s, double a = 1.0);
void shard_icon(Draw& d, double x, double y, double s, bool filled, double a = 1.0);
void clock_icon(Draw& d, double x, double y, double r, Col col, double hand);  // hand: fraction of a turn
void jump_icon(Draw& d, double x, double y, double s, Col col);
// Top view of a car with its nose towards +x; ghost: outline only.
void car_icon(Draw& d, double x, double y, double len, double wid, Col col, bool ghost = false);
// Collision warning at an on-screen spot: impact in t_hit seconds; looks_far adds chevrons
// running down towards the car ("closer than it appears").
void threat_marker(Draw& d, double x, double y, double t_hit, bool looks_far, double time);

}  // namespace ls::ui
