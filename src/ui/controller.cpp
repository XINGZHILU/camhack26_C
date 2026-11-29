#include "ui/controller.hpp"

#include <algorithm>
#include <cmath>

namespace ls::ui {

static const char* const BUTTON_NAMES[] = {"a", "b", "x", "y", "back", "guide", "start", "l3", "r3", "lb", "rb",
                                           "up", "down", "left", "right"};
static const SDL_GameControllerButton BUTTONS[] = {
    SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_LEFTSHOULDER,
    SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
    SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT};
static constexpr int NBUTTONS = 15;

double deadzone(double v, double dz) {
    if (std::abs(v) < dz) return 0.0;
    return (std::abs(v) - dz) / (1.0 - dz) * (v > 0 ? 1.0 : -1.0);
}

std::pair<double, double> drive(const std::set<std::string>& held, double left_x, double lt, double rt) {
    double steer = deadzone(left_x) + double(held.count("right")) - double(held.count("left"));
    return {std::clamp(steer, -1.0, 1.0), std::clamp(rt - lt, -1.0, 1.0)};
}

std::optional<std::string> nav_dir(double left_y) {
    if (left_y < -NAV) return "up";
    if (left_y > NAV) return "down";
    return std::nullopt;
}

std::vector<std::string> events(const std::set<std::string>& prev_held, const std::set<std::string>& held,
                                const std::optional<std::string>& prev_nav, const std::optional<std::string>& nav,
                                const std::set<std::string>& tapped) {
    std::vector<std::string> keys;
    for (const char* b : BUTTON_NAMES)
        if ((held.count(b) && !prev_held.count(b)) || tapped.count(b)) keys.push_back(std::string("pad ") + b);
    if (nav && nav != prev_nav) keys.push_back("pad nav " + *nav);
    return keys;
}

Pads::Pads() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    ok_ = SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) == 0;
}

Pads::~Pads() {
    for (auto& [id, gc] : pads_) SDL_GameControllerClose(gc);
    if (ok_) SDL_QuitSubSystem(SDL_INIT_GAMECONTROLLER);
}

std::string Pads::kind() const {
    for (auto& [id, gc] : pads_) {
        SDL_GameControllerType t = SDL_GameControllerGetType(gc);
        if (t == SDL_CONTROLLER_TYPE_PS3 || t == SDL_CONTROLLER_TYPE_PS4 || t == SDL_CONTROLLER_TYPE_PS5) return "playstation";
        if (t == SDL_CONTROLLER_TYPE_XBOX360 || t == SDL_CONTROLLER_TYPE_XBOXONE) return "xbox";
    }
    return "other";
}

void Pads::handle_event(const SDL_Event& ev) {
    if (!ok_) return;
    if (ev.type == SDL_CONTROLLERDEVICEADDED && SDL_IsGameController(ev.cdevice.which)) {
        if (SDL_GameController* gc = SDL_GameControllerOpen(ev.cdevice.which))
            pads_[SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(gc))] = gc;
    } else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) {
        auto it = pads_.find(ev.cdevice.which);
        if (it != pads_.end()) {
            SDL_GameControllerClose(it->second);
            pads_.erase(it);
        }
    } else if (ev.type == SDL_CONTROLLERBUTTONDOWN) {
        for (int i = 0; i < NBUTTONS; ++i)
            if (ev.cbutton.button == BUTTONS[i]) tapped_.insert(BUTTON_NAMES[i]);  // quick taps at low fps
    }
}

std::vector<std::string> Pads::poll() {
    if (!ok_) return {};
    std::set<std::string> held;
    double lx = 0, ly = 0, lt = 0, rt = 0;
    for (auto& [id, gc] : pads_) {
        for (int i = 0; i < NBUTTONS; ++i)
            if (SDL_GameControllerGetButton(gc, BUTTONS[i])) held.insert(BUTTON_NAMES[i]);
        auto axis = [gc](SDL_GameControllerAxis a) { return SDL_GameControllerGetAxis(gc, a) / 32767.0; };
        double x = axis(SDL_CONTROLLER_AXIS_LEFTX), y = axis(SDL_CONTROLLER_AXIS_LEFTY);
        if (std::abs(x) > std::abs(lx)) lx = x;
        if (std::abs(y) > std::abs(ly)) ly = y;
        lt = std::max(lt, axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT));
        rt = std::max(rt, axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));
    }
    auto nav = nav_dir(ly);
    auto keys = events(held_, held, nav_, nav, tapped_);
    held_ = std::move(held);
    nav_ = nav;
    tapped_.clear();
    std::tie(steer, throttle) = drive(held_, lx, lt, rt);
    return keys;
}

void Pads::rumble(double strength, int ms) {
    auto level = Uint16(0xFFFF * std::clamp(strength, 0.0, 1.0));
    for (auto& [id, gc] : pads_) SDL_GameControllerRumble(gc, level, level, Uint32(ms));
}

}  // namespace ls::ui
