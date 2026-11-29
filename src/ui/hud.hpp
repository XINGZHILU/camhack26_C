// Heads-up display: two speedometer dials (Earth frame and car frame), the position / item /
// shard widgets, jump and length-contraction cards, minimap, effect toggles and the centre
// banner.  Testing mode keeps the original layout instead: physics panel, race panel top
// right, the text legend and the rapidity speed bar.
#pragma once

#include <cmath>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ui/draw.hpp"
#include "world/sim.hpp"

namespace ls::ui {

inline const double PHI_MAX = std::atanh(0.999);  // right end of the speed bar
inline constexpr double PROPER_MAX = 25.0;         // right end of the car-frame dial, in c
inline constexpr double CAR_LENGTH = 4.9;          // rest length of a car, in track units (metres)
inline constexpr double CONTRACTION_SHOW = 2.0, CONTRACTION_HIDE = 1.85;  // gamma thresholds of the card

// Race widgets top right (normal mode).
struct RaceStatus {
    bool show = false;              // entered and counting down / racing
    std::optional<int> position;
    int count = 0, lap = 0, laps = 0;
    bool finished = false;
    double t = 0, tau = 0;          // race time on the track's / the driver's clock
    std::string item, item_key = "SPACE", item_tip;  // held power-up, its button, text after a pickup
    double rocket = 0, armour = 0;  // proper seconds left
    double rocket_time = 1.5, armour_time = 6, armour_factor = 8;
    int shards = 0, max_shards = 8;
    double limiter = 0.99;          // top speed / c
};

// Air time while jumping, then a summary for a while after touchdown.
struct JumpCard {
    bool show = false, live = false, past_peak = false;
    double tau = 0, t = 0;              // air time on the driver's / the track's clock
    double peak = 0;                    // height above the track at the apex
    double track_len = 0, own_len = 0;  // distance flown in the track frame / the driver's frame
    double alpha = 1;
};

struct Toggle {
    std::string key, label;
    bool on, na;  // na: no effect in this view
};

// Monospace text with a dark backing that always fits the text.
struct Panel {
    double ox, oy, scale;
    std::string text;
    void draw(Draw& d, double x, double y) const;
};

struct MapCar {
    double x, z, heading;
    Colour colour;
    bool me;
};

class MiniMap {
public:
    explicit MiniMap(bool backdrop) : backdrop(backdrop) {}
    void set_track(const Track& track);
    void update(std::vector<MapCar> cars) { cars_ = std::move(cars); }
    void draw(Draw& d) const;
    double size = 0.3;
    bool backdrop;

private:
    double cx_ = 0, cz_ = 0, k_ = 1;
    std::vector<P2d> line_;
    std::vector<std::vector<P2d>> branches_;
    P2d start_{0, 0};
    std::vector<MapCar> cars_;
    P2d map(double x, double z) const { return {(x - cx_) * k_, (z - cz_) * k_}; }
};

class Dial {
public:
    static constexpr double SWEEP = 135.0;
    Dial(std::string title, std::vector<std::pair<double, std::string>> ticks, std::function<double(double)> frac)
        : title(std::move(title)), ticks(std::move(ticks)), frac(std::move(frac)) {}
    void draw(Draw& d, double x, double y, double r) const;
    std::string title, value_text;
    std::vector<std::pair<double, std::string>> ticks;
    std::function<double(double)> frac;
    double value = 0.0;
};

class Hud {
public:
    explicit Hud(bool testing);
    bool testing, visible = true;
    Panel physics{-0.5, 0.5, 0.7}, race{0.5, 0.5, 0.7}, rank{-0.5, -0.5, 1.0}, legend{-0.5, -0.5, 0.62},
        small_banner{0, 0.5, 1.0};
    std::string big_banner;
    MiniMap minimap;
    Dial earth, car;
    double beta = 0.0, gamma = 1.0;
    std::string speed_text;
    RaceStatus status;
    JumpCard jump;
    std::vector<std::vector<Toggle>> toggles;
    Panel help{-0.5, -0.5, 0.62, ""};
    bool icon_key = false;          // explain the icons above the help text
    bool contracted = false;        // gamma high enough for the length-contraction card
    std::string contraction_note;   // why contraction isn't drawn in this view ("" = it is)
    Col car_colour = rgb(0.9, 0.2, 0.1);
    void set_speed(double beta, double gamma, bool relativistic, bool text);
    void banner(const std::string& big, const std::string& small) {
        big_banner = big;
        small_banner.text = small;
    }
    void draw(Draw& d) const;

private:
    void draw_status(Draw& d) const;
    void draw_jump(Draw& d) const;
    void draw_contraction(Draw& d) const;
    double draw_toggles(Draw& d) const;           // returns the top edge
    double draw_icon_key(Draw& d, double y) const;  // bottom edge at y; returns the top edge
};

std::string rank_text(const RaceView& view);
std::string race_text(const RaceView& view);

}  // namespace ls::ui
