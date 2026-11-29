#include "circuits/circuits.hpp"
#include "ui/menu.hpp"
#include "world/sim.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace ls::ui {

// ------------------------------------------------------------------ layout and style
// Menus are laid out in the mockups' 1440 x 810 design pixels; the UI is always 16:9, so the
// design maps exactly onto it.  S: a length, X / Y: a point (from the left / top edge).
static constexpr double DW = 1440.0, DH = 810.0;
static double S(double px) { return px / DH; }
static double X(double px) { return px / DH - DW / DH / 2; }
static double Y(double py) { return 0.5 - py / DH; }
static double XP(double percent) { return X(percent / 100.0 * DW); }

static Col hex(unsigned v, double a = 1.0) {
    return rgb(((v >> 16) & 255) / 255.0, ((v >> 8) & 255) / 255.0, (v & 255) / 255.0, a);
}
static const Col INK = hex(0x0E0F12), PANEL = hex(0x1B1E25), FIELD = hex(0x23262E), GREY = hex(0x2B2F38),
                 GREY_HI = hex(0x383D48), BORDER = hex(0x4A4F5C), TEXT = hex(0xF2F3F5), MUTED = hex(0xA3A8B4),
                 PLACEHOLDER = hex(0x8A8F9C), ORANGE = hex(0xFF5A1F), ORANGE_HI = hex(0xFF7A45), WARN = hex(0xFF8A57);

static constexpr double COL_LEFT = 868, COL_RIGHT = 1368, COL_W = 500;  // the right-hand column
static constexpr double GP_W = 240;                                     // GRAND PRIX, then the cup button

// A box with its left side slanted like the mockups' clip-path: polygon(s 0, 100% 0, 100%-s 100%, 0 100%).
static void slant(Draw& d, double x0, double top, double x1, double bottom, double s, Col c) {
    d.poly({{x0 + s, top}, {x1, top}, {x1 - s, bottom}, {x0, bottom}}, c);
}

static void outline(Draw& d, double x0, double top, double x1, double bottom, double t, Col c) {
    d.rect(x0, top - t, x1, top, c);
    d.rect(x0, bottom, x1, bottom + t, c);
    d.rect(x0, bottom, x0 + t, top, c);
    d.rect(x1 - t, bottom, x1, top, c);
}

// The full-height diagonal band from (top_l..top_r) at the top to (bot_l..bot_r) at the bottom, in % of width.
static void band(Draw& d, double top_l, double top_r, double bot_r, double bot_l, Col c) {
    d.poly({{XP(top_l), 0.5}, {XP(top_r), 0.5}, {XP(bot_r), -0.5}, {XP(bot_l), -0.5}}, c);
}

// Small caption above a big value (stat tiles and setting tiles); `top` is the tile's top edge.
static void tile_text(Draw& d, double x0, double top, const std::string& caption, const std::string& value,
                      double value_px, double pad_x) {
    d.label(caption, x0 + S(pad_x), top - S(12 + 8.5), Font::Medium, S(14), MUTED, -0.5, 0.12);
    d.label(value, x0 + S(pad_x), top - S(12 + 17 + 6 + 15.5), Font::Bold, S(value_px), TEXT, -0.5);
}

// Lucide's "repeat" icon (two arrows chasing each other), 20 design px, centred on (cx, cy).
static void swap_icon(Draw& d, double cx, double cy, Col c) {
    auto p = [&](double u, double v) { return P2d{cx + S((u - 12) * 20 / 24), cy - S((v - 12) * 20 / 24)}; };
    double t = S(2.0 * 20 / 24) * d.height;
    d.line({p(17, 2), p(21, 6), p(17, 10)}, t, c);
    d.line({p(3, 11), p(3, 10), p(4.2, 7.2), p(7, 6), p(21, 6)}, t, c);
    d.line({p(7, 22), p(3, 18), p(7, 14)}, t, c);
    d.line({p(21, 13), p(21, 14), p(19.8, 16.8), p(17, 18), p(3, 18)}, t, c);
}

// "ROOM CODE  K7QD" chip in the top right corner; returns its centre and size for hit testing.
static InputField chip(Draw& d, const std::string& caption, const std::string& value, Col value_col) {
    double wl = d.measure(caption, Font::Medium, S(14), 0.12), wv = d.measure(value, Font::Bold, S(24), 0.18);
    double w = S(24 + 24 + 14) + wl + wv, x1 = X(DW - 72), x0 = x1 - w, top = Y(28), bottom = Y(28 + 49);
    slant(d, x0, top, x1, bottom, S(12), PANEL);
    double cy = (top + bottom) / 2;
    d.label(caption, x0 + S(24), cy, Font::Medium, S(14), MUTED, -0.5, 0.12);
    d.label(value, x0 + S(24 + 14) + wl, cy, Font::Bold, S(24), value_col, -0.5, 0.18);
    InputField box;
    box.x = (x0 + x1) / 2;
    box.y = cy;
    box.w = w;
    box.h = top - bottom;
    return box;
}

// Places a button at design-pixel rect (left, top, width, height).
static void place(Button& b, double left, double top, double w, double h) {
    b.x = X(left + w / 2);
    b.y = Y(top + h / 2);
    b.w = S(w);
    b.h = S(h);
}

// Greedy word wrap of one paragraph to `max_w` UI units.
static std::vector<std::string> wrap(const Draw& d, const std::string& s, Font f, double size, double max_w) {
    std::vector<std::string> lines;
    std::string line, word;
    auto flush_word = [&] {
        if (word.empty()) return;
        std::string next = line.empty() ? word : line + " " + word;
        if (!line.empty() && d.measure(next, f, size) > max_w) {
            lines.push_back(line);
            line = word;
        } else {
            line = next;
        }
        word.clear();
    };
    for (char ch : s) {
        if (ch == ' ')
            flush_word();
        else
            word += ch;
    }
    flush_word();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// Like wrap, but as narrow as possible for the same number of lines (no lone last word).
static std::vector<std::string> wrap_balanced(const Draw& d, const std::string& s, Font f, double size, double max_w) {
    auto best = wrap(d, s, f, size, max_w);
    for (double w = max_w * 0.98; w > max_w * 0.4; w *= 0.98) {
        auto lines = wrap(d, s, f, size, w);
        if (lines.size() != best.size()) break;
        best = std::move(lines);
    }
    return best;
}

// ------------------------------------------------------------------ widgets
void Button::draw(Draw& d) const {
    if (!enabled) return;
    double x0 = x - w / 2, x1 = x + w / 2, top = y + h / 2, bottom = y - h / 2;
    bool hi = hover || focus;
    switch (style) {
        case ButtonStyle::Primary:
            slant(d, x0, top, x1, bottom, S(16), hi ? ORANGE_HI : ORANGE);
            d.label(text, x, y, Font::Bold, S(22), INK, 0, 0.1);
            break;
        case ButtonStyle::Secondary:
            slant(d, x0, top, x1, bottom, S(16), hi ? GREY_HI : GREY);
            d.label(text, x, y, Font::Bold, S(20), TEXT, 0, 0.1);
            break;
        case ButtonStyle::Outline:
            if (hi) d.rect(x0, bottom, x1, top, hex(0xF2F3F5, 0.06));
            outline(d, x0, top, x1, bottom, S(2), hi ? MUTED : BORDER);
            d.label(text, x, y, Font::Bold, S(20), TEXT, 0, 0.1);
            break;
        case ButtonStyle::Tile:
            slant(d, x0, top, x1, bottom, S(12), hi ? FIELD : PANEL);
            tile_text(d, x0, top, caption, text, 26, 22);
            swap_icon(d, x1 - S(22 + 10), top - S(12 + 17 + 6 + 15.5), MUTED);
            break;
    }
}

void PadNav::set(std::vector<Button*> buttons) {
    show(-1);
    buttons_ = std::move(buttons);
}

void PadNav::show(int i) {
    for (size_t k = 0; k < buttons_.size(); ++k) buttons_[k]->focus = int(k) == i;
    i_ = i;
}

bool PadNav::input(const std::string& key) {
    int step = key == "pad up" || key == "pad nav up" ? -1 : key == "pad down" || key == "pad nav down" ? 1 : 0;
    std::vector<int> live;
    for (size_t k = 0; k < buttons_.size(); ++k)
        if (buttons_[k]->enabled) live.push_back(int(k));
    if (live.empty()) return false;
    auto at = std::find(live.begin(), live.end(), i_);
    if (step || (key == "pad a" && at == live.end())) {
        if (at == live.end())
            show(live[0]);
        else
            show(live[(size_t(at - live.begin()) + live.size() + step) % live.size()]);
        return true;
    }
    if (key == "pad a") {
        if (buttons_[i_]->on_click) buttons_[i_]->on_click();
        return true;
    }
    return false;
}

void Widgets::mouse_move(double x, double y) {
    for (Button* b : buttons) b->hover = b->contains(x, y);
}

bool Widgets::click(double x, double y) {
    for (Button* b : buttons)
        if (b->contains(x, y) && b->on_click) {
            b->on_click();
            return true;
        }
    return false;
}

// ------------------------------------------------------------------ home screen
HomeScreen::HomeScreen(StartFn on_start, const std::string& name, const std::string& address, double c, int laps,
                       int cup)
    : on_start_(std::move(on_start)), cup_(std::clamp(cup, 0, int(circuits::cups().size()) - 1)) {
    c_ = std::find(std::begin(C_CHOICES), std::end(C_CHOICES), c) != std::end(C_CHOICES) ? c : C_CHOICES[0];
    laps_ = std::find(std::begin(LAP_CHOICES), std::end(LAP_CHOICES), laps) != std::end(LAP_CHOICES) ? laps : LAP_CHOICES[0];
    name_.text = name.substr(0, 16);
    name_.limit = 16;
    address_.text = address;
    address_.limit = 64;
    const char* modes[4][3] = {{"GRAND PRIX", "gp", "3 races, one per level, points + youngest-driver bonus"},
                               {"QUICK RACE", "quick", "vs 3 AI drivers"},
                               {"HOST ONLINE RACE", "host", "start a server here; friends enter your room code"},
                               {"JOIN ONLINE RACE", "join", "joins the room code (or IP) in the top right"}};
    for (int i = 0; i < 4; ++i) {
        std::string mode = modes[i][1];
        modes_[i].text = modes[i][0];
        modes_[i].style = i == 0 ? ButtonStyle::Primary : ButtonStyle::Secondary;
        modes_[i].on_click = [this, mode] { start(mode); };
        tips_[i] = modes[i][2];
    }
    lap_button_.style = c_button_.style = ButtonStyle::Tile;
    lap_button_.caption = "LAPS PER RACE";
    c_button_.caption = "SPEED OF LIGHT";
    lap_button_.on_click = [this] {
        size_t i = size_t(std::find(std::begin(LAP_CHOICES), std::end(LAP_CHOICES), laps_) - std::begin(LAP_CHOICES));
        laps_ = LAP_CHOICES[(i + 1) % std::size(LAP_CHOICES)];
        labels();
    };
    c_button_.on_click = [this] {
        size_t i = size_t(std::find(std::begin(C_CHOICES), std::end(C_CHOICES), c_) - std::begin(C_CHOICES));
        c_ = C_CHOICES[(i + 1) % std::size(C_CHOICES)];
        labels();
    };
    cup_button_.on_click = [this] {
        cup_ = (cup_ + 1) % int(circuits::cups().size());
        labels();
        if (cup_changed) cup_changed(cup_);
    };
    widgets_.buttons = {&modes_[0], &cup_button_, &modes_[1], &modes_[2], &modes_[3], &lap_button_, &c_button_};
    nav_.set(widgets_.buttons);
    labels();
}

void HomeScreen::labels() {
    c_button_.text = strf("%g u/s", c_);
    lap_button_.text = strf("%d", laps_);
    const circuits::Cup& cup = circuits::cups()[size_t(cup_)];
    cup_button_.text = cup.name;
    tips_[0] = "";
    for (int i : cup.levels) tips_[0] += (tips_[0].empty() ? "" : ", ") + circuits::levels()[size_t(i)].name;
}

void HomeScreen::start(const std::string& mode) {
    status_ = mode == "host" || mode == "join" ? "connecting..." : "";
    std::string driver = name_.text;
    driver.erase(0, driver.find_first_not_of(' '));
    driver.erase(driver.find_last_not_of(' ') + 1);
    std::string address = address_.text;
    address.erase(0, address.find_first_not_of(' '));
    address.erase(address.find_last_not_of(' ') + 1);
    auto err = on_start_(mode, driver.empty() ? "Driver" : driver, address, c_, laps_, cup_);
    status_ = err.value_or("");
}

void HomeScreen::input(const std::string& key) {
    InputField* f = name_.active ? &name_ : address_.active ? &address_ : nullptr;
    if (f) {
        if (key == "backspace" && !f->text.empty()) f->text.pop_back();
        if (key == "enter" || key == "tab") f->active = false;
        return;
    }
    nav_.input(key);
}

void HomeScreen::click(double x, double y) {
    name_.active = name_.contains(x, y);
    address_.active = address_.contains(x, y);
    if (!typing()) widgets_.click(x, y);
}

void HomeScreen::text_input(const std::string& s) {
    InputField* f = name_.active ? &name_ : address_.active ? &address_ : nullptr;
    if (!f) return;
    for (char ch : s)
        if (ch >= 32 && ch < 127 && f->text.size() < f->limit) f->text += ch;
}

void HomeScreen::draw(Draw& d, double time) {
    if (!enabled) return;
    bool caret = std::fmod(time, 1.0) < 0.5;

    // The live race shows through on the left; the menu sits on a dark panel cut by the slash.
    band(d, 58, 100, 100, 42, INK);
    band(d, 58, 61, 45, 42, ORANGE);
    band(d, 62, 62.6, 46.6, 46, hex(0xF2F3F5, 0.85));

    // Room code / server address, editable in place.
    const std::string& addr = address_.text;
    bool ip = addr.find('.') != std::string::npos;
    std::string shown = addr.empty() && !address_.active ? "----" : addr + (address_.active && caret ? "_" : "");
    InputField box = chip(d, ip ? "SERVER" : "ROOM CODE", shown, address_.active || !addr.empty() ? ORANGE : PLACEHOLDER);
    address_.x = box.x;
    address_.y = box.y;
    address_.w = box.w;
    address_.h = box.h;
    if (address_.active) outline(d, box.x - box.w / 2, box.y + box.h / 2, box.x + box.w / 2, box.y - box.h / 2, S(2), BORDER);

    // Right-hand column, top to bottom.
    auto tagline = wrap_balanced(d,"a racing game where the speed of light is only 100 units per second", Font::Body, S(18), S(COL_W));
    double total = 128 + 12 + 22.0 * tagline.size() + 24 + 81 + 24 + (4 * 56 + 3 * 12) + 24 + 78;
    double y = std::max(96.0, (DH - total) / 2);

    d.label("LIGHTSPEED", X(COL_RIGHT), Y(y + 32), Font::BoldItalic, S(68), TEXT, 0.5, -0.01);
    d.label("RACING", X(COL_RIGHT), Y(y + 96), Font::BoldItalic, S(68), TEXT, 0.5, -0.01);
    y += 128 + 12;
    for (const std::string& line : tagline) {
        d.label(line, X(COL_RIGHT), Y(y + 11), Font::Body, S(18), MUTED, 0.5);
        y += 22;
    }
    y += 24;

    d.label("DRIVER NAME", X(COL_LEFT), Y(y + 8.5), Font::Medium, S(14), MUTED, -0.5, 0.12);
    y += 17 + 8;
    name_.x = X(COL_LEFT + COL_W / 2);
    name_.y = Y(y + 28);
    name_.w = S(COL_W);
    name_.h = S(56);
    slant(d, X(COL_LEFT), Y(y), X(COL_RIGHT), Y(y + 56), S(14), name_.active ? GREY : FIELD);
    if (name_.text.empty() && !name_.active)
        d.label("Enter your name", X(COL_LEFT + 28), name_.y, Font::Body, S(18), PLACEHOLDER);
    else
        d.label(name_.text + (name_.active && caret ? "_" : ""), X(COL_LEFT + 28), name_.y, Font::Body, S(18), TEXT);
    y += 56 + 24;

    for (Button& b : modes_) {
        place(b, COL_LEFT, y, &b == &modes_[0] ? GP_W : COL_W, 56);
        b.draw(d);
        if (&b == &modes_[0]) {  // the cup to race, beside GRAND PRIX
            place(cup_button_, COL_LEFT + GP_W + 12, y, COL_W - GP_W - 12, 56);
            cup_button_.draw(d);
        }
        y += 56 + 12;
    }
    y += 24 - 12;

    double tile_w = (COL_W - 12) / 2;
    place(lap_button_, COL_LEFT, y, tile_w, 78);
    place(c_button_, COL_LEFT + tile_w + 12, y, tile_w, 78);
    lap_button_.draw(d);
    c_button_.draw(d);
    y += 78;

    // Connection status / errors, else what the highlighted mode does.
    std::string note = status_;
    Col note_col = WARN;
    if (note.empty())
        for (int i = 0; i < 4; ++i)
            if (modes_[i].hover || modes_[i].focus || (i == 0 && (cup_button_.hover || cup_button_.focus))) {
                note = tips_[i];
                note_col = MUTED;
            }
    d.label(note, X(COL_LEFT), Y(y + 22), Font::Body, S(14), note_col);
}

// ------------------------------------------------------------------ pause menu
PauseMenu::PauseMenu(std::function<void()> on_resume, std::function<void()> on_home, std::function<void()> on_quit)
    : on_resume_(on_resume) {
    resume_.text = "RESUME";
    resume_.style = ButtonStyle::Primary;
    resume_.on_click = std::move(on_resume);
    quit_.text = "QUIT GAME";
    quit_.on_click = std::move(on_quit);
    home_.text = "QUIT TO MAIN MENU";
    home_.style = ButtonStyle::Outline;
    home_.on_click = std::move(on_home);
    widgets_.buttons = {&resume_, &quit_, &home_};
    nav_.set(widgets_.buttons);
}

void PauseMenu::show(bool home, bool online, bool race) {
    race_ = race;
    title_ = race ? "PAUSED" : "QUIT GAME?";
    note_ = online ? "Online race keeps running" : "";
    resume_.text = race ? "RESUME" : "BACK";
    home_.enabled = home;
    nav_.set(widgets_.buttons);
    enabled = true;
}

void PauseMenu::input(const std::string& key) {
    if (key == "pad b")
        on_resume_();
    else
        nav_.input(key);
}

void PauseMenu::draw(Draw& d) {
    if (!enabled) return;
    // Dimmed frozen frame, the dark panel and the slash.
    d.rect(d.left(), -0.5, d.right(), 0.5, hex(0x0E0F12, 0.55));
    band(d, 58, 100, 100, 42, INK);
    band(d, 55, 58, 42, 39, ORANGE);
    band(d, 53.4, 54, 38, 37.4, hex(0xF2F3F5, 0.85));
    if (!info.room.empty()) chip(d, "ROOM CODE", info.room, ORANGE);

    bool track = race_ && !info.track.empty(), stats = race_ && info.stats;
    std::vector<Button*> buttons;
    for (Button* b : widgets_.buttons)
        if (b->enabled) buttons.push_back(b);
    double total = 68 + (track ? 12 + 22 : 0) + (note_.empty() ? 0 : 8 + 20) + (stats ? 32 + 78 : 0) + 32 +
                   56.0 * buttons.size() + 12.0 * (buttons.size() - 1);
    double y = std::max(96.0, (DH - total) / 2);

    d.label(title_, X(COL_RIGHT), Y(y + 34), Font::BoldItalic, S(68), TEXT, 0.5, -0.01);
    y += 68;
    if (track) {
        d.label(info.track, X(COL_RIGHT), Y(y + 12 + 11), Font::Body, S(18), MUTED, 0.5);
        y += 12 + 22;
    }
    if (!note_.empty()) {
        d.label(note_, X(COL_RIGHT), Y(y + 8 + 10), Font::Body, S(15), WARN, 0.5);
        y += 8 + 20;
    }
    if (stats) {
        y += 32;
        double w = (COL_W - 2 * 12) / 3;
        const std::string captions[3] = {"LAP", "POSITION", "RACE TIME"}, values[3] = {info.lap, info.position, info.time};
        for (int i = 0; i < 3; ++i) {
            double x0 = COL_LEFT + i * (w + 12);
            slant(d, X(x0), Y(y), X(x0 + w), Y(y + 78), S(10), PANEL);
            tile_text(d, X(x0), Y(y), captions[i], values[i], i == 2 ? 22 : 26, 18);
        }
        y += 78;
    }
    y += 32;
    for (Button* b : buttons) {
        place(*b, COL_LEFT, y, COL_W, 56);
        b->draw(d);
        y += 56 + 12;
    }
}

// ------------------------------------------------------------------ results / leaderboard
// "3. Ada          12 pts" -> ("3", "Ada", "12 pts"); false if the line is not a points row.
static bool points_row(const std::string& line, std::string& rank, std::string& name, std::string& pts) {
    size_t dot = line.find(". ");
    size_t p = line.rfind(" pts");
    if (dot == std::string::npos || p == std::string::npos || p + 4 != line.size() || dot == 0) return false;
    size_t num = line.find_last_not_of("0123456789-", p - 1);
    if (num == std::string::npos || num <= dot) return false;
    rank = line.substr(0, dot);
    name = line.substr(dot + 2, num + 1 - (dot + 2));
    name.erase(name.find_last_not_of(' ') + 1);
    pts = line.substr(num + 1, p - num - 1) + " pts";
    return !name.empty();
}

static std::string upper(std::string s) {
    for (char& ch : s) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    return s;
}

void draw_results(Draw& d, const RaceView& v) {
    // Same backdrop as the pause screen: the dimmed race, then the dark panel and the slash.
    d.rect(d.left(), -0.5, d.right(), 0.5, hex(0x0E0F12, 0.55));
    band(d, 58, 100, 100, 42, INK);
    band(d, 55, 58, 42, 39, ORANGE);
    band(d, 53.4, 54, 38, 37.4, hex(0xF2F3F5, 0.85));

    size_t n = v.results.size();
    bool compact = n > 5;  // online races can have up to 8 drivers
    double row_h = compact ? 36 : 48, row_gap = compact ? 6 : 8, cup_h = compact ? 20 : 24;
    size_t cup_rows = v.cup.empty() ? 0 : v.cup.size() - 1;
    bool youngest = v.youngest && !v.youngest->empty();
    double total = 68 + 12 + 22 + 24 + 17 + 8 + n * (row_h + row_gap) - (n ? row_gap : 0) + (youngest ? 14 + 20 : 0) +
                   (v.cup.empty() ? 0 : 24 + 17 + 6 + cup_rows * cup_h) + 20 + 17;
    double y = std::max(28.0, (DH - total) / 2);

    d.label("RESULTS", X(COL_RIGHT), Y(y + 34), Font::BoldItalic, S(68), TEXT, 0.5, -0.01);
    y += 68 + 12;
    if (v.level) d.label(v.level->name, X(COL_RIGHT), Y(y + 11), Font::Body, S(18), MUTED, 0.5);
    y += 22 + 24;

    // Columns: position, driver, track clock (t), the driver's own clock (tau).
    double pos_x = COL_LEFT + 30, name_x = COL_LEFT + 58, t_right = COL_RIGHT - 150, tau_right = COL_RIGHT - 26;
    auto caption = [&](const std::string& s, double x, double ox) {
        d.label(s, X(x), Y(y + 8.5), Font::Medium, S(13), MUTED, ox, 0.12);
    };
    caption("DRIVER", name_x, -0.5);
    caption("TRACK CLOCK", t_right, 0.5);
    caption("OWN CLOCK", tau_right, 0.5);
    y += 17 + 8;

    for (size_t i = 0; i < n; ++i) {
        const ResultRow& r = v.results[i];
        bool you = r.name == v.you;
        double top = y, bottom = y + row_h, cy = Y(y + row_h / 2);
        slant(d, X(COL_LEFT), Y(top), X(COL_RIGHT), Y(bottom), S(10), you ? GREY : PANEL);
        if (you)  // orange edge on your own row
            d.poly({{X(COL_LEFT + 10), Y(top)}, {X(COL_LEFT + 15), Y(top)}, {X(COL_LEFT + 5), Y(bottom)}, {X(COL_LEFT), Y(bottom)}},
                   ORANGE);
        d.label(std::to_string(i + 1), X(pos_x), cy, Font::Bold, S(compact ? 20 : 24), you || i == 0 ? ORANGE : TEXT, 0);
        d.label(r.name, X(name_x), cy, Font::Bold, S(compact ? 17 : 20), TEXT);
        if (r.wt) {
            d.label(strf("%.1f s", *r.wt), X(t_right), cy, Font::Bold, S(compact ? 16 : 18), TEXT, 0.5);
            d.label(r.pt ? strf("%.1f s", *r.pt) : "-", X(tau_right), cy, Font::Bold, S(compact ? 16 : 18), TEXT, 0.5);
        } else {
            d.label("DNF", X(t_right), cy, Font::Bold, S(compact ? 16 : 18), MUTED, 0.5, 0.1);
            d.label("-", X(tau_right), cy, Font::Bold, S(compact ? 16 : 18), MUTED, 0.5);
        }
        y += row_h + row_gap;
    }
    if (n) y -= row_gap;

    if (youngest) {
        y += 14;
        d.label(strf("Youngest driver (least proper time): %s  +%d points", v.youngest->c_str(), YOUTH_BONUS), X(COL_LEFT),
                Y(y + 10), Font::Body, S(15), WARN);
        y += 20;
    }

    // Cup / season points: the heading, then one row per driver.
    if (!v.cup.empty()) {
        y += 24;
        bool champion = v.cup[0].find("CHAMPION") != std::string::npos;
        d.label(upper(v.cup[0]), X(COL_LEFT), Y(y + 8.5), Font::Medium, S(14), champion ? ORANGE : MUTED, -0.5, 0.12);
        y += 17 + 6;
        for (size_t i = 1; i < v.cup.size(); ++i) {
            std::string rank, name, pts;
            double cy = Y(y + cup_h / 2);
            if (points_row(v.cup[i], rank, name, pts)) {
                bool you = name == v.you;
                d.label(rank, X(pos_x), cy, Font::Bold, S(16), you ? ORANGE : MUTED, 0);
                d.label(name, X(name_x), cy, Font::Body, S(16), TEXT);
                d.label(pts, X(tau_right), cy, Font::Bold, S(16), you ? ORANGE : TEXT, 0.5);
            } else {
                d.label(v.cup[i], X(name_x), cy, Font::Body, S(16), TEXT);
            }
            y += cup_h;
        }
    }

    y += 20;
    d.label(upper(v.next), X(COL_LEFT), Y(y + 8.5), Font::Medium, S(14), MUTED, -0.5, 0.12);
}

}  // namespace ls::ui
