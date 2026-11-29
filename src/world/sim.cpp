#include "world/sim.hpp"

#include <algorithm>
#include <cmath>

namespace ls {

double wrap_angle(double a) { return pymod(a + M_PI, 2.0 * M_PI) - M_PI; }
double clampd(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }

// ------------------------------------------------------------------------- bodies
Body::Body(Config* cfg_, std::string kind_, Vec3 pos_, double radius_, double mass_, double heading_)
    : cfg(cfg_), kind(std::move(kind_)), radius(radius_), mass(mass_), home{pos_, heading_}, pos(pos_),
      heading(heading_) {}

// Back to the start position with the body's clock reset to world time t.
void Body::respawn(double t) {
    tau = t;
    teleport(home.first, home.second, t);
}

// Jump to a new place at rest (own clock keeps running).  The world-line history restarts.
void Body::teleport(Vec3 p, double h, double t) {
    pos = p;
    heading = h;
    vel = ZERO;
    seg = -1;
    ++gen;
    times = {t};
    states = {state()};
}

void Body::set_velocity(Vec3 v) {
    double sp = vlen(v);
    double cap = 0.9995 * cfg->c;  // float-safety only; physics keeps |v| < c
    vel = sp > cap ? vscale(v, cap / sp) : v;
}

// Append the current state to the world-line history (~50 samples per world second).
void Body::record(double t) {
    if (times.size() > 1 && t - times[times.size() - 2] < 0.02) {
        times.back() = t;
        states.back() = state();
    } else {
        times.push_back(t);
        states.push_back(state());
    }
    double span = cfg->history_span;
    if (t - times.front() > 1.25 * span) {
        auto k = std::lower_bound(times.begin(), times.end(), t - span) - times.begin();
        times.erase(times.begin(), times.begin() + k);
        states.erase(states.begin(), states.begin() + k);
    }
}

// State at world time t: interpolated from the recorded past, predicted for the future
// (the S' "now" slice reaches into S's future).
BodyState Body::state_at(double t) const {
    if (t >= times.back()) return predict(t - times.back());
    if (t <= times.front()) {  // before the history: parked at rest
        const BodyState& s = states.front();
        return {s.pos, ZERO, s.heading, s.tau - (times.front() - t)};
    }
    size_t i = std::upper_bound(times.begin(), times.end(), t) - times.begin();
    double f = (t - times[i - 1]) / (times[i] - times[i - 1]);
    const BodyState &a = states[i - 1], &b = states[i];
    auto lerp = [f](Vec3 p, Vec3 q) { return vadd(p, vscale(vsub(q, p), f)); };
    return {lerp(a.pos, b.pos), lerp(a.vel, b.vel), a.heading + f * wrap_angle(b.heading - a.heading),
            a.tau + f * (b.tau - a.tau)};
}

// Default prediction: uniform motion from the latest state.
BodyState Body::predict(double dt) const {
    const BodyState& s = states.back();
    return {vadd(s.pos, vscale(s.vel, dt)), s.vel, s.heading, s.tau + dt / rel::gamma_v(s.vel, cfg->c)};
}

// --------------------------------------------------------------------------- cars
Car::Car(Config* cfg_, const Track* track_, double s, double lateral, double ai_beta_, std::string name,
         Colour colour_)
    : Body(cfg_, std::move(name), track_->point(s, lateral), 2.2, cfg_->car_mass, track_->heading(s)),
      track(track_), lane(lateral), ai_beta(ai_beta_), colour(colour_) {
    restitution = cfg->car_restitution;
    respawn(0.0);
}

Car::~Car() = default;

void Car::teleport(Vec3 p, double h, double t) {
    speed = slip = vy = 0.0;
    air = false;
    Body::teleport(track->lift({p.x, 0.0, p.z}), h, t);
}

// World velocity from the forward speed and the sideways slip, which is measured in the car's
// own frame and so appears reduced by 1/gamma in S.  A fall is capped so that |v| stays below c.
void Car::compose() {
    double c = cfg->c, g = rel::gamma(speed, c);
    Vec3 flat = vadd(vscale(forward(), speed), vscale(right(), slip / g));
    double room = 0.98 * std::sqrt(std::max(0.0, c * c - vdot(flat, flat)));
    vy = clampd(vy, -room * g, room * g);
    vel = vadd(flat, Vec3{0.0, vy / g, 0.0});
}

// After a knock the car keeps pointing where it was going (plus a small yaw kick).  The new
// velocity splits into forward speed and sideways slip, which the tyres then scrub off.
void Car::set_velocity(Vec3 v) {
    Body::set_velocity(v);
    double c = cfg->c;
    double sp = vdot(vel, forward());
    double g = rel::gamma(sp, c);
    double new_slip = clampd(vdot(vel, right()) * g, -0.8 * c, 0.8 * c);
    vy = clampd(vel.y * g, -0.5 * c, 0.5 * c);
    heading += clampd(0.004 * (new_slip - slip), -0.5, 0.5);
    speed = sp;
    slip = new_slip;
    compose();
}

// Advance controls by world time h (the car's proper time is h / gamma).
void Car::drive(double h, bool grip) {
    double c = cfg->c;
    double dtau = h / rel::gamma(speed, c);
    if (air) {  // no grip in the air: no thrust, no steering
        tau += dtau;
        return;
    }
    double sp = speed, thr = throttle, a = 0.0;
    // Engine and brakes give a proper acceleration along the heading, applied by
    // relativistic velocity addition so the speed approaches but never reaches c.
    if (thr > 0.0)
        a = (sp > -0.5 ? cfg->engine_accel : cfg->brake_accel) * thr;
    else if (thr < 0.0)
        a = (sp > 0.5 ? cfg->brake_accel : 0.5 * cfg->engine_accel) * thr;
    bool rocket = tau < rocket_until;  // Rapidity Rocket: extra thrust, higher limit
    if (rocket) a += cfg->rocket_accel;
    sp = rel::accelerate(sp, a, dtau, c);
    double top = rocket ? 0.999 * c : top_speed();
    if (sp > top && sp > speed) sp = std::max(top, speed);
    if (sp < -cfg->reverse_speed && sp < speed) sp = std::min(-cfg->reverse_speed, speed);
    // Rolling resistance and grass drag (proper deceleration opposing the motion).
    double u = std::abs(sp) * rel::gamma(sp, c);  // proper speed gamma v
    double res = cfg->rolling_decel + (grip ? 0.0 : cfg->grass_drag * u);
    if (sp != 0.0) {
        double sgn = sp > 0.0 ? 1.0 : -1.0;
        double nsp = rel::accelerate(sp, -sgn * res, dtau, c);
        sp = nsp * sgn > 0.0 ? nsp : 0.0;
    }
    speed = sp;
    // Steering sets the path curvature kappa; the cap on yaw per proper second keeps the
    // controls usable at high gamma.
    double kappa = std::min(1.0 / cfg->min_turn_radius, cfg->max_yaw_rate / std::max(u, 1e-6));
    heading += steer * kappa * sp * h;
    if (slip != 0.0) slip = std::copysign(std::max(0.0, std::abs(slip) - cfg->tyre_grip * dtau), slip);
    compose();
    tau += dtau;
}

// Engine limiter: every rapidity shard adds the same rapidity, so the speed gains less and less.
double Car::top_speed() const {
    double c = cfg->c;
    return c * std::tanh(std::atanh(cfg->max_beta) + cfg->shard_rapidity * shards);
}

// Boost pad: an instant kick of rapidity in the car's own rest frame.  Can beat the limiter, never c.
void Car::boost_pad() {
    double c = cfg->c, before = speed;
    double kick = c * std::tanh(cfg->boost_rapidity);
    set_velocity(vscale(forward(), rel::add_collinear(speed, kick, c)));
    boost = std::array<double, 4>{before, kick, speed, tau};
}

// AI, once per frame: the fastest speed the coming corners allow.
void Car::plan() {
    double c = cfg->c;
    Projection pr = track->project_near(pos.x, pos.z, seg);
    seg = pr.seg;
    double g = rel::gamma(speed, c);
    double reach = 30.0 + c * c / cfg->brake_accel * (g - 1.0) * 1.3;
    double kappa = track->max_curvature(pr.s, reach);
    if (pr.route >= 0) kappa = std::max(kappa, track->branches[pr.route].path->max_curvature(pr.bs, reach));
    unsigned take = routes();
    for (int k = 0; k < int(track->branches.size()) && k < 32; ++k)  // a branch coming up that this car takes
        if ((take >> k & 1u) && pymod(track->branches[k].s0 - pr.s, track->length) < reach)
            kappa = std::max(kappa, track->branches[k].path->max_curvature(0.0, reach));
    double u_max = 0.85 * cfg->max_yaw_rate / std::max(kappa, 1e-6);
    target = std::min(ai_beta * c, u_max / std::sqrt(1.0 + (u_max / c) * (u_max / c)));
}

// AI: which branches to take this lap (bit k: branches[k]), different per car and lap.
unsigned Car::routes() const {
    uint32_t h = uint32_t((lap ? lap->laps : 0) + 7) * 2654435761u ^ uint32_t(std::lround(lane * 10.0 + 1000.0)) * 40503u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    return h ^ (h >> 15);
}

// AI, every substep: steer towards a point ahead on its lane, chase the target speed.
void Car::autopilot() {
    Projection pr = track->project_near(pos.x, pos.z, seg);
    seg = pr.seg;
    double u = std::abs(speed) * rel::gamma(speed, cfg->c);
    unsigned take = routes();
    for (int k = 0; pr.route < 0 && k < int(track->branches.size()) && k < 32; ++k)
        if (take >> k & 1u) {  // already turning into a branch it takes: follow it, not the main loop
            Projection b = track->branch_projection(k, pos.x, pos.z);
            if (b.route >= 0 && std::abs(b.lateral) <= track->branches[k].path->half_width) pr = b;
        }
    Vec3 tp = track->along(pr, std::min(10.0 + 0.25 * u, 120.0), lane, take).first;
    steer = clampd(3.0 * wrap_angle(std::atan2(tp.x - pos.x, tp.z - pos.z) - heading), -1.0, 1.0);
    throttle = clampd(0.15 * (target - speed), -1.0, 1.0);
}

BodyState Car::predict(double dt) const {
    if (ai_beta < 0.0) return Body::predict(dt);
    const BodyState& st = states.back();  // AI cars: follow the track at current speed
    Projection pr = track->project_near(st.pos.x, st.pos.z, seg);
    double sp = vdot(st.vel, {std::sin(st.heading), 0.0, std::cos(st.heading)});
    auto [p2, h2] = track->along(pr, sp * dt, pr.lateral);
    return {track->lift(p2), vscale({std::sin(h2), 0.0, std::cos(h2)}, sp), h2,
            st.tau + dt / rel::gamma(sp, cfg->c)};
}

}  // namespace ls
