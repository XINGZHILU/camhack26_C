#include "circuits/circuits.hpp"
#include "ui/menu.hpp"

#include <algorithm>
#include <cmath>

namespace ls::ui {

static const Col TITLE = rgb(0.55, 0.85, 1.0), PANEL_BG = rgb(0.02, 0.02, 0.06, 0.72);

void Button::draw(Draw& d) const {
    if (!enabled) return;
    double k = focus ? 1.06 : 1.0;
    d.quad(x, y, w * k, h * k, hover || focus ? highlight : colour);
    d.text(text, x, y, 0.9, 0, 0, WHITE);
}

void InputField::draw(Draw& d, bool caret) const {
    d.quad(x, y, w, h, active ? rgb(0.25, 0.25, 0.32, 0.95) : rgb(0.15, 0.15, 0.2, 0.9));
    d.text(text + (active && caret ? "_" : ""), x - w / 2 + 0.01, y, 0.9, -0.5, 0, WHITE);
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

HomeScreen::HomeScreen(StartFn on_start, const std::string& name, const std::string& address, double c, int laps,
                       int cup)
    : on_start_(std::move(on_start)), cup_(std::clamp(cup, 0, int(circuits::cups().size()) - 1)) {
    c_ = std::find(std::begin(C_CHOICES), std::end(C_CHOICES), c) != std::end(C_CHOICES) ? c : C_CHOICES[0];
    laps_ = std::find(std::begin(LAP_CHOICES), std::end(LAP_CHOICES), laps) != std::end(LAP_CHOICES) ? laps : LAP_CHOICES[0];
    name_ = {name.substr(0, 16), 0.06 + 0.16, 0.15, 0.32, 0.045, 16};
    const char* modes[4][3] = {{"GRAND PRIX", "gp", ""},
                                {"QUICK RACE", "quick", "endless races on random levels vs 3 AI drivers"},
                                {"HOST ONLINE RACE", "host", "start a server here; friends enter your room code"},
                                {"JOIN ONLINE RACE", "join", "enter the host's room code (or IP) below"}};
    double y = 0.07;
    for (int i = 0; i < 4; ++i) {
        std::string mode = modes[i][1];
        modes_[i].text = modes[i][0];
        modes_[i].x = -0.14;
        modes_[i].y = y;
        modes_[i].w = 0.36;
        modes_[i].on_click = [this, mode] { start(mode); };
        tips_[i] = modes[i][2];
        y -= 0.075;
    }
    address_ = {address, 0.06 + 0.16, y, 0.32, 0.045, 64};
    y -= 0.08;
    Col grey = rgb(0.2, 0.2, 0.28), grey_hl = rgb(0.3, 0.3, 0.4);
    c_button_ = {"", -0.14, y, 0.36, 0.05, grey, grey_hl, [this] {
                     size_t i = size_t(std::find(std::begin(C_CHOICES), std::end(C_CHOICES), c_) - std::begin(C_CHOICES));
                     c_ = C_CHOICES[(i + 1) % std::size(C_CHOICES)];
                     labels();
                 }};
    lap_button_ = {"", 0.24, y, 0.3, 0.05, grey, grey_hl, [this] {
                       size_t i = size_t(std::find(std::begin(LAP_CHOICES), std::end(LAP_CHOICES), laps_) -
                                         std::begin(LAP_CHOICES));
                       laps_ = LAP_CHOICES[(i + 1) % std::size(LAP_CHOICES)];
                       labels();
                   }};
    cup_button_ = {"", 0.24, modes_[0].y, 0.3, 0.05, grey, grey_hl, [this] {
                       cup_ = (cup_ + 1) % int(circuits::cups().size());
                       labels();
                       if (cup_changed) cup_changed(cup_);
                   }};
    widgets_.buttons = {&modes_[0], &cup_button_, &modes_[1], &modes_[2], &modes_[3], &c_button_, &lap_button_};
    nav_.set(widgets_.buttons);
    labels();
}

void HomeScreen::labels() {
    c_button_.text = strf("speed of light: %g u/s", c_);
    lap_button_.text = strf("laps per race: %d", laps_);
    cup_button_.text = circuits::cups()[size_t(cup_)].name + "  >";
    const circuits::Cup& cup = circuits::cups()[size_t(cup_)];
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
    d.quad(0, 0, 0.95, 0.86, PANEL_BG);
    d.text("LIGHTSPEED RACING", 0, 0.33, 3.0, 0, 0, TITLE);
    d.text("a racing game where the speed of light is only 100 units per second", 0, 0.255, 0.85, 0, 0, WHITE);
    d.text("rapidity adds, clocks disagree, the sky crowds ahead - and light can hit back", 0, 0.22, 0.75, 0, 0,
           rgb(0.7, 0.7, 0.8));
    bool caret = std::fmod(time, 1.0) < 0.5;
    d.text("driver", -0.13, 0.15, 0.8, 0.5, 0, WHITE);
    name_.draw(d, caret);
    for (int i = 0; i < 4; ++i) {
        modes_[i].draw(d);
        if (i > 0) d.text(tips_[i], 0.06, modes_[i].y, 0.6, -0.5, 0, rgb(0.75, 0.75, 0.85));
    }
    cup_button_.draw(d);
    d.text(tips_[0], 0, modes_[0].y + 0.045, 0.55, 0, 0, rgb(0.75, 0.75, 0.85));
    d.text("room / IP", -0.13, address_.y, 0.8, 0.5, 0, WHITE);
    address_.draw(d, caret);
    c_button_.draw(d);
    lap_button_.draw(d);
    d.text(status_, 0, c_button_.y - 0.07, 0.8, 0, 0, rgb(1.0, 0.5, 0.4));
    d.text("Esc / Start: menu (resume, home screen or quit)", 0, -0.39, 0.65, 0, 0, rgb(0.6, 0.6, 0.7));
}

PauseMenu::PauseMenu(std::function<void()> on_resume, std::function<void()> on_home, std::function<void()> on_quit)
    : on_resume_(on_resume) {
    resume_ = {"RESUME", 0, 0.05};
    resume_.on_click = std::move(on_resume);
    home_ = {"HOME SCREEN", 0, -0.03};
    home_.on_click = std::move(on_home);
    quit_ = {"QUIT GAME", 0, -0.11, 0.32, 0.06, rgb(0.45, 0.12, 0.12), rgb(0.8, 0.2, 0.2), std::move(on_quit)};
    widgets_.buttons = {&resume_, &home_, &quit_};
    nav_.set(widgets_.buttons);
}

void PauseMenu::show(bool home, bool online, bool race) {
    title_ = race ? "PAUSED" : "QUIT GAME?";
    note_ = online ? "online race keeps running" : "";
    resume_.text = race ? "RESUME" : "BACK";
    home_.enabled = home;
    quit_.y = home ? -0.11 : -0.03;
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
    d.quad(0, 0, 0.5, 0.52, rgb(0.02, 0.02, 0.06, 0.85));
    d.text(title_, 0, 0.18, 2.2, 0, 0, TITLE);
    d.text(note_, 0, 0.12, 0.65, 0, 0, rgb(1.0, 0.75, 0.4));
    resume_.draw(d);
    home_.draw(d);
    quit_.draw(d);
    d.text("Esc / Start: resume", 0, -0.2, 0.6, 0, 0, rgb(0.6, 0.6, 0.7));
}

}  // namespace ls::ui
