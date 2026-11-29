// Crates, sliders, motion on the track, laps, and what the observer sees / calls "now".
#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>

#include "world/sim.hpp"

namespace ls {

Crate::Crate(Config* cfg_, Vec3 p, double size_, double mass_, double h)
    : Body(cfg_, mass_ > 1.0 ? "heavy block" : "crate", p, 0.6 * size_, mass_, h), size(size_) {
    restitution = cfg->crate_restitution;
    respawn(0.0);
}

void Crate::drive(double h, bool) {
    double sp = vlen(vel), c = cfg->c;
    double dtau = h / rel::gamma(sp, c);
    if (sp > 0.0) {
        double nsp = rel::accelerate(sp, -cfg->crate_friction, dtau, c);
        vel = vscale(vel, std::max(nsp, 0.0) / sp);
    }
    tau += dtau;
}

// Exact relativistic deceleration: with constant proper deceleration a the rapidity falls
// linearly in proper time, giving sinh(phi) = sinh(phi0) - a t / c and
// x = (c^2 / a)(cosh(phi0) - cosh(phi)) until the crate stops.
BodyState Crate::predict(double dt) const {
    const BodyState& st = states.back();
    double c = cfg->c, a = cfg->crate_friction, sp = vlen(st.vel);
    if (sp == 0.0) return {st.pos, st.vel, st.heading, st.tau + dt};
    double phi0 = rel::rapidity(sp, c);
    double sh = std::sinh(phi0) - a * dt / c;
    double phi = sh > 0.0 ? std::asinh(sh) : 0.0;
    double t_used = (std::sinh(phi0) - std::sinh(phi)) * c / a;
    double dist = c * c / a * (std::cosh(phi0) - std::cosh(phi));
    Vec3 vhat = vscale(st.vel, 1.0 / sp);
    return {vadd(st.pos, vscale(vhat, dist)), vscale(vhat, rel::speed_from_rapidity(phi, c)), st.heading,
            st.tau + (phi0 - phi) * c / a + (dt - t_used)};
}

Slider::Slider(Config* cfg_, Vec3 centre_, Vec3 axis_, double amplitude, double max_speed, double phase_, double h)
    : Body(cfg_, "sliding block", centre_, 2.6, INF, h), centre(centre_), axis(axis_), amp(amplitude), phase(phase_),
      omega(max_speed / amplitude) {
    kinematic = true;
    respawn(0.0);
    update(0.0);
}

// Analytic world line, past and future.
BodyState Slider::state_at(double t) const {
    double ph = omega * t + phase;
    return {vadd(centre, vscale(axis, amp * std::sin(ph))), vscale(axis, amp * omega * std::cos(ph)), heading, t};
}

void Slider::update(double t) {
    BodyState s = state_at(t);
    pos = s.pos;
    vel = s.vel;
}

// --------------------------------------------------------- motion on the track
bool on_track(Body& body, const Track& track, double margin) {
    Projection p = track.project_near(body.pos.x, body.pos.z, body.seg);
    body.seg = p.seg;
    return std::abs(p.lateral) <= track.half_width_of(p) + margin;
}

// Height of a car after a substep.  Gravity pulls with g per second of track (Earth) time, as
// it would on a real road; vy is kept in the car's own frame (vertical speed = vy / gamma), so
// per second of the car's clock the pull is g gamma^2.  A car only leaves the road where the
// surface falls away faster than that, i.e. over a ramp or a sharp crest.
static double vertical(Car& car, double h, double ground, double y0) {
    double gam = rel::gamma(car.speed, car.cfg->c), dtau = h / gam;
    double g = car.cfg->gravity * gam * gam, y = ground;  // per second of proper time
    if (!car.air) {
        double vy_road = clampd((ground - y0) / dtau, -25.0, 25.0);  // the suspension caps the kick
        if (vy_road < car.vy - g * dtau && car.vy > 2.0) {             // launched over a crest
            car.air = true;
            car.airtime = {0.0, 0.0};
        } else {
            car.vy = vy_road;
        }
    }
    if (car.air) {
        car.vy -= g * dtau;
        car.compose();  // caps the fall below c before the car moves
        y = y0 + car.vy * dtau;
        car.airtime = {car.airtime.first + dtau, car.airtime.second + h};
        if (y <= ground) {  // touchdown
            y = ground;
            car.air = false;
            car.vy = 0.0;
            if (car.airtime.first > 0.25)
                car.last_air = std::array<double, 3>{car.airtime.first, car.airtime.second, car.tau};
        }
    }
    car.compose();
    return y;
}

// One substep for a free body: controls, motion, terrain and jumps, barriers, boost pads.
// Runs on the server and in client-side prediction, so both see the same car.
void move_body(Body& body, double h, const Track& track, bool grip) {
    body.drive(h, grip);
    Car* car = body.is_car() ? static_cast<Car*>(&body) : nullptr;
    double x = body.pos.x + body.vel.x * h, y0 = body.pos.y, z = body.pos.z + body.vel.z * h;
    double ground = track.height(x, z);
    double y = car ? vertical(*car, h, ground, y0) : ground;
    body.pos = {x, y, z};
    Projection pr = track.project_near(x, z, body.seg);
    body.seg = pr.seg;
    double s = pr.s, lat = pr.lateral;
    double lim = track.wall_of(pr) - body.radius;
    if (std::abs(lat) > lim) {
        // Barrier: infinitely heavy and at rest in S.  The normal component is reversed and
        // reduced; the result stays slower than light because no component grows.
        double side = lat > 0.0 ? 1.0 : -1.0;
        Vec3 r = track.right_of(pr);
        double over = (std::abs(lat) - lim) * side;
        body.pos = {x - r.x * over, body.pos.y, z - r.z * over};
        Vec3 n{-side * r.x, 0.0, -side * r.z};  // back towards the track
        double vn = vdot(body.vel, n);
        if (vn < 0.0) {
            double before = vlen(body.vel);
            Vec3 v = vsub(body.vel, vscale(n, (1.0 + body.cfg->wall_restitution) * vn));
            double scrape = std::min(0.3, 0.8 * -vn / std::max(before, 1.0));  // friction along the wall
            Vec3 vnn = vscale(n, vdot(v, n));
            body.set_velocity(vadd(vnn, vscale(vsub(v, vnn), 1.0 - scrape)));
            if (car && -vn > 3.0) car->wall_hit = std::array<double, 3>{before, vlen(body.vel), body.tau};
        }
    }
    double floor = track.height(body.pos.x, body.pos.z);
    bool air = body.airborne();
    if (body.pos.y < floor || !car || !air) body.pos.y = (body.pos.y < floor || !air) ? floor : body.pos.y;
    if (car) {
        int pad = (!track.pads.empty() && !car->air && pr.route < 0) ? track.pad_at(s, lat) : -1;
        if (pad >= 0 && pad != car->on_pad && car->speed > 0.0) car->boost_pad();
        car->on_pad = pad;
    }
}

// Number of substeps so that nothing moves more than 1.5 units (no tunnelling).
int substeps(const Config& cfg, double dt) {
    return std::max(1, std::min(60, int(std::ceil(cfg.c * dt / 1.5))));
}

// Advance one car by world time dt exactly as World::advance does, minus collisions with
// other bodies.  Multiplayer clients use it to predict their own car.
void drive_alone(Car& car, const Track& track, double dt) {
    int n = substeps(*car.cfg, dt);
    bool grip = on_track(car, track);
    for (int i = 0; i < n; ++i) move_body(car, dt / n, track, grip);
}

// ------------------------------------------------- what the observer sees / calls "now"
// Root of a monotonically increasing function: bracket outward, then bisect.
static double solve_increasing(const std::function<double(double)>& g, double guess, double step, int iters = 30) {
    double lo, hi;
    if (g(guess) > 0.0) {
        hi = guess;
        lo = guess - step;
        while (g(lo) > 0.0) {
            hi = lo;
            lo -= 2.0 * step;
            step *= 2.0;
        }
    } else {
        lo = guess;
        hi = guess + step;
        while (g(hi) < 0.0) {
            lo = hi;
            hi += 2.0 * step;
            step *= 2.0;
        }
    }
    for (int i = 0; i < iters; ++i) {
        double mid = 0.5 * (lo + hi);
        (g(mid) > 0.0 ? hi : lo) = mid;
    }
    return 0.5 * (lo + hi);
}

// A few Newton steps from a good guess; empty if not converged (e.g. at a kink of the world
// line after a collision), in which case the caller bisects.
static std::optional<double> newton(const std::function<std::pair<double, double>(double)>& g_dg, double guess,
                                    double tol = 1e-6) {
    double t = guess;
    for (int i = 0; i < 6; ++i) {
        auto [val, slope] = g_dg(t);
        if (std::abs(val) < tol) return t;
        t -= val / slope;  // slope >= 1 - |v|/c > 0
    }
    return std::nullopt;
}

// World time of the event on the body's world line whose light reaches the observer at
// (t_obs, obs): g(t) = (t - t_obs) + |X(t) - obs| / c = 0 (increasing, as the body is slower than light).
double retarded_time(const Body& body, Vec3 obs, double t_obs, double c) {
    auto g_dg = [&](double t) {
        BodyState s = body.state_at(t);
        Vec3 d = vsub(s.pos, obs);
        double r = vlen(d);
        return std::pair{(t - t_obs) + r / c, 1.0 + (r > 0.0 ? vdot(d, s.vel) / (r * c) : 0.0)};
    };
    BodyState s = body.state_at(t_obs);
    Vec3 d = vsub(s.pos, obs);
    if (auto t = newton(g_dg, t_obs + rel::retarded_offset(d, c, s.vel))) return *t;
    double dist = vlen(d);
    return solve_increasing([&](double t) { return g_dg(t).first; }, t_obs - dist / c, 0.05 * dist / c + 1e-3);
}

// World time of the event the moving observer calls "now":
// g(t) = (t - t_obs) - v.(X(t) - obs) / c^2 = 0   (the S' simultaneity slice t' = 0).
double simultaneous_time(const Body& body, Vec3 obs, Vec3 v_obs, double t_obs, double c) {
    double c2 = c * c;
    auto g_dg = [&](double t) {
        BodyState s = body.state_at(t);
        return std::pair{(t - t_obs) - vdot(v_obs, vsub(s.pos, obs)) / c2, 1.0 - vdot(v_obs, s.vel) / c2};
    };
    BodyState s = body.state_at(t_obs);
    double guess = t_obs + rel::simultaneity_offset(vsub(s.pos, obs), v_obs, c, s.vel);
    if (auto t = newton(g_dg, guess)) return *t;
    return solve_increasing([&](double t) { return g_dg(t).first; }, guess, std::abs(guess - t_obs) * 0.1 + 1e-3);
}

// --------------------------------------------------------------------------- laps
void LapTracker::reset(Car& car, double t) {
    laps = next_cp = 0;
    prev_s = track->project_near(car.pos.x, car.pos.z, car.seg).s;
    start = {car.tau, t};
    last.reset();
    best.reset();
}

// Distance covered in this race (negative before the first line crossing).
double LapTracker::progress(Car& car) const {
    double L = track->length;
    double s = track->project_near(car.pos.x, car.pos.z, car.seg).s;
    if (next_cp == 0 && s > 0.5 * L) s -= L;
    return laps * L + s;
}

// True when a lap has just been completed.
bool LapTracker::update(Car& car, double t) {
    double L = track->length;
    Projection p = track->project_near(car.pos.x, car.pos.z, car.seg);
    car.seg = p.seg;
    bool done = false;
    if (next_cp < 3 && std::abs(p.s - L * (next_cp + 1) / 4.0) < 60.0 && std::abs(p.lateral) < track->wall + 5.0)
        ++next_cp;
    if (next_cp == 3 && prev_s > 0.75 * L && p.s < 0.25 * L) {
        last = LapTime{car.tau - start.first, t - start.second};  // (proper, world) lap time
        ++laps;
        if (!best || last->first < best->first) best = last;
        start = {car.tau, t};
        next_cp = 0;
        done = true;
    }
    prev_s = p.s;
    return done;
}

}  // namespace ls
