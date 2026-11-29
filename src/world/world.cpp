// World: everything on the track, simulated in S, plus collisions and power-ups.
#include <algorithm>
#include <cmath>

#include "world/sim.hpp"

namespace ls {

namespace {
struct AiDriver {
    const char* name;
    Colour colour;
    double lane;
};
const AiDriver AI_DRIVERS[] = {
    {"Ada", {0.2, 0.45, 0.95}, -6.0}, {"Emmy", {0.95, 0.85, 0.15}, 0.0}, {"Hendrik", {0.6, 0.25, 0.85}, 6.0}};
}  // namespace

World::World(const Config& c, const Level* lv, bool ai_traffic, bool local_player)
    : cfg_store(std::make_unique<Config>(c)), cfg(cfg_store.get()) {
    load_level(lv ? *lv : circuits::levels()[0]);
    if (local_player) player = add_player("You", PLAYER_COLOUR);
    if (ai_traffic) {
        for (const AiDriver& d : AI_DRIVERS)
            ai.push_back(std::make_unique<Car>(cfg, track, 0.0, d.lane, 0.9, d.name, d.colour));
        load_level(*level);
    }
}

std::vector<Car*> World::cars() const {
    std::vector<Car*> out;
    for (auto& p : players) out.push_back(p.get());
    for (auto& a : ai) out.push_back(a.get());
    return out;
}

std::vector<Body*> World::movers() const {
    std::vector<Body*> out;
    for (Car* c : cars()) out.push_back(c);
    for (auto& cr : crates) out.push_back(cr.get());
    return out;
}

bool World::is_player(const Body* b) const {
    return std::any_of(players.begin(), players.end(), [b](auto& p) { return p.get() == b; });
}

// Switch to a level: new track, scenery positions and obstacles.  Cars are kept, moved onto
// the new starting grid and given fresh lap counters.
void World::load_level(const Level& lv, const std::vector<Car*>& extra_cars) {
    level = &lv;
    track = &lv.track();
    const Track& tr = *track;
    double L = tr.length, hw = tr.half_width;
    clocks.clear();
    for (int k = 0; k < 12; ++k) clocks.push_back({tr.lift(tr.point(L * k / 12.0, tr.wall + 4.5, 6.0)), tr.right(L * k / 12.0)});
    spheres.clear();
    for (int k = 0; k < 6; ++k) spheres.push_back(tr.lift(tr.point(L * (k + 0.5) / 6.0, -(tr.wall + 5.0), 3.5)));
    crates.clear();
    for (size_t i = 0; i < lv.crates.size(); ++i) {
        const CrateSpec& c = lv.crates[i];
        crates.push_back(std::make_unique<Crate>(cfg, tr.lift(tr.point(c.frac * L, c.lateral, 0.0)), c.size, c.mass,
                                                 tr.heading(c.frac * L) + 0.3 * double(i)));
    }
    sliders.clear();
    for (const SliderSpec& s : lv.sliders)
        sliders.push_back(std::make_unique<Slider>(cfg, tr.lift(tr.point(s.frac * L)), tr.right(s.frac * L), hw + 2.0,
                                                   25.0, s.phase, tr.heading(s.frac * L)));
    shards.clear();
    const double lanes[3] = {-6.0, 0.0, 6.0};
    for (int k = 0; k < 16; ++k) shards.push_back({tr.lift(tr.point((k / 16.0 + 0.03) * L, lanes[k % 3], 1.3)), 0.0});
    pickups.clear();
    for (auto [f, lat] : {std::pair{0.18, -4.0}, {0.43, 4.0}, {0.68, -4.0}, {0.93, 4.0}})
        pickups.push_back({tr.lift(tr.point(f * L, lat, 1.6)), 0.0});
    photons.clear();
    reset_obstacles();
    std::vector<Car*> all = cars();
    all.insert(all.end(), extra_cars.begin(), extra_cars.end());
    for (size_t i = 0; i < all.size(); ++i) {
        Car* car = all[i];
        car->track = track;
        auto [p, h] = grid_slot(int(i));
        car->teleport(p, h, t);
        car->lap = std::make_unique<LapTracker>(track, *car, t);
    }
    for (size_t i = 0; i < ai.size() && i < lv.ai_beta.size(); ++i) ai[i]->ai_beta = lv.ai_beta[i];
}

Car* World::add_player(const std::string& name, Colour colour) {
    auto car = std::make_unique<Car>(cfg, track, 0.0, 0.0, -1.0, name, colour);
    car->respawn(t);  // its clock starts synchronised with S
    auto [p, h] = grid_slot(int(cars().size()));
    car->teleport(p, h, t);
    car->lap = std::make_unique<LapTracker>(track, *car, t);
    players.push_back(std::move(car));
    return players.back().get();
}

void World::remove_player(Car* car) {
    hold.erase(car);
    std::erase_if(photons, [car](const Photon& ph) { return ph.owner == car; });
    std::erase_if(players, [car](auto& p) { return p.get() == car; });
}

void World::reset_obstacles() {
    for (auto& cr : crates) cr->respawn(t);
    for (auto& s : sliders) s->update(t);
}

// Staggered two-column starting grid behind the start/finish line.
std::pair<Vec3, double> World::grid_slot(int i) const {
    double s = track->length - 12.0 - 9.0 * i;
    return {track->point(s, i % 2 == 0 ? -5.0 : 5.0), track->heading(s)};
}

// Put a stuck car back on the track, at rest, facing the racing direction.
void World::respawn_on_track(Car& car) {
    const Track& tr = *track;
    Projection p = tr.project_near(car.pos.x, car.pos.z, car.seg);
    double hw = tr.half_width_of(p);
    auto [pt, heading] = tr.along(p, 0.0, std::max(-hw + 3.0, std::min(hw - 3.0, p.lateral)));
    car.teleport(pt, heading, t);
}

// Advance the world clock by dt (substepped); returns the cars that just completed a lap.
std::vector<Car*> World::advance(double dt) {
    const Track& tr = *track;
    std::vector<Body*> ms = movers();
    events.clear();
    flashes.clear();
    int n = substeps(*cfg, dt);
    double h = dt / n;
    std::vector<char> grip;
    for (Body* b : ms) grip.push_back(on_track(*b, tr));
    for (auto& car : ai) car->plan();
    ai_items();
    use_items();
    for (int k = 0; k < n; ++k) {
        for (auto& car : ai) car->autopilot();
        for (Car* car : hold) car->throttle = car->steer = 0.0;
        for (size_t i = 0; i < ms.size(); ++i) move_body(*ms[i], h, tr, grip[i]);
        t += h;
        for (auto& s : sliders) s->update(t);
        collisions();
        photons_update(h);
        for (Body* b : ms) b->record(t);
    }
    pickups_update();
    for (auto& cr : crates) {  // a crate knocked over a barrier comes back
        Projection cp = tr.project_near(cr->pos.x, cr->pos.z, cr->seg);
        if (std::abs(cp.lateral) > tr.wall_of(cp) + 10.0 && vlen(cr->vel) < 1.0) cr->respawn(t);
    }
    std::vector<Car*> done;
    for (Car* car : cars())
        if (car->lap->update(*car, t)) done.push_back(car);
    return done;
}

// Single player: advance by d(tau) of the player's proper time (= one real frame).
std::vector<Car*> World::step(double dtau) { return advance(dtau * rel::gamma(player->speed, cfg->c)); }

// Change the speed of light; keep every speed safely below the new c.
void World::set_c(double c) {
    cfg->c = c;
    for (Body* b : movers())
        if (vlen(b->vel) > cfg->max_beta * c) b->set_velocity(vscale(b->vel, cfg->max_beta * c / vlen(b->vel)));
}

// ----------------------------------------------------------------- collisions
void World::collisions() {
    std::vector<Body*> ms = movers();
    for (size_t i = 0; i < ms.size(); ++i) {
        for (size_t j = i + 1; j < ms.size(); ++j) collide(*ms[i], *ms[j]);
        for (auto& s : sliders) collide(*ms[i], *s);
    }
}

void World::report(Car* car, const CollisionInfo& info) {
    car->last_collision = info;
    events.push_back({car, info});
}

void World::collide(Body& a, Body& b) {
    double dx = a.pos.x - b.pos.x, dz = a.pos.z - b.pos.z;
    double rr = a.radius + b.radius, d2 = dx * dx + dz * dz;
    if (d2 >= rr * rr || d2 == 0.0 || std::abs(a.pos.y - b.pos.y) > 2.5) return;  // (or jumping over it)
    double d = std::sqrt(d2);
    Vec3 n{dx / d, 0.0, dz / d};  // contact normal, from b to a
    double ma = a.inertia(), mb = b.kinematic ? INF : b.inertia();
    double share = b.kinematic ? 1.0 : mb / (ma + mb);
    a.pos = vadd(a.pos, vscale(n, (rr - d) * share));
    if (!b.kinematic) b.pos = vsub(b.pos, vscale(n, (rr - d) * (1.0 - share)));
    if (vdot(vsub(a.vel, b.vel), n) >= 0.0) return;  // already separating
    double c = cfg->c, e = std::min(a.restitution, b.restitution);
    Vec3 contact = vsub(a.pos, vscale(n, a.radius));
    if (b.kinematic) {
        // Infinitely heavy moving block: reflect in its rest frame, keeping e of the normal velocity.
        double k0 = rel::kinetic_energy(ma, a.vel, c);
        a.set_velocity(rel::reflect_off_moving_wall(a.vel, b.vel, n, c, e));
        flashes.push_back({contact, std::max(0.0, k0 - rel::kinetic_energy(ma, a.vel, c))});
        if (is_player(&a)) report(static_cast<Car*>(&a), {.other = b.kind, .kinematic = true});
        return;
    }
    double e0 = rel::energy(ma, a.vel, c) + rel::energy(mb, b.vel, c);
    Vec3 p0 = vadd(rel::momentum(ma, a.vel, c), rel::momentum(mb, b.vel, c));
    // Newtonian results with the same restitution, for comparison on the HUD.
    double u = vdot(vsub(a.vel, b.vel), n);
    double newton_a = vlen(vsub(a.vel, vscale(n, (1.0 + e) * mb / (ma + mb) * u)));
    double newton_b = vlen(vadd(b.vel, vscale(n, (1.0 + e) * ma / (ma + mb) * u)));
    rel::Collision out = rel::collide(ma, a.vel, mb, b.vel, n, c, e);
    a.set_velocity(out.v1);
    b.set_velocity(out.v2);
    double ef = out.flash.E;
    flashes.push_back({contact, ef});
    if (ef > 300.0)  // a real crash shakes loose two shards
        for (Body* body : {&a, &b})
            if (body->is_car()) {
                Car* car = static_cast<Car*>(body);
                if (!car->armoured()) car->shards = std::max(0, car->shards - 2);
            }
    double e1 = rel::energy(ma, a.vel, c) + rel::energy(mb, b.vel, c);
    Vec3 p1 = vadd(rel::momentum(ma, a.vel, c), rel::momentum(mb, b.vel, c));
    auto info = [&](const Body& other, double newton) {
        return CollisionInfo{.other = other.kind, .kinematic = false, .energy = true, .E0 = e0, .E1 = e1,
                             .flash = ef, .other_speed = vlen(other.vel), .newton_speed = newton, .p0 = p0,
                             .p1 = p1, .pflash = out.flash.p};
    };
    if (is_player(&a)) report(static_cast<Car*>(&a), info(b, newton_b));
    if (is_player(&b)) report(static_cast<Car*>(&b), info(a, newton_a));
}

// ------------------------------------------------------------------- power-ups
// A car without an item that drives through a glowing pickup gets a random one; any car
// driving through a rapidity shard keeps it (up to max_shards).
void World::pickups_update() {
    std::vector<Car*> cs = cars();
    auto d2 = [](Vec3 a, Vec3 b) { return (a.x - b.x) * (a.x - b.x) + (a.z - b.z) * (a.z - b.z); };
    for (Collectible& sh : shards) {
        if (t < sh.until) continue;
        for (Car* car : cs)
            if (car->shards < cfg->max_shards && d2(car->pos, sh.pos) < 9.0) {
                ++car->shards;
                sh.until = t + 12.0;
                break;
            }
    }
    for (Collectible& pk : pickups) {
        if (t < pk.until) continue;
        for (Car* car : cs)
            if (car->item.empty() && d2(car->pos, pk.pos) < 16.0) {
                car->item = ITEMS[std::uniform_int_distribution<int>(0, 2)(rng)];
                pk.until = t + 8.0;
                break;
            }
    }
}

void World::ai_items() {
    std::vector<Car*> cs = cars();
    for (auto& up : ai) {
        Car* car = up.get();
        if (car->item == "rocket") {
            double s = track->project_near(car->pos.x, car->pos.z, car->seg).s;
            car->use_item = track->max_curvature(s, 400.0) < 1.0 / 300.0;
        } else if (car->item == "photon") {
            car->use_item = std::any_of(cs.begin(), cs.end(), [car](Car* o) {
                double k = vdot(vsub(car->pos, o->pos), car->forward());
                return o != car && 0.0 < k && k < 120.0;
            });
        } else if (car->item == "armour") {
            std::vector<Body*> others(cs.begin(), cs.end());
            for (auto& cr : crates) others.push_back(cr.get());
            car->use_item = std::any_of(others.begin(), others.end(), [car](Body* o) {
                double k = vdot(vsub(o->pos, car->pos), car->forward());
                return o != car && 0.0 < k && k < 60.0;
            });
        }
    }
}

void World::use_items() {
    for (Car* car : cars()) {
        if (!(car->use_item && !car->item.empty()) || hold.count(car)) {
            car->use_item = false;
            continue;
        }
        std::string item = car->item;
        car->item.clear();
        car->use_item = false;
        if (item == "rocket")
            car->rocket_until = car->tau + cfg->rocket_time;
        else if (item == "armour")
            car->armour_until = car->tau + cfg->armour_time;
        else
            fire_photon(*car);
    }
}

// Photon Blast: a pulse of light fired backwards at exactly c.  Emitting it is a photon
// rocket: in S the pulse has energy Eg = E0 gamma (1 - beta) (Doppler), and the car keeps the
// remaining four-momentum (E - Eg, p - Eg/c n), so it speeds up.
void World::fire_photon(Car& car) {
    double c = cfg->c;
    Vec3 n = vscale(car.forward(), -1.0);
    double eg = cfg->photon_energy * rel::gamma_v(car.vel, c) * (1.0 + vdot(car.vel, n) / c);
    double E = rel::energy(car.inertia(), car.vel, c);
    Vec3 p = rel::momentum(car.inertia(), car.vel, c);
    car.set_velocity(rel::velocity_from_energy_momentum(E - eg, vsub(p, vscale(n, eg / c)), c));
    Vec3 start = vadd(car.pos, vscale(n, car.radius + 0.5));
    photons.push_back({&car, {start.x, car.pos.y + 1.0, start.z}, n, eg, t});
}

void World::photons_update(double h) {
    double c = cfg->c;
    const Track& tr = *track;
    std::vector<Body*> targets = movers();
    for (auto& s : sliders) targets.push_back(s.get());
    std::vector<Photon> keep;
    for (Photon ph : photons) {
        Vec3 a = ph.pos;
        ph.pos = vadd(a, vscale(ph.dir, c * h));
        Body* hit = nullptr;
        for (Body* b : targets) {
            if (b == ph.owner) continue;
            Vec3 q = vsub({b->pos.x, b->pos.y + 1.0, b->pos.z}, a);
            double along = std::max(0.0, std::min(c * h, vdot(q, ph.dir)));
            if (vlen(vsub(q, vscale(ph.dir, along))) < b->radius + 0.6) {
                hit = b;
                break;
            }
        }
        Projection pr = tr.project_near(ph.pos.x, ph.pos.z, ph.seg);
        ph.seg = pr.seg;
        if (hit) absorb(ph, *hit);
        if (!(hit || std::abs(pr.lateral) > tr.wall_of(pr) || t - ph.t0 > 8.0)) keep.push_back(ph);
    }
    photons = std::move(keep);
}

// The pulse is absorbed and the heat re-radiated evenly in the body's own frame.  The punch
// depends on the pulse energy in the target's frame, E' = Eg gamma (1 - w.n / c).
void World::absorb(const Photon& ph, Body& b) {
    double c = cfg->c, eg = ph.energy;
    Vec3 n = ph.dir;
    flashes.push_back({ph.pos, eg});
    if (b.kinematic) return;
    double e_target = eg * rel::gamma_v(b.vel, c) * (1.0 - vdot(b.vel, n) / c);
    double E = rel::energy(b.inertia(), b.vel, c);
    Vec3 p = rel::momentum(b.inertia(), b.vel, c);
    b.set_velocity(rel::velocity_from_energy_momentum(E + eg, vadd(p, vscale(n, eg / c)), c));
    CollisionInfo info{.kinematic = true, .photon = true, .E_target = e_target, .doppler = e_target / cfg->photon_energy};
    if (is_player(&b)) {
        CollisionInfo i = info;
        i.other = ph.owner->kind;
        i.target = true;
        report(static_cast<Car*>(&b), i);
    }
    if (is_player(ph.owner)) {
        CollisionInfo i = info;
        i.other = b.kind;
        i.target = false;
        report(ph.owner, i);
    }
}

}  // namespace ls
