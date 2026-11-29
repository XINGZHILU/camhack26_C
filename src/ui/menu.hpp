// Home screen (title, driver name, game modes and settings, drawn beside a live AI race) and
// the Esc pause menu.  Mouse, keyboard and controller (PadNav) driven.
#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/draw.hpp"

namespace ls {
struct RaceView;
}

namespace ls::ui {

inline constexpr double C_CHOICES[] = {100.0, 70.0, 50.0, 150.0};
inline constexpr int LAP_CHOICES[] = {2, 3, 1};

enum class ButtonStyle { Primary, Secondary, Outline, Tile };

struct Button {
    std::string text;
    double x = 0, y = 0, w = 0.32, h = 0.06;  // centre and size, UI units
    ButtonStyle style = ButtonStyle::Secondary;
    std::function<void()> on_click;
    bool enabled = true, hover = false, focus = false;
    std::string caption;  // Tile: the small label above the value (`text`)
    bool contains(double px, double py) const { return enabled && std::abs(px - x) <= w / 2 && std::abs(py - y) <= h / 2; }
    void draw(Draw& d) const;
};

struct InputField {
    std::string text;
    double x = 0, y = 0, w = 0.32, h = 0.045;
    size_t limit = 64;
    bool active = false;
    bool contains(double px, double py) const { return std::abs(px - x) <= w / 2 && std::abs(py - y) <= h / 2; }
};

// Controller focus over a column of buttons: D-pad / left stick up and down, A presses.
class PadNav {
public:
    void set(std::vector<Button*> buttons);
    bool input(const std::string& key);

private:
    std::vector<Button*> buttons_;
    int i_ = -1;
    void show(int i);
};

// Shared mouse handling for a set of buttons.
struct Widgets {
    std::vector<Button*> buttons;
    void mouse_move(double x, double y);
    bool click(double x, double y);
};

using StartFn = std::function<std::optional<std::string>(const std::string& mode, const std::string& driver,
                                                         const std::string& address, double c, int laps, int cup)>;

class HomeScreen {
public:
    HomeScreen(StartFn on_start, const std::string& name, const std::string& address, double c, int laps, int cup = 0);
    bool enabled = true;
    std::function<void(int)> cup_changed;  // fired when the cup button cycles, for the demo background
    int cup() const { return cup_; }
    void draw(Draw& d, double time);
    void input(const std::string& key);
    void mouse_move(double x, double y) { widgets_.mouse_move(x, y); }
    void click(double x, double y);
    void text_input(const std::string& s);
    bool typing() const { return name_.active || address_.active; }

private:
    StartFn on_start_;
    double c_;
    int laps_, cup_;
    InputField name_, address_;
    Button modes_[4], c_button_, lap_button_, cup_button_;
    std::string tips_[4], status_;
    PadNav nav_;
    Widgets widgets_;
    void labels();
    void start(const std::string& mode);
};

// What the pause screen shows about the race; filled in by the game each frame while paused.
struct PauseInfo {
    std::string track, lap, position, time;
    bool stats = false;  // lap / position / time are meaningful (racing or counting down)
    std::string room;    // room code to show (hosting an online race), else ""
};

class PauseMenu {
public:
    PauseMenu(std::function<void()> on_resume, std::function<void()> on_home, std::function<void()> on_quit);
    bool enabled = false;
    PauseInfo info;
    // home: offer going back to the home screen; race: paused in a race (else on the home screen).
    void show(bool home, bool online, bool race);
    void draw(Draw& d);
    void input(const std::string& key);
    void mouse_move(double x, double y) { widgets_.mouse_move(x, y); }
    void click(double x, double y) { widgets_.click(x, y); }

private:
    std::function<void()> on_resume_;
    std::string title_, note_;
    bool race_ = true;
    Button resume_, quit_, home_;
    PadNav nav_;
    Widgets widgets_;
};

// End-of-race leaderboard (results, youngest-driver bonus, cup / season points, what comes next),
// drawn over the dimmed race in the style of the pause screen.
void draw_results(Draw& d, const RaceView& v);

}  // namespace ls::ui
