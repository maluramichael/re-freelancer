#include "game/battle.h"

#include "game/state_io.h"

#include <algorithm>
#include <limits>

namespace fl {
namespace {

// Aim error of a pilot whose data gives no cone, in radii of the target.
constexpr float kWobble = 1.0f;

constexpr int kChoicePause = 60;  // ticks: a pilot looks once a second whether to go for somebody else

// Stands for one shooter in one tick, the same on every run, so that a fight stays repeatable.
std::uint32_t seed_of(long long tick, int id) {
    return static_cast<std::uint32_t>(tick) * 0x9E3779B1u + static_cast<std::uint32_t>(id) * 0x85EBCA77u;
}

// The `which`th number in 0..1 of a seed.
float chance(std::uint32_t seed, int which) {
    std::uint32_t x = seed + static_cast<std::uint32_t>(which) * 0xC2B2AE3Du;
    x = (x ^ (x >> 16)) * 0x7FEB352Du;
    x = (x ^ (x >> 15)) * 0x846CA68Bu;
    return static_cast<float>((x ^ (x >> 16)) >> 8) / 16777216.0f;
}

// Turns the aim point away from the gunner's line of sight by `angle` degrees, to a side the seed chooses.
Vec3 off_by(Vec3 from, Vec3 aim, float angle, std::uint32_t seed) {
    const Vec3 way = aim - from;
    const float distance = length(way);
    if (distance < 1) return aim;
    const Vec3 ahead = way * (1 / distance);
    const Vec3 side = normalize(cross(ahead, std::fabs(ahead.y) < 0.9f ? Vec3{0, 1, 0} : Vec3{1, 0, 0}));
    const Vec3 up = cross(side, ahead);
    const float off = distance * std::tan(angle * 0.0174533f);
    const float turn = 6.2831853f * chance(seed, 1);
    return aim + (side * std::cos(turn) + up * std::sin(turn)) * off;
}

// The same by up to `cone` degrees, spread evenly over the cone.
// ponytail: of ships gun_fire_accuracy_power and _npc are not used, only the turrets of a station do.
Vec3 scattered(Vec3 from, Vec3 aim, float cone, std::uint32_t seed) {
    return off_by(from, aim, cone * std::sqrt(chance(seed, 0)), seed);
}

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

// Whether the turret can turn and lift its barrel towards the point.
bool turret_sees(const Fighter& own, const GunMount& mount, Vec3 point) {
    const Vec3 way = unturn_direction(own.ship.rotation, point - own.ship.position) - mount.muzzle;
    const Vec3 there = unturn_direction(mount.seat, way);
    const float yaw = std::atan2(-there.x, -there.z);
    const float lift = std::atan2(there.y, std::sqrt(there.x * there.x + there.z * there.z));
    return lift >= mount.lift_low && yaw >= mount.turn_low && yaw <= mount.turn_high;
}

// Whether a pilot with this list shoots at such a ship at all; without a list at every one.
bool on_the_list(const Preferences& prefers, const std::string& type) {
    return prefers.empty() || std::any_of(prefers.begin(), prefers.end(), [&type](const auto& wanted) {
               return wanted.first == "anything" || wanted.first == type;
           });
}

// How far along the segment (0..1) it comes within `radius` of the origin, -1 if it does not.
float enters(Vec3 from, Vec3 to, float radius) {
    const Vec3 way = to - from;
    const float length_squared = dot(way, way);
    const float at = length_squared > 0 ? std::max(0.0f, std::min(1.0f, -dot(from, way) / length_squared)) : 0.0f;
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

// Uses as many of `stock` as it takes to bring `value` to `full`, each worth `each`. For a rest of less than a
// twentieth of one no further one is used, as in the original (docs/original.md).
bool fill_up(float& value, float full, float each, int& stock) {
    if (each <= 0 || value >= full) return false;
    const float missing = (full - value) / each;
    int used = static_cast<int>(missing);
    if (missing - static_cast<float>(used) > 0.05f) ++used;
    used = std::min(used, stock);
    if (used <= 0) return false;
    stock -= used;
    value = std::min(full, value + static_cast<float>(used) * each);
    return true;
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

// How far the turrets of a solar fire: as far as its guns, as its pilot lets them.
float turret_range(const Fighter& own) {
    float range = 0, launch_range = 0;
    for (const GunMount& mount : own.spec.guns) {
        if (mount.gun.kind == Weapon::Gun) range = std::max(range, mount.gun.range());
        launch_range = std::max(launch_range, mount.gun.range());
    }
    if (range <= 0) range = launch_range;  // assumption: a solar with launchers only reaches as far as they fly
    return range * own.gunnery.reach;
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
    own.cloaking = spec.cloak.fitted;
    own.cloak = own.cloaking ? 1.0f : 0.0f;
    own.repairs = spec.repairs;
    own.batteries = spec.batteries;
    restore(id);
    return id;
}

void Battle::remove(int id) {
    fighters_.erase(id);
    for (auto view = views_.begin(); view != views_.end();) {
        const auto [of, toward] = view->first;
        view = of == id || toward == id ? views_.erase(view) : std::next(view);
    }
}

void Battle::clear() {
    fighters_.clear();
    views_.clear();
    shots_.clear();
    events_.clear();
    clamped_ = 0;
    most_ = kUsualAttackers;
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
        own->ammo = own->spec.ammo;
    }
}

void Battle::set_health(int id, float share) {
    if (Fighter* own = fighter(id)) own->hull = own->spec.hull * share;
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

void Battle::set_player(int id) {
    if (Fighter* own = fighter(id)) {
        own->player = true;
        clamped_ = id;
    }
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

void Battle::lower_shield(int id, bool lowered) {
    if (Fighter* own = fighter(id)) own->shield_lowered = lowered;
}

void Battle::set_trigger(int id, const Trigger& trigger) {
    if (Fighter* own = fighter(id)) own->helm.trigger = trigger;
}

void Battle::set_preferences(int id, const Preferences& prefers) {
    if (Fighter* own = fighter(id)) own->prefers = prefers;
}

void Battle::spare(int id, bool spared) {
    if (Fighter* own = fighter(id)) own->spared = spared;
}

void Battle::protect(int id, float floor, bool player_passes) {
    if (Fighter* own = fighter(id)) {
        own->floor = std::max(0.0f, std::min(1.0f, floor));
        own->player_passes = player_passes;
    }
}

void Battle::set_gunnery(int id, const Gunnery& gunnery) {
    if (Fighter* own = fighter(id)) own->gunnery = gunnery;
}

void Battle::clamp_attackers(int id, int most) {
    clamped_ = id;
    most_ = most;
}

// The second number of the original's clamp (docs/original.md, "Who attacks the player"): one attacker too many goes
// for anybody else in reach of its list. ponytail: the first number (below it they all turn to the player) and the
// order of ship kinds are left out: with them M05, M07 and M08 cannot be flown with the starting ship
// (docs/formate.md).
int Battle::choose_again(int id, const Fighter& own) const {
    if (own.orders.other != clamped_ || id == clamped_) return own.orders.other;
    const auto after_it = std::count_if(fighters_.begin(), fighters_.end(), [this](const auto& entry) {
        const Fighter& ship = entry.second;
        return ship.alive && !ship.external && ship.orders.task == Task::Attack && ship.orders.other == clamped_;
    });
    if (after_it <= most_) return clamped_;
    float reach = own.prefers.empty() ? std::numeric_limits<float>::max() : 0;
    for (const auto& wanted : own.prefers) reach = std::max(reach, wanted.second);
    std::vector<int> others;
    for (const auto& [other, ship] : fighters_) {
        if (other == clamped_ || !ship.alive || !hostile(id, other)) continue;
        if (big(ship.spec) || ship.spec.type == "transport") continue;
        if (length(ship.ship.position - own.ship.position) <= reach) others.push_back(other);
    }
    if (others.empty()) return clamped_;
    const float any = chance(seed_of(ticks_, id), 2) * static_cast<float>(others.size());
    return others[std::min(others.size() - 1, static_cast<size_t>(any))];
}

void Battle::set_hostile(int of, int toward, bool hostile) {
    views_[{of, toward}] = hostile;
}

void Battle::set_cloaked(int id, bool cloaked) {
    Fighter* own = fighter(id);
    if (!own || !own->spec.cloak.fitted || own->cloaking == cloaked) return;
    own->cloaking = cloaked;
    const CloakStats& device = own->spec.cloak;
    events_.push_back({cloaked ? BattleEvent::Type::Vanishing : BattleEvent::Type::Appearing, id, 0, own->ship.position,
                       "", cloaked ? device.vanish_effect : device.appear_effect, false});
}

void Battle::fade(Fighter& own) {
    const float goal = own.cloaking ? 1.0f : 0.0f;
    const double seconds = own.cloaking ? own.spec.cloak.vanish_time : own.spec.cloak.appear_time;
    const float most = seconds > 0 ? static_cast<float>(kTick / seconds) : 1.0f;
    own.cloak += std::clamp(goal - own.cloak, -most, most);
}

void Battle::set_hull(int id, float hull) {
    if (Fighter* own = fighter(id); own && hull > 0) own->hull = own->spec.hull = hull;
}

void Battle::heal(int id, float share) {
    Fighter* own = fighter(id);
    if (!own || !own->alive) return;
    own->hull = std::max(own->spec.hull * 0.01f, std::min(own->spec.hull, own->hull + share * own->spec.hull));
}

void Battle::stock(int id, const ShipSpec& hold) {
    if (Fighter* own = fighter(id)) {
        own->repairs = own->spec.repairs = hold.repairs;
        own->batteries = own->spec.batteries = hold.batteries;
        own->spec.repair_hull = hold.repair_hull;
        own->spec.battery_shield = hold.battery_shield;
        own->ammo = own->spec.ammo = hold.ammo;
    }
}

bool Battle::use_repair_kits(int id) {
    Fighter* own = fighter(id);
    if (!own || !own->alive) return false;
    return fill_up(own->hull, own->spec.hull, own->spec.repair_hull, own->repairs);
}

bool Battle::use_batteries(int id) {
    Fighter* own = fighter(id);
    if (!own || !own->alive) return false;
    if (!fill_up(own->shield, own->spec.shield.capacity, own->spec.battery_shield, own->batteries)) return false;
    own->shield_down = 0;
    return true;
}

bool Battle::hostile(int a, int b) const {
    const Fighter* one = find(a);
    const Fighter* other = find(b);
    if (!one || !other || one->cloaked() || other->cloaked()) return false;
    const auto view = views_.find({a, b});
    if (view != views_.end()) return view->second;
    return one->side != other->side && one->side != kNeutral && other->side != kNeutral;
}

int Battle::nearest_of(int id, const std::string& type, float reach) const {
    const Fighter* own = find(id);
    if (!own) return 0;
    int best = 0;
    float best_distance = reach;
    for (const auto& entry : fighters_) {
        if (!entry.second.alive || !hostile(id, entry.first)) continue;
        if (!type.empty() && type != "anything" && entry.second.spec.type != type) continue;
        const float distance = length(entry.second.ship.position - own->ship.position);
        if (best ? distance >= best_distance : distance > best_distance) continue;
        best = entry.first;
        best_distance = distance;
    }
    return best;
}

int Battle::nearest_enemy(int id) const {
    return nearest_of(id, "", std::numeric_limits<float>::max());
}

// ponytail: of the preferences only this much is read: a transport waits while there is something its list ranks
// higher. Following the whole list got Juni killed in M05 and kept M07 from ending (FRL-5259).
int Battle::pick_enemy(int id) const {
    const int nearest = nearest_enemy(id);
    if (!nearest || find(nearest)->spec.type != "transport") return nearest;
    for (const auto& wanted : find(id)->prefers) {
        if (wanted.first == "transport") break;
        if (const int found = nearest_of(id, wanted.first, wanted.second)) return found;
    }
    return nearest;
}

std::vector<BattleEvent> Battle::take_events() {
    std::vector<BattleEvent> events;
    events.swap(events_);
    return events;
}

// The pilot data counts against the player only: computer ships among themselves shoot as before, else the allies of
// M05, M06 and M08 no longer win their part. How the original tells them apart (accuracy_power_npc) is not known.
static Gunnery gunnery_against(const Fighter& own, const Fighter& target) {
    return target.player ? own.gunnery : Gunnery();
}

// Holds the trigger to the bursts of the pilot.
// ponytail: the *_variance_percent values are not read, the phase offset keeps the ships out of step.
void Battle::open_fire(Trigger& trigger, const Fighter& own, const Fighter& target, int id) const {
    const Gunnery gunnery = gunnery_against(own, target);
    const double cycle = gunnery.burst + gunnery.pause;
    trigger.interval = gunnery.interval;
    trigger.fire = trigger.fire && (cycle <= 0 || std::fmod(time() + id * 0.7, cycle) < gunnery.burst);
}

// Makes the aim as bad as the pilot's.
void Battle::spread(Trigger& trigger, const Fighter& own, const Fighter& target, int id) const {
    const float cone = gunnery_against(own, target).cone;
    if (cone >= 0) {
        trigger.aim = scattered(own.ship.position, trigger.aim, cone, seed_of(ticks_, id));
        return;
    }
    const double phase = time() + id * 0.7;
    trigger.aim =
        trigger.aim + Vec3{static_cast<float>(std::sin(phase * 2.3)), static_cast<float>(std::sin(phase * 3.1)),
                           static_cast<float>(std::cos(phase * 1.7))} *
                          (target.spec.radius * kWobble);
}

Helm Battle::fight(int id, Fighter& own) const {
    const Fighter* target = find(own.orders.other);
    if (!target || !target->alive || target->cloaked() || own.cloaked()) {
        own.orders.other = pick_enemy(id);
        own.breaking = false;
        target = find(own.orders.other);
    }
    if (!target) {
        own.orders = {};
        return {};
    }
    if ((ticks_ + id) % kChoicePause == 0) {
        const int next = choose_again(id, own);
        if (next != own.orders.other && find(next)) {
            own.orders.other = next;
            own.breaking = false;
            target = find(next);
        }
    }
    AttackRun run = attack_run(engagement_of(own, *target));
    own.breaking = run.breaking;

    open_fire(run.helm.trigger, own, *target, id);
    order_launches(id, own, run.helm.trigger);
    spread(run.helm.trigger, own, *target, id);
    return run.helm;
}

Helm Battle::think(int id, Fighter& own) const {
    Helm helm;
    if (own.orders.task == Task::Attack) return fight(id, own);
    if (own.orders.task == Task::Goto) {
        const float arrive = own.orders.arrive;
        helm.controls = fly_towards(own.ship, own.spec.flight, own.orders.point, arrive);
        const float distance = length(own.orders.point - own.ship.position);
        if (!own.orders.cruise && distance > arrive) {
            helm.controls.toggle_cruise = own.ship.cruise >= 0;  // off
            helm.controls.throttle = 1;
        }
        if (distance <= arrive) own.orders = {};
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
        const float range = mount.gun.muzzle_velocity * static_cast<float>(mount.gun.lifetime);
        if (mount.gun.kind != Weapon::Gun || range <= reach) continue;
        speed = mount.gun.muzzle_velocity;
        reach = range;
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
    if (gun.kind == Weapon::Gun && big(own.spec)) way = normalize(own.helm.trigger.aim - muzzle);
    if (gun.kind == Weapon::Missile || gun.kind == Weapon::Torpedo)
        way = own.spec.type == "solar" ? normalize(own.helm.trigger.aim - muzzle) : nose;  // out of the turret's barrel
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
        const double wait = launcher ? gun.refire_delay : std::max<double>(gun.refire_delay, own.helm.trigger.interval);
        own.ready[i] = std::max(own.ready[i], now - kTick) + wait;
        int* left = launcher && gun.needs_ammo ? &own.ammo[gun.ammo] : nullptr;
        if (own.energy < gun.power_usage || (left && *left <= 0)) {
            events_.push_back({BattleEvent::Type::Empty, id, 0, muzzle_of(own, i), own.spec.guns[i].weapon, "", false});
            continue;
        }
        own.energy -= gun.power_usage;
        if (left) --*left;
        launch(id, own, i);
    }
}

// The enemies the turrets of a solar may fire at, by distance from its hull, the nearest first.
std::vector<std::pair<float, int>> Battle::enemies_in_reach(int id, const Fighter& own, float range) const {
    std::vector<std::pair<float, int>> in_reach;
    for (const auto& [other, ship] : fighters_) {
        const float distance = length(ship.ship.position - own.ship.position) - own.spec.radius;
        if (distance <= range && ship.alive && hostile(id, other) && on_the_list(own.prefers, ship.spec.type))
            in_reach.emplace_back(distance, other);
    }
    std::sort(in_reach.begin(), in_reach.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    return in_reach;
}

// As in the original (docs/original.md, "Turrets of a station"): every turret takes the nearest enemy it can turn to.
// Guns fire in the bursts of the pilot; a missile turret waits the pilot's missile interval instead, and only the guns
// set the firing range. ponytail: chosen at every shot instead of once a second, the gun values without their
// variance. The aim kept for the picture is one for all turrets.
void Battle::shoot_turrets(int id, Fighter& own) {
    own.helm.trigger = {};
    const float range = turret_range(own);
    const std::vector<std::pair<float, int>> in_reach = enemies_in_reach(id, own, range);
    if (in_reach.empty()) return;
    const double now = time(), cycle = own.gunnery.turret_burst + own.gunnery.turret_pause;
    for (size_t i = 0; i < own.spec.guns.size(); ++i) {
        const GunMount& mount = own.spec.guns[i];
        const bool gun = mount.gun.kind == Weapon::Gun;
        // Launchers that need ammunition are not automatic turrets (wrecks carry them), they stay silent.
        if (mount.gun.needs_ammo || now < own.ready[i] - 1e-6) continue;
        const double phase = id * 0.7 + static_cast<double>(i) * 0.37;  // the turrets are out of step
        if (gun && cycle > 0 && std::fmod(now + phase, cycle) >= own.gunnery.turret_burst) continue;
        const Vec3 muzzle = muzzle_of(own, i);
        const auto found = std::find_if(in_reach.begin(), in_reach.end(), [&](const auto& entry) {
            const Vec3 place = find(entry.second)->ship.position;
            return length(place - muzzle) <= range && turret_sees(own, mount, place);
        });
        if (found == in_reach.end() || own.energy < mount.gun.power_usage) continue;
        const Fighter& target = *find(found->second);
        ShipState barrel = own.ship;
        barrel.position = muzzle;
        const std::uint32_t seed = seed_of(ticks_, id * 64 + static_cast<int>(i));
        const float power = target.player ? own.gunnery.spread : own.gunnery.npc_spread;
        own.helm.trigger.aim = off_by(muzzle, lead_point(barrel, target.ship, mount.gun.muzzle_velocity),
                                      std::max(0.0f, own.gunnery.cone) * std::pow(chance(seed, 0), power), seed);
        const float wait =
            gun ? own.gunnery.turret_interval
                : own.gunnery.missile_interval * (1 + own.gunnery.missile_variance * (2 * chance(seed, 7) - 1));
        own.ready[i] = std::max(own.ready[i], now - kTick) + std::max<double>(mount.gun.refire_delay, wait);
        own.energy -= mount.gun.power_usage;
        own.helm.trigger.target = found->second;
        launch(id, own, i);
    }
    own.helm.trigger.aim = find(in_reach.front().second)->ship.position;
}

int Battle::struck(const Shot& shot, Vec3 to) const {
    int hit = 0;
    float first = 2;
    for (const auto& entry : fighters_) {
        const Fighter& target = entry.second;
        if (entry.first == shot.owner || !target.alive || target.cloaked()) continue;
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
    const bool shielded = shield.capacity > 0 && target.shield > 0 && target.shield_down <= 0 && !target.shield_lowered;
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
    const bool passes = target.player_passes && shooter != fighters_.end() && shooter->second.player;
    const float floor = target.spared ? target.hull : passes ? 0 : target.floor * target.spec.hull;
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
    for (auto& entry : fighters_) fade(entry.second);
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
        if (entry.second.alive) {
            if (entry.second.spec.type == "solar")
                shoot_turrets(entry.first, entry.second);
            else
                shoot(entry.first, entry.second);
        }
    move_shots();
}

void Battle::shape_all(const std::function<void(ShipSpec&)>& shape) {
    for (auto& entry : fighters_) shape(entry.second.spec);
}

void Battle::io(Archive& a) {
    a(fighters_, views_, shots_, events_, next_id_, next_shot_, clamped_, most_, ticks_);
}

}  // namespace fl
