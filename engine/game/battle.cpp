#include "game/battle.h"

#include "game/state_io.h"

#include <algorithm>
#include <limits>

namespace fl {
namespace {

// What keeps a computer pilot from never missing. ponytail: one skill for all; the [GunBlock] of the pilot files
// (burst, shot interval, accuracy cone) when ships must differ, tried in FRL-5259: the story fights got too hard.
constexpr double kBurst = 1.2, kPause = 1.2;  // fire this long, then hold
constexpr float kWobble = 1.0f;               // aim error in radii of the target

Vec3 muzzle_of(const Fighter& own, size_t mount) {
    return own.ship.position + transform_direction(own.ship.rotation, own.spec.guns[mount].muzzle);
}

// The direction from the gun to the aim point, held within the cone around the nose.
Vec3 gun_direction(const Fighter& own, Vec3 muzzle, float cone) {
    const Vec3 nose = forward_of(own.ship);
    const Vec3 way = normalize(own.helm.trigger.aim - muzzle);
    if (length(way) < 0.5f) return nose;
    const float along = dot(way, nose);
    if (along >= std::cos(cone)) return way;
    const Vec3 aside = way - nose * along;
    if (length(aside) < 1e-4f) return nose;
    return nose * std::cos(cone) + normalize(aside) * std::sin(cone);
}

// Gunboats, cruisers and battleships: their turrets fire by themselves and to every side, whatever the ship does.
bool warship(const ShipSpec& spec) {
    return spec.type == "gunboat" || spec.type == "cruiser" || spec.type == "capital";
}

bool big(const ShipSpec& spec) {  // what turrets fire at
    return warship(spec) || spec.type == "solar";
}

// How far along the segment (0..1) it comes within `radius` of the origin, -1 if it does not.
float enters(Vec3 from, Vec3 to, float radius) {
    const Vec3 way = to - from;
    const float far = dot(way, way);
    const float at = far > 0 ? std::max(0.0f, std::min(1.0f, -dot(from, way) / far)) : 0.0f;
    return length(from + way * at) <= radius ? at : -1;
}

bool wants(const Trigger& trigger, Weapon kind) {
    switch (kind) {
        case Weapon::Gun:
            return trigger.fire;
        case Weapon::Missile:
            return trigger.missile;
        case Weapon::Torpedo:
            return trigger.torpedo;
        case Weapon::Mine:
            return trigger.mine;
        case Weapon::Countermeasure:
            return trigger.counter;
    }
    return false;
}

void recharge(Fighter& own) {
    const ShieldStats& shield = own.spec.shield;
    float draw = 0;
    if (shield.capacity > 0 && own.shield_down > 0) {
        own.shield_down -= kTick;
        draw = shield.rebuild_draw;
        if (own.shield_down <= 0) own.shield = shield.capacity * shield.offline_threshold;
    } else if (shield.capacity > 0) {
        own.shield = std::min(shield.capacity, own.shield + shield.regeneration * kTick);
        draw = shield.constant_draw;
    }
    const float energy = own.energy + (own.spec.power.recharge - draw) * kTick;
    own.energy = std::max(0.0f, std::min(own.spec.power.capacity, energy));
}

}  // namespace

Engagement engagement_of(const Fighter& own, const Fighter& target) {
    const GunArch* gun = main_gun(own.spec);
    Engagement engagement;
    engagement.own = own.ship;
    engagement.flight = own.spec.flight;
    engagement.target = target.ship;
    engagement.target_radius = target.spec.radius;
    engagement.shot_speed = gun ? gun->muzzle_velocity : 0;
    engagement.range = gun ? gun->range() : 0;
    engagement.breaking = own.breaking;
    return engagement;
}

int Battle::add(const ShipSpec& spec, int side, const ShipState& state) {
    const int id = next_id_++;
    Fighter& own = fighters_[id];
    own.spec = spec;
    own.side = side;
    own.ship = state;
    own.ready.assign(spec.guns.size(), 0);
    own.cloaked = spec.cloak;
    restore(id);
    return id;
}

void Battle::remove(int id) {
    fighters_.erase(id);
}

void Battle::clear() {
    fighters_.clear();
    views_.clear();
    shots_.clear();
    events_.clear();
    most_ = -1;
}

void Battle::clear_shots() {
    shots_.clear();
}

Fighter* Battle::fighter(int id) {
    const auto found = fighters_.find(id);
    return found == fighters_.end() ? nullptr : &found->second;
}

const Fighter* Battle::find(int id) const {
    const auto found = fighters_.find(id);
    return found == fighters_.end() ? nullptr : &found->second;
}

void Battle::restore(int id) {
    if (Fighter* own = fighter(id)) {
        own->hull = own->spec.hull;
        own->shield = own->spec.shield.capacity;
        own->energy = own->spec.power.capacity;
        own->shield_down = 0;
        own->alive = true;
        // ponytail: kits come back with the ship; refill only by trade once the dealer sells them.
        own->repairs = own->spec.repairs;
        own->batteries = own->spec.batteries;
        own->ammo = own->spec.ammo;
    }
}

void Battle::order(int id, const Orders& orders) {
    if (Fighter* own = fighter(id)) {
        own->orders = orders;
        own->breaking = false;
    }
}

void Battle::attack(int id, int target) {
    order(id, {Task::Attack, target, {}});
}

void Battle::go_to(int id, Vec3 point) {
    order(id, {Task::Goto, 0, point});
}

void Battle::fly_inside(int id) {
    if (Fighter* own = fighter(id)) own->external = false;
}

void Battle::follow(int id, int leader, Vec3 offset) {
    order(id, {Task::Formation, leader, offset});
}

void Battle::idle(int id) {
    order(id, {});
}

void Battle::fly_outside(int id) {
    if (Fighter* own = fighter(id)) own->external = true;
}

void Battle::set_state(int id, const ShipState& state) {
    if (Fighter* own = fighter(id)) own->ship = state;
}

void Battle::set_trigger(int id, const Trigger& trigger) {
    if (Fighter* own = fighter(id)) own->helm.trigger = trigger;
}

void Battle::set_preferences(int id, const Preferences& prefers) {
    if (Fighter* own = fighter(id)) own->prefers = prefers;
}

void Battle::protect(int id, float floor, bool player_passes) {
    if (Fighter* own = fighter(id)) {
        own->floor = std::max(0.0f, std::min(1.0f, floor));
        own->player_passes = player_passes;
    }
}

void Battle::limit_attackers(int id, int most) {
    limited_ = id;
    most_ = most;
}

bool Battle::crowded_out(int id, const Fighter& own) const {
    if (most_ < 0 || own.orders.other != limited_) return false;
    const Vec3 at = find(limited_)->ship.position;
    const float far = length(own.ship.position - at);
    int closer = 0;
    for (const auto& entry : fighters_) {
        const Fighter& other = entry.second;
        if (entry.first == id || !other.alive || other.external) continue;
        if (other.orders.task != Task::Attack || other.orders.other != limited_) continue;
        const float there = length(other.ship.position - at);
        if (there < far || (there == far && entry.first < id)) ++closer;
    }
    return closer >= most_;
}

void Battle::set_hostile(int of, int toward, bool hostile) {
    views_[{of, toward}] = hostile;
}

void Battle::set_cloaked(int id, bool cloaked) {
    if (Fighter* own = fighter(id)) own->cloaked = cloaked;
}

void Battle::set_hull(int id, float hull) {
    if (Fighter* own = fighter(id); own && hull > 0) own->hull = own->spec.hull = hull;
}

void Battle::heal(int id, float share) {
    Fighter* own = fighter(id);
    if (!own || !own->alive) return;
    own->hull = std::max(own->spec.hull * 0.01f, std::min(own->spec.hull, own->hull + share * own->spec.hull));
}

bool Battle::use_repair_kit(int id) {
    Fighter* own = fighter(id);
    if (!own || !own->alive || own->repairs <= 0 || own->hull >= own->spec.hull) return false;
    --own->repairs;
    own->hull = std::min(own->spec.hull, own->hull + own->spec.repair_hull);
    return true;
}

bool Battle::use_battery(int id) {
    Fighter* own = fighter(id);
    if (!own || !own->alive || own->batteries <= 0 || own->shield >= own->spec.shield.capacity) return false;
    --own->batteries;
    own->shield = std::min(own->spec.shield.capacity, own->shield + own->spec.battery_shield);
    own->shield_down = 0;
    return true;
}

bool Battle::hostile(int a, int b) const {
    const Fighter* one = find(a);
    const Fighter* other = find(b);
    if (!one || !other || one->cloaked || other->cloaked) return false;
    const auto view = views_.find({a, b});
    if (view != views_.end()) return view->second;
    return one->side != other->side && one->side != kNeutral && other->side != kNeutral;
}

int Battle::nearest_of(int id, const std::string& type, float reach) const {
    const Fighter* own = find(id);
    if (!own) return 0;
    int best = 0;
    float near = reach;
    for (const auto& entry : fighters_) {
        if (!entry.second.alive || !hostile(id, entry.first)) continue;
        if (!type.empty() && type != "anything" && entry.second.spec.type != type) continue;
        const float distance = length(entry.second.ship.position - own->ship.position);
        if (best ? distance >= near : distance > near) continue;
        best = entry.first;
        near = distance;
    }
    return best;
}

int Battle::nearest_enemy(int id) const {
    return nearest_of(id, "", std::numeric_limits<float>::max());
}

// ponytail: of the preferences only this much is read: a transport waits while there is something its list ranks
// higher. Following the whole list got Juni killed in M05 and kept M07 from ending (FRL-5259).
int Battle::pick_enemy(int id) const {
    const int near = nearest_enemy(id);
    if (!near || find(near)->spec.type != "transport") return near;
    for (const auto& wanted : find(id)->prefers) {
        if (wanted.first == "transport") break;
        if (const int found = nearest_of(id, wanted.first, wanted.second)) return found;
    }
    return near;
}

std::vector<BattleEvent> Battle::take_events() {
    std::vector<BattleEvent> events;
    events.swap(events_);
    return events;
}

Helm Battle::fight(int id, Fighter& own) const {
    const Fighter* target = find(own.orders.other);
    if (!target || !target->alive || target->cloaked || own.cloaked) {
        own.orders.other = pick_enemy(id);
        own.breaking = false;
        target = find(own.orders.other);
    }
    if (!target) {
        own.orders = {};
        return {};
    }
    AttackRun run = attack_run(engagement_of(own, *target));
    own.breaking = run.breaking;

    const double phase = time() + id * 0.7;
    run.helm.trigger.fire = run.helm.trigger.fire && std::fmod(phase, kBurst + kPause) < kBurst;
    const float reach = target->spec.radius * kWobble;
    order_launches(id, own, run.helm.trigger);
    if (crowded_out(id, own)) {
        run.helm.trigger.fire = run.helm.trigger.missile = run.helm.trigger.torpedo = false;
        run.helm.trigger.mine = false;  // countermeasures stay: they only defend
    }
    run.helm.trigger.aim = run.helm.trigger.aim + Vec3{static_cast<float>(std::sin(phase * 2.3)),
                                                       static_cast<float>(std::sin(phase * 3.1)),
                                                       static_cast<float>(std::cos(phase * 1.7))} *
                                                      reach;
    return run.helm;
}

Helm Battle::think(int id, Fighter& own) const {
    Helm helm;
    if (own.orders.task == Task::Attack) return fight(id, own);
    if (own.orders.task == Task::Goto) {
        const float arrive = own.orders.arrive;
        helm.controls = fly_towards(own.ship, own.spec.flight, own.orders.point, arrive);
        const float far = length(own.orders.point - own.ship.position);
        if (!own.orders.cruise && far > arrive) {
            helm.controls.toggle_cruise = own.ship.cruise >= 0;  // off
            helm.controls.throttle = 1;
        }
        if (far <= arrive) own.orders = {};
        return helm;
    }
    if (own.orders.task == Task::Formation) {
        const Fighter* leader = find(own.orders.other);
        if (leader && leader->alive) {
            helm.controls = keep_station(own.ship, own.spec.flight, leader->ship, own.orders.point);
            return helm;
        }
        own.orders = {};
    }
    helm.controls.throttle = -1;  // comes to a halt
    return helm;
}

// ponytail: turrets engage warships and bases only, all on one target, without pause. Firing at fighters too they
// shot the player or the escort out of M06, M09, M10 and M12. One target per turret with its firing arc and the
// [GunBlock]'s auto_turret_* times when turret fights must be right.
void Battle::man_turrets(int id, Fighter& own) const {
    own.helm.trigger = {};
    const Fighter* target = nullptr;
    for (const auto& entry : fighters_) {  // the nearest of them
        if (!entry.second.alive || !big(entry.second.spec) || !hostile(id, entry.first)) continue;
        if (!target ||
            length(entry.second.ship.position - own.ship.position) < length(target->ship.position - own.ship.position))
            target = &entry.second;
    }
    for (const auto& wanted : own.prefers) {  // unless the pilot names a kind first (the station before the cruiser)
        const Fighter* named = find(nearest_of(id, wanted.first, wanted.second));
        if (!named || !big(named->spec)) continue;
        target = named;
        break;
    }
    if (!target) return;
    float reach = 0, speed = 0;
    for (const GunMount& mount : own.spec.guns) {
        const float far = mount.gun.muzzle_velocity * static_cast<float>(mount.gun.lifetime);
        if (mount.gun.kind != Weapon::Gun || far <= reach) continue;
        speed = mount.gun.muzzle_velocity;
        reach = far;
    }
    if (length(target->ship.position - own.ship.position) - target->spec.radius > reach) return;
    own.helm.trigger.fire = true;
    own.helm.trigger.aim = lead_point(own.ship, target->ship, speed);
}

void Battle::launch(int id, Fighter& own, size_t mount) {
    const GunArch& gun = own.spec.guns[mount].gun;
    const Vec3 muzzle = muzzle_of(own, mount);
    const Vec3 nose = forward_of(own.ship);
    Shot shot;
    shot.id = next_shot_++;
    shot.owner = id;
    shot.mount = mount;
    shot.kind = gun.kind;
    shot.position = muzzle;
    // Assumed: mines and countermeasures are dropped backwards, missiles leave along the nose and turn themselves.
    Vec3 way = gun_direction(own, muzzle, rules_.gun_cone);
    if (gun.kind == Weapon::Gun && warship(own.spec)) way = normalize(own.helm.trigger.aim - muzzle);
    if (gun.kind == Weapon::Missile || gun.kind == Weapon::Torpedo) way = nose;
    if (gun.kind == Weapon::Mine || gun.kind == Weapon::Countermeasure) way = nose * -1.0f;
    shot.velocity = way * gun.muzzle_velocity + own.ship.velocity;
    shot.lifetime = gun.lifetime;
    shot.hull_damage = gun.hull_damage;
    shot.energy_damage = gun.energy_damage;
    shot.weapon_type = gun.weapon_type;
    shot.projectile_effect = gun.projectile_effect;
    shot.hit_effect = gun.hit_effect;
    if (gun.kind != Weapon::Gun) shot.gun = gun;
    if (gun.seeks) shot.target = lock_for(id, own, gun);
    shots_.push_back(std::move(shot));
    events_.push_back({BattleEvent::Type::Fired, id, 0, muzzle, own.spec.guns[mount].weapon, gun.flash_effect, false});
}

void Battle::shoot(int id, Fighter& own) {
    // Assumption: no gun fires while the cruise engine is on, as players know it from the original.
    if (own.ship.cruise >= 0) return;
    const double now = time();
    for (size_t i = 0; i < own.spec.guns.size(); ++i) {
        const GunArch& gun = own.spec.guns[i].gun;
        // A launcher or dropper only goes off on its own key; a gun that only works with ammunition never does.
        const bool launcher = gun.kind != Weapon::Gun;
        if (!wants(own.helm.trigger, gun.kind) || (gun.needs_ammo && !launcher) || now < own.ready[i] - 1e-6) continue;
        // Counted from the last time it was ready, so that the rate holds although shots leave on ticks.
        own.ready[i] = std::max(own.ready[i], now - kTick) + gun.refire_delay;
        int* left = launcher ? &own.ammo[gun.ammo] : nullptr;
        if (own.energy < gun.power_usage || (left && *left <= 0)) {
            events_.push_back({BattleEvent::Type::Empty, id, 0, muzzle_of(own, i), own.spec.guns[i].weapon, "", false});
            continue;
        }
        own.energy -= gun.power_usage;
        if (left) --*left;
        launch(id, own, i);
    }
}

int Battle::struck(const Shot& shot, Vec3 to) const {
    int hit = 0;
    float first = 2;
    for (const auto& entry : fighters_) {
        const Fighter& target = entry.second;
        if (entry.first == shot.owner || !target.alive || target.cloaked) continue;
        // Seen from the target, which has moved in this tick too.
        const Vec3 from = shot.position - target.ship.position + target.ship.velocity * kTick;
        const Vec3 there = to - target.ship.position;
        const float at = target.spec.solids ? enters(*target.spec.solids, unturn_direction(target.ship.rotation, from),
                                                     unturn_direction(target.ship.rotation, there))
                                            : enters(from, there, target.spec.radius);
        if (at < 0 || at >= first) continue;
        first = at;
        hit = entry.first;
    }
    return hit;
}

void Battle::damage(int id, const Shot& shot, Vec3 at) {
    Fighter& target = fighters_.at(id);
    const ShieldStats& shield = target.spec.shield;
    const bool shielded = shield.capacity > 0 && target.shield > 0 && target.shield_down <= 0;
    events_.push_back({BattleEvent::Type::Hit, id, shot.owner, at, "", shot.hit_effect, shielded});
    if (shielded) {
        // Assumption: energy damage goes to the shield, a gun without it takes the share of its hull damage.
        const float base = shot.energy_damage > 0 ? shot.energy_damage : shot.hull_damage * rules_.hull_to_shield;
        target.shield -= base * rules_.modifier(shot.weapon_type, shield.type);
        if (target.shield > 0) return;
        target.shield = 0;
        target.shield_down = shield.rebuild_delay;
        return;
    }
    const auto shooter = fighters_.find(shot.owner);
    const bool passes = target.player_passes && shooter != fighters_.end() && shooter->second.external;
    const float floor = passes ? 0 : target.floor * target.spec.hull;
    // A ship already below its floor stays where it is.
    target.hull = std::max(target.hull - shot.hull_damage, std::min(target.hull, floor));
    if (target.hull > 0) return;
    target.hull = 0;
    target.alive = false;
    events_.push_back(
        {BattleEvent::Type::Destroyed, id, shot.owner, target.ship.position, "", target.spec.explosion_effect, false});
}

void Battle::move_shots() {
    std::vector<Shot> flying;
    flying.reserve(shots_.size());
    for (Shot& shot : shots_) {
        if (shot.kind != Weapon::Gun) steer(shot);
        const Vec3 to = shot.position + shot.velocity * kTick;
        if (strike(shot, to)) continue;
        shot.position = to;
        shot.age += kTick;
        if (shot.age < shot.lifetime) flying.push_back(std::move(shot));
    }
    shots_.swap(flying);
}

void Battle::step() {
    ++ticks_;
    // All pilots look before anybody moves, so the order of the ships does not matter.
    for (auto& entry : fighters_) {
        Fighter& own = entry.second;
        if (own.alive && !own.external) {
            own.helm = think(entry.first, own);
            if (warship(own.spec)) man_turrets(entry.first, own);
        }
    }
    for (auto& entry : fighters_) {
        Fighter& own = entry.second;
        if (!own.alive) continue;
        if (!own.external) fly(own.ship, own.helm.controls, own.spec.flight);
        recharge(own);
    }
    for (auto& entry : fighters_)
        if (entry.second.alive) shoot(entry.first, entry.second);
    move_shots();
}

void Battle::shape_all(const std::function<void(ShipSpec&)>& shape) {
    for (auto& entry : fighters_) shape(entry.second.spec);
}

void Battle::io(Archive& a) {
    a(fighters_, views_, shots_, events_, next_id_, next_shot_, limited_, most_, ticks_);
}

}  // namespace fl
