// Game controllers (Xbox, PlayStation, Switch Pro, ...) through SDL2's game controller API.
// SDL knows the button layout of each pad on every OS and handles hotplug.  Pads::poll()
// returns key names ("pad a", "pad start", ...) and keeps steer/throttle for the driving code.
#pragma once

#include <SDL.h>

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace ls::ui {

inline constexpr double DEADZONE = 0.15;
inline constexpr double NAV = 0.6;  // left stick past this moves menu focus ("pad nav up/down")

double deadzone(double v, double dz = DEADZONE);
// Steer from the left stick or D-pad, throttle = right trigger - left trigger.
std::pair<double, double> drive(const std::set<std::string>& held, double left_x, double lt, double rt);
std::optional<std::string> nav_dir(double left_y);  // SDL's y axis points down
std::vector<std::string> events(const std::set<std::string>& prev_held, const std::set<std::string>& held,
                                const std::optional<std::string>& prev_nav, const std::optional<std::string>& nav,
                                const std::set<std::string>& tapped = {});

// All connected controllers act as one: any of them can drive and press buttons.
class Pads {
public:
    Pads();
    ~Pads();
    bool connected() const { return !pads_.empty(); }
    std::string kind() const;               // "playstation", "xbox" or "other"
    void handle_event(const SDL_Event& ev);  // hotplug and quick taps, from the main event loop
    std::vector<std::string> poll();         // once per frame: key names of new presses
    void rumble(double strength = 1.0, int ms = 150);
    double steer = 0.0, throttle = 0.0;

private:
    bool ok_ = false;
    std::map<SDL_JoystickID, SDL_GameController*> pads_;
    std::set<std::string> held_, tapped_;
    std::optional<std::string> nav_;
};

}  // namespace ls::ui
