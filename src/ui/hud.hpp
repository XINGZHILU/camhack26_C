// Heads-up display: two speedometer dials (Earth frame and car frame), the rank panel,
// minimap, effect legend and the centre banner.  Testing mode keeps the original layout
// instead: physics panel, race panel top right and the rapidity speed bar.
#pragma once

#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "ui/draw.hpp"
#include "world/sim.hpp"

namespace ls::ui {

inline const double PHI_MAX = std::atanh(0.999);  // right end of the speed bar
inline constexpr double PROPER_MAX = 25.0;         // right end of the car-frame dial, in c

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
    void set_speed(double beta, double gamma, bool relativistic, bool text);
    void banner(const std::string& big, const std::string& small) {
        big_banner = big;
        small_banner.text = small;
    }
    void draw(Draw& d) const;
};

std::string rank_text(const RaceView& view);
std::string race_text(const RaceView& view);

}  // namespace ls::ui
