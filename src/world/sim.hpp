// Game simulation in the world (track) frame S: cars, obstacles, barriers, boost pads,
// collisions, laps and race rounds.
//
// Single player: one real second is one second of the player's proper time tau, so each
// frame the world clocks advance by dt_world = gamma * d(tau).  Multiplayer: one real second
// is one second of world time for everybody (see net/server).  All bodies are integrated in
// world time with substeps, and every body's own clock advances by dt_world / gamma_body.
//
// Each body keeps a short history of its world line so the renderer can show it at the
// event the player actually sees (past light cone) or calls "now" (S' simultaneity).
// Nothing here depends on the renderer.
#pragma once

#include <array>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "circuits/circuits.hpp"
#include "physics/relativity.hpp"
#include "world/track.hpp"

namespace ls {

struct Config {
    double c = 100.0;              // speed of light, units / s
    double max_beta = 0.99;        // engine limiter (gameplay): top speed as a fraction of c
    double engine_accel = 30.0;    // proper acceleration felt by the driver, units / s^2
    double brake_accel = 70.0;
    double reverse_speed = 15.0;
    double rolling_decel = 2.0;    // proper deceleration on asphalt
    double grass_drag = 1.0;       // extra proper deceleration per unit proper speed off track
    double min_turn_radius = 10.0;
    double max_yaw_rate = 2.5;     // rad per second of proper time
    double crate_friction = 20.0;  // proper deceleration of sliding crates
    double car_mass = 1.0;
    double wall_restitution = 0.3;
    double car_restitution = 0.3;  // crashes are inelastic: the lost energy leaves as a flash
    double crate_restitution = 0.5;
    double tyre_grip = 45.0;       // proper deceleration that scrubs off sideways slip
    double boost_rapidity = 0.3;   // rapidity added by a boost pad
    double rocket_accel = 40.0;    // extra proper acceleration of the Rapidity Rocket ...
    double rocket_time = 1.5;      // ... for this many proper seconds
    double armour_time = 6.0;      // Rest-Mass Armour duration (proper seconds) ...
    double armour_factor = 8.0;    // ... and how much heavier the car gets
    double photon_energy = 1500.0; // Photon Blast energy in the shooter's rest frame
    double gravity = 35.0;         // downward acceleration per second of proper time
    double shard_rapidity = 0.06;  // each rapidity shard raises the limiter by this rapidity
    int max_shards = 8;
    double history_span = 240.0;   // world seconds of world-line history kept for light delay
};

inline constexpr double INF = std::numeric_limits<double>::infinity();
double wrap_angle(double a);
double clampd(double x, double lo, double hi);

struct BodyState {
    Vec3 pos, vel;
    double heading, tau;
};

// Something that moves in S.  State: position, velocity, yaw heading, proper time.
class Body {
public:
    Body(Config* cfg, std::string kind, Vec3 pos, double radius, double mass, double heading = 0.0);
    virtual ~Body() = default;

    Config* cfg;
    std::string kind;
    double radius, mass;
    double restitution = 0.3;
    bool kinematic = false;        // true = infinitely heavy with prescribed motion
    std::pair<Vec3, double> home;
    int gen = 0;                   // bumped on teleport: network clients drop their history
    Vec3 pos, vel;
    double heading = 0.0, tau = 0.0;
    int seg = -1;                  // track segment hint
    std::vector<double> times;
    std::vector<BodyState> states;

    void respawn(double t);
    virtual void teleport(Vec3 p, double h, double t);
    BodyState state() const { return {pos, vel, heading, tau}; }
    virtual void set_velocity(Vec3 v);
    virtual void record(double t);
    virtual BodyState state_at(double t) const;
    virtual BodyState predict(double dt) const;
    virtual void drive(double h, bool on_track) = 0;
    virtual double inertia() const { return mass; }
    virtual bool is_car() const { return false; }
    virtual bool airborne() const { return false; }
};

// What a player's collision report carries (shown on the HUD, sent to network clients).
struct CollisionInfo {
    std::string other;
    bool kinematic = false;
    bool energy = false;           // E0 .. newton_speed below are set
    double E0 = 0, E1 = 0, flash = 0, other_speed = 0, newton_speed = 0;
    Vec3 p0, p1, pflash;
    bool photon = false;           // Photon Blast hit: E_target, doppler, target
    double E_target = 0, doppler = 0;
    bool target = false;
};

class LapTracker;

// No-slip car: velocity is always along the heading (plus scrubbed slip), `speed` is signed.
class Car : public Body {
public:
    Car(Config* cfg, const Track* track, double s, double lateral, double ai_beta = -1.0, std::string name = "car",
        Colour colour = {0.9, 0.2, 0.1});
    ~Car() override;

    const Track* track;
    double lane, ai_beta;          // ai_beta < 0: not an AI car
    Colour colour;
    std::unique_ptr<LapTracker> lap;
    double target = 0.0, speed = 0.0, throttle = 0.0, steer = 0.0;
    unsigned routes() const;
    int on_pad = -1;
    std::optional<std::array<double, 4>> boost;     // (before, kick, after, tau)
    std::optional<std::array<double, 3>> wall_hit;  // (before, after, tau)
    double slip = 0.0;
    bool air = false;
    double vy = 0.0;
    std::pair<double, double> airtime{0.0, 0.0};
    std::optional<std::array<double, 3>> last_air;  // (proper, world, tau)
    std::string item;              // held power-up ("" = none)
    bool use_item = false;
    int shards = 0;
    std::optional<CollisionInfo> last_collision;
    double rocket_until = -1.0, armour_until = -1.0;

    void teleport(Vec3 p, double h, double t) override;
    Vec3 forward() const { return {std::sin(heading), 0.0, std::cos(heading)}; }
    Vec3 right() const { return {std::cos(heading), 0.0, -std::sin(heading)}; }
    bool armoured() const { return tau < armour_until; }
    double inertia() const override { return mass * (armoured() ? cfg->armour_factor : 1.0); }
    bool is_car() const override { return true; }
    bool airborne() const override { return air; }
    void compose();
    void set_velocity(Vec3 v) override;
    void drive(double h, bool on_track) override;
    double top_speed() const;
    void boost_pad();
    void plan();
    void autopilot();
    BodyState predict(double dt) const override;
};

// Free sliding block, slowed by friction (constant proper deceleration).
class Crate : public Body {
public:
    Crate(Config* cfg, Vec3 pos, double size, double mass, double heading = 0.0);
    double size;
    void drive(double h, bool on_track) override;
    BodyState predict(double dt) const override;
};

// Infinitely heavy block oscillating across the track: x(t) = x0 + A sin(w t + phase).
class Slider : public Body {
public:
    Slider(Config* cfg, Vec3 centre, Vec3 axis, double amplitude, double max_speed, double phase, double heading = 0.0);
    Vec3 centre, axis;
    double amp, phase, omega;
    BodyState state_at(double t) const override;
    void update(double t);
    void record(double) override {}
    void drive(double, bool) override {}
};

bool on_track(Body& body, const Track& track, double margin = 1.5);
void move_body(Body& body, double h, const Track& track, bool grip);
int substeps(const Config& cfg, double dt);
void drive_alone(Car& car, const Track& track, double dt);
double retarded_time(const Body& body, Vec3 obs, double t_obs, double c);
double simultaneous_time(const Body& body, Vec3 obs, Vec3 v_obs, double t_obs, double c);

using LapTime = std::pair<double, double>;  // (proper, world)

// Laps of one car: the checkpoints at 1/4, 1/2 and 3/4 of the lap must be passed in order
// before crossing the start/finish line (s = 0) counts as a lap.
class LapTracker {
public:
    LapTracker(const Track* track, Car& car, double t) : track(track) { reset(car, t); }
    const Track* track;
    int laps = 0, next_cp = 0;
    double prev_s = 0.0;
    LapTime start{0.0, 0.0};
    std::optional<LapTime> last, best;
    void reset(Car& car, double t);
    double progress(Car& car) const;
    bool update(Car& car, double t);
};

// A pulse of light moving at exactly c in a straight line (S frame).
struct Photon {
    Car* owner;
    Vec3 pos, dir;
    double energy, t0;
    int seg = -1;
};

struct Collectible {               // rapidity shard or power-up pickup
    Vec3 pos;
    double until = 0.0;            // hidden (respawning) until this world time
};

struct Flash {                     // heat and light released by a crash or absorbed photon
    Vec3 pos;
    double energy;
};

inline const Colour PLAYER_COLOUR{0.9, 0.2, 0.1};
inline const char* const ITEMS[] = {"rocket", "photon", "armour"};

// Everything on the track, simulated in the world frame S.  Single player: a local player car
// plus AI racers.  The multiplayer server builds it without either and adds one car per
// connected player; clients build it for the scenery, crates and the (analytic) sliders.
class World {
public:
    explicit World(const Config& cfg = {}, const Level* level = nullptr, bool ai_traffic = true,
                   bool local_player = true);
    World(const World&) = delete;
    World& operator=(const World&) = delete;

    std::unique_ptr<Config> cfg_store;
    Config* cfg;
    double t = 0.0;
    std::vector<std::pair<Car*, CollisionInfo>> events;
    std::vector<std::unique_ptr<Car>> players, ai;
    std::vector<std::unique_ptr<Crate>> crates;
    std::vector<std::unique_ptr<Slider>> sliders;
    std::set<Car*> hold;           // waiting on the grid
    std::vector<Flash> flashes;
    std::mt19937_64 rng{7};
    const Level* level = nullptr;
    const Track* track = nullptr;
    Car* player = nullptr;
    std::vector<std::pair<Vec3, Vec3>> clocks;  // (position, facing)
    std::vector<Vec3> spheres;
    std::vector<Collectible> shards, pickups;
    std::vector<Photon> photons;

    std::vector<Car*> cars() const;
    std::vector<Body*> movers() const;
    bool is_player(const Body* b) const;
    void load_level(const Level& lv, const std::vector<Car*>& extra_cars = {});
    Car* add_player(const std::string& name, Colour colour);
    void remove_player(Car* car);
    void reset_obstacles();
    std::pair<Vec3, double> grid_slot(int i) const;
    void respawn_on_track(Car& car);
    std::vector<Car*> advance(double dt);
    std::vector<Car*> step(double dtau);
    void set_c(double c);
    void fire_photon(Car& car);
    void absorb(const Photon& ph, Body& b);

private:
    void collisions();
    void report(Car* car, const CollisionInfo& info);
    void collide(Body& a, Body& b);
    void pickups_update();
    void ai_items();
    void use_items();
    void photons_update(double h);
};

inline const std::string LOBBY = "lobby", COUNTDOWN = "countdown", RACING = "racing", RESULTS = "results";

struct RaceResult {
    Car* car;
    std::optional<double> wt, pt;  // world (track) and proper race time; empty = DNF
};

// One round: countdown on the grid -> race -> results -> lobby.  The finishing order is the
// order of the world times at which cars cross the line; those crossings all happen at the
// same place, so their order is the same in every inertial frame.
class Race {
public:
    explicit Race(World& world, int laps = 2, double countdown = 3.0, double grace = 45.0, double show = 10.0)
        : world(world), laps(laps), countdown(countdown), grace(grace), show(show) {}
    World& world;
    int laps;
    double countdown, grace, show;
    std::string state = LOBBY;
    double until = 0.0;
    std::optional<double> go, first_finish;
    std::set<Car*> ready;
    std::vector<Car*> entrants;
    std::vector<RaceResult> results;
    std::map<Car*, double> tau0;

    void start(const std::vector<Car*>& cars);
    bool set_ready(Car* car);
    void remove(Car* car);
    bool finished(const Car* car) const;
    std::vector<Car*> standings() const;
    bool update();
};

inline constexpr int POINTS[] = {10, 7, 5, 3, 2, 1, 1, 1};
inline constexpr int YOUTH_BONUS = 2;
std::pair<std::map<Car*, int>, Car*> award_points(const std::vector<RaceResult>& results);

struct ResultRow {
    std::string name;
    std::optional<double> wt, pt;
};
struct StandingRow {
    std::string name;
    Colour colour;
    bool you;
};

// Everything the HUD needs to know about the current round.
struct RaceView {
    const Level* level = nullptr;
    std::string state;
    int laps = 0, lap = 0;
    std::optional<int> position;
    int count = 0;
    bool entered = false, finished = false;
    double now = 0, until = 0, t = 0, tau = 0;
    std::optional<LapTime> last_lap;
    std::string you;
    std::optional<std::string> note, network, youngest;
    std::vector<std::string> cup;
    std::string next = "next level in a moment...";
    std::vector<ResultRow> results;
    std::vector<StandingRow> standings;
};
std::pair<std::string, std::string> banner_text(const RaceView& view);

// What the game renders: single player (LocalSession) or online (net::NetSession).
class Session {
public:
    virtual ~Session() = default;
    bool multiplayer = false, can_change_c = true;
    std::string help;
    virtual World& world() = 0;
    virtual Car* player() = 0;
    virtual void advance(double real_dt, double throttle, double steer) = 0;
    virtual RaceView race_view() = 0;
    virtual std::pair<std::string, std::string> banner() { return banner_text(race_view()); }
    virtual bool handle_key(const std::string& key) = 0;
    virtual std::vector<Flash> flash_events() { return world().flashes; }
    virtual const std::vector<Collectible>& collectibles() { return world().shards; }
    virtual std::vector<std::pair<Vec3, Vec3>> photons();
    virtual void set_c(double c) { world().set_c(c); }
    virtual void close() {}
    virtual std::vector<Body*> bodies();
    virtual std::vector<Car*> other_cars() = 0;
    virtual std::optional<std::string> label(const Body& body, double tau) = 0;
};

// Single player against three AI racers.  One real second is one second of the player's
// proper time.  Each round is a race on a randomly chosen level.
class LocalSession : public Session {
public:
    explicit LocalSession(const Config& cfg = {}, int laps = 2, std::optional<unsigned> seed = {},
                          std::string mode = "quick", int cup = 0);
    std::mt19937_64 rng;
    std::string mode;
    int cup;                               // index into circuits::cups()
    std::vector<const Level*> cup_levels;  // Grand Prix order
    int round = 1;
    std::map<Car*, int> points;
    std::optional<std::string> youngest;
    std::unique_ptr<World> world_;
    std::unique_ptr<Race> race;

    World& world() override { return *world_; }
    Car* player() override { return world_->player; }
    void next_round();
    void switch_map(int direction);
    void advance(double real_dt, double throttle, double steer) override;
    std::vector<std::string> cup_lines() const;
    RaceView race_view() override;
    bool handle_key(const std::string& key) override;
    std::vector<Car*> other_cars() override;
    std::optional<std::string> label(const Body& body, double tau) override;
};

}  // namespace ls
