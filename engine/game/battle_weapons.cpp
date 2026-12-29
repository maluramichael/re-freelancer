// Missiles, torpedoes, mines and countermeasures of the battle. The rules are our own reading of the numbers the INI
// files give (docs/formate.md): what the files say is in data/arsenal.cpp, what is assumed is marked here.
#include <algorithm>
#include <set>

#include "game/battle.h"

namespace fl {
namespace {

constexpr double kMissilePause = 8;    // computer pilots: one missile this often
constexpr float kChaseDistance = 800;  // a missile this close and aimed at a ship is a threat

// Turns the unit vector `heading` towards the unit vector `wish` by at most `limit` radians.
Vec3 turned_towards(Vec3 heading, Vec3 wish, float limit) {
    const float cosine = std::max(-1.0f, std::min(1.0f, dot(heading, wish)));
    if (std::acos(cosine) <= limit) return wish;
    const Vec3 aside = wish - heading * cosine;
    if (length(aside) < 1e-5f) return heading;
    return normalize(heading * std::cos(limit) + normalize(aside) * std::sin(limit));
}

bool is_missile(const Shot& shot) {
    return shot.kind == Weapon::Missile || shot.kind == Weapon::Torpedo;
}

}  // namespace

int ammo_left(const Fighter& ship, Weapon kind) {
    std::set<std::string> counted;
    int total = 0;
    for (const GunMount& mount : ship.spec.guns) {
        if (mount.gun.kind != kind || !counted.insert(mount.gun.ammo).second) continue;
        const auto found = ship.ammo.find(mount.gun.ammo);
        if (found != ship.ammo.end()) total += found->second;
    }
    return total;
}

int Battle::lock_for(int id, const Fighter& own, const GunArch& gun) const {
    const Vec3 nose = forward_of(own.ship);
    // Assumed: a ship the player has chosen is locked on in range, wherever it is; else the nearest in the cone.
    const Fighter* chosen = find(own.helm.trigger.target);
    if (chosen && chosen->alive && hostile(id, own.helm.trigger.target) &&
        length(chosen->ship.position - own.ship.position) <= gun.seek_range)
        return own.helm.trigger.target;
    int best = 0;
    float best_distance = 0;
    for (const auto& entry : fighters_) {
        const Vec3 way = entry.second.ship.position - own.ship.position;
        const float distance = length(way);
        if (!entry.second.alive || !hostile(id, entry.first) || distance > gun.seek_range || distance <= 0) continue;
        if (dot(way, nose) < std::cos(gun.seek_cone) * distance || (best && distance >= best_distance)) continue;
        best = entry.first;
        best_distance = distance;
    }
    return best;
}

// Assumed: the flare of the ship a missile chases draws it away when the roll of this pair of ids says so.
void Battle::divert(Shot& shot) {
    for (const Shot& flare : shots_) {
        if (flare.kind != Weapon::Countermeasure || flare.owner != shot.target) continue;
        if (length(flare.position - shot.position) > flare.gun.decoy_range) continue;
        if ((shot.id * 73 + flare.id * 151) % 100 >= static_cast<int>(flare.gun.diversion * 100)) continue;
        shot.decoy = flare.id;
        return;
    }
}

// A mine drifts, then sets its sights on the nearest hostile ship in reach.
void Battle::steer_mine(Shot& shot) {
    const GunArch& gun = shot.gun;
    shot.velocity = shot.velocity * std::exp(-gun.drag * static_cast<float>(kTick));
    int prey = 0;
    float best_distance = gun.mine_seek;
    for (const auto& entry : fighters_) {
        const float distance = length(entry.second.ship.position - shot.position);
        if (!entry.second.alive || !hostile(shot.owner, entry.first) || distance >= best_distance) continue;
        prey = entry.first;
        best_distance = distance;
    }
    if (!prey) return;
    shot.velocity = shot.velocity + normalize(find(prey)->ship.position - shot.position) * (gun.mine_accel * kTick);
    const float speed = length(shot.velocity);
    if (speed > gun.mine_speed) shot.velocity = shot.velocity * (gun.mine_speed / speed);
}

// Where a missile turns to: its decoy while there is one, else its target while that is in the seeker's reach.
bool Battle::seek_point(Shot& shot, Vec3& point) {
    if (shot.target && !shot.decoy) divert(shot);
    const Shot* flare = nullptr;
    for (const Shot& other : shots_)
        if (shot.decoy && other.id == shot.decoy) flare = &other;
    if (shot.decoy && !flare) shot.target = shot.decoy = 0;  // the flare burnt out: the lock is gone
    const Fighter* prey = find(shot.target);
    point = flare ? flare->position : prey ? prey->ship.position : shot.position;
    if (!flare && (!prey || !prey->alive || length(point - shot.position) > shot.gun.seek_range)) shot.target = 0;
    return flare || shot.target;
}

void Battle::steer(Shot& shot) {
    const GunArch& gun = shot.gun;
    if (shot.kind == Weapon::Countermeasure) {
        shot.velocity = shot.velocity * std::exp(-gun.drag * static_cast<float>(kTick));
        return;
    }
    if (shot.kind == Weapon::Mine) {
        steer_mine(shot);
        return;
    }
    float speed = length(shot.velocity);
    if (speed <= 0) return;
    Vec3 heading = shot.velocity * (1 / speed);
    if (shot.age >= gun.motor_delay && shot.age < gun.motor_delay + gun.motor_lifetime)
        speed += gun.motor_accel * kTick;
    Vec3 point;
    if (seek_point(shot, point))
        heading = turned_towards(heading, normalize(point - shot.position), gun.turn_rate * kTick);
    shot.velocity = heading * speed;
}

int Battle::near_victim(const Shot& shot, Vec3 at) const {
    const bool armed = shot.kind == Weapon::Mine && shot.age >= shot.gun.safe_time;
    int best = 0;
    float best_distance = 0;
    for (const auto& entry : fighters_) {
        const Fighter& ship = entry.second;
        if (!ship.alive || (!hostile(shot.owner, entry.first) && (!armed || entry.first != shot.owner))) continue;
        const float distance = length(ship.ship.position - at) - ship.spec.radius;
        if (distance > shot.gun.fuse || (best && distance >= best_distance)) continue;
        best = entry.first;
        best_distance = distance;
    }
    return best;
}

bool Battle::spent_on_decoy(Shot& shot, Vec3 at) {
    if (!shot.decoy) return false;
    for (const Shot& flare : shots_) {
        if (flare.id != shot.decoy || length(flare.position - at) > std::max(1.0f, shot.gun.fuse)) continue;
        events_.push_back({BattleEvent::Type::Hit, 0, shot.owner, at, "", shot.hit_effect, false});
        return true;
    }
    return false;
}

// Assumed: everything within the radius of the burst takes the full damage; the owner is spared, except by a mine that
// is armed.
void Battle::blast(const Shot& shot, Vec3 at, int victim) {
    const bool armed = shot.kind == Weapon::Mine && shot.age >= shot.gun.safe_time;
    bool any = false;
    for (auto& entry : fighters_) {
        const Fighter& ship = entry.second;
        if (!ship.alive || ship.cloaked() || (entry.first == shot.owner && !armed)) continue;
        if (entry.first != victim && length(ship.ship.position - at) > shot.gun.blast_radius + ship.spec.radius)
            continue;
        damage(entry.first, shot, at);
        any = true;
    }
    if (!any) events_.push_back({BattleEvent::Type::Hit, 0, shot.owner, at, "", shot.hit_effect, false});
}

bool Battle::strike(Shot& shot, Vec3 to) {
    if (shot.kind == Weapon::Countermeasure) return false;
    if (is_missile(shot) && spent_on_decoy(shot, to)) return true;
    int victim = shot.kind == Weapon::Mine ? 0 : struck(shot, to);
    if (!victim && shot.kind != Weapon::Gun) victim = near_victim(shot, to);
    if (!victim) return false;
    if (shot.kind == Weapon::Gun)
        damage(victim, shot, to);
    else
        blast(shot, to, victim);
    return true;
}

bool Battle::chased(int id) const {
    for (const Shot& shot : shots_)
        if (is_missile(shot) && shot.target == id && !shot.decoy &&
            length(shot.position - find(id)->ship.position) < kChaseDistance)
            return true;
    return false;
}

void Battle::order_launches(int id, const Fighter& own, Trigger& trigger) const {
    if (chased(id) && ammo_left(own, Weapon::Countermeasure) > 0) trigger.counter = true;
    const Fighter* target = find(own.orders.other);
    const GunArch* missile = nullptr;
    for (const GunMount& mount : own.spec.guns)
        if (!missile && mount.gun.kind == Weapon::Missile) missile = &mount.gun;
    if (!target || !missile || ammo_left(own, Weapon::Missile) <= 0) return;
    const Vec3 way = target->ship.position - own.ship.position;
    const float distance = length(way);
    if (distance > missile->seek_range * 0.9f || distance < 100) return;
    if (dot(way, forward_of(own.ship)) < std::cos(missile->seek_cone) * distance) return;
    if (std::fmod(time() + id * 1.3, kMissilePause) >= kTick) return;
    trigger.missile = true;
    trigger.target = own.orders.other;
}

}  // namespace fl
