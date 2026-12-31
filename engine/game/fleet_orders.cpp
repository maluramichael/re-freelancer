// What a ship of a mission does in one tick: ride a lane, follow its leader, fight, or carry out its order list.
#include <algorithm>

#include "core/text.h"
#include "game/fleet.h"

namespace fl {
namespace {

constexpr float kEngage = 2500;    // a fighter goes for an enemy this close
constexpr float kLetGo = 4000;     // and gives up beyond this
constexpr float kBeyond = 1000;    // how far past its leash an enemy may be
constexpr float kNear = 60;        // of a point without a range
constexpr float kRingReach = 300;  // this close to a ring the lane takes over
constexpr float kDockReach = 300;  // beyond the radius of a dock

bool moves(const MissionOrder& order) {
    return order.kind == MissionOrderKind::GotoPoint || order.kind == MissionOrderKind::GotoShip ||
           order.kind == MissionOrderKind::GotoSpline || order.kind == MissionOrderKind::Dock ||
           order.kind == MissionOrderKind::Follow || order.kind == MissionOrderKind::BreakFormation ||
           order.kind == MissionOrderKind::FollowPlayer;
}

// Flying somewhere and waiting; everything else is done the moment it is read.
bool takes_time(const MissionOrder& order) {
    return order.kind == MissionOrderKind::GotoPoint || order.kind == MissionOrderKind::GotoShip ||
           order.kind == MissionOrderKind::GotoSpline || order.kind == MissionOrderKind::Dock ||
           order.kind == MissionOrderKind::Delay;
}

}  // namespace

// The player has no orders to carry out (the player does what the player does), but who follows the player is the
// story's: a list names the ships that join.
void Fleet::give_to_player(const MissionOrderList& orders) {
    for (const MissionOrder& order : orders.orders)
        if (order.kind == MissionOrderKind::FollowPlayer) follow_player(order);
}

void Fleet::give(const std::string& name, const MissionOrderList& orders) {
    if (same_name(name, "Player")) {
        give_to_player(orders);
        return;
    }
    Member* own = member(name);
    if (!own) return;
    own->orders = orders.orders;
    own->at = own->point = 0;
    own->until = -1;
    own->engaged = false;
    own->provoked = false;
    own->ordered = true;
    own->leash = 0;
    if (std::any_of(orders.orders.begin(), orders.orders.end(), moves)) own->leader.clear();
    skirmish_.battle().idle(own->id);
    // At once, not with the next tick: a list given right after this one must not undo a new formation.
    std::vector<MissionEvent> none;
    for (; own->at < own->orders.size() && !takes_time(own->orders[own->at]); ++own->at) {
        const MissionOrder order = own->orders[own->at];
        carry_out(*own, order, none);
    }
}

const std::string& Fleet::ring_name(int thing) const {
    return space_.sector().things[static_cast<size_t>(thing)].object.nickname;
}

void Fleet::fly_member(Member& own, std::vector<MissionEvent>& events) {
    if (!own.leader.empty()) follow_lane(own, events);
    if (own.riding) {
        ride(own, events);
        return;
    }
    // A wait runs out for a ship that follows too; else it would hold its fire for good (M03: Juni).
    if (!own.leader.empty() && own.at < own.orders.size() && own.orders[own.at].kind == MissionOrderKind::Delay &&
        carry_out(own, own.orders[own.at], events)) {
        ++own.at;
        own.until = -1;
    }
    if (engage(own, *skirmish_.battle().find(own.id))) return;
    if (own.leader.empty()) {
        run_orders(own, events);
        return;
    }
    const int leader = id(own.leader);
    if (!leader) {
        own.leader.clear();
        skirmish_.battle().idle(own.id);
        return;
    }
    skirmish_.battle().follow(own.id, leader, own.offset);
}

void Fleet::board(Member& own, const LaneRide& ride, std::vector<MissionEvent>& events) {
    own.ride = ride;
    own.riding = true;
    own.engaged = false;
    skirmish_.battle().fly_outside(own.id);
    skirmish_.battle().set_trigger(own.id, {});
    events.push_back({MissionEvent::Type::LaneEntered, own.name, ring_name(ride.from), ring_name(ride.ring)});
}

// ponytail: whoever follows boards in the same moment as its leader, from wherever it is.
void Fleet::follow_lane(Member& own, std::vector<MissionEvent>& events) {
    LaneRide lead;
    const bool rides = riding(own.leader, lead);
    if (rides && !own.leader_rode && !own.riding) board(own, lead, events);
    own.leader_rode = rides;
}

void Fleet::ride(Member& own, std::vector<MissionEvent>& events) {
    ShipState state = skirmish_.battle().find(own.id)->ship;
    const LaneStep step = ride_lane(space_.sector(), space_.broken_rings(), own.ride, state);
    skirmish_.battle().set_state(own.id, state);
    for (size_t i = 0; i < step.passed.size(); ++i) {
        const int ring = step.passed[i];
        if (step.left && i + 1 == step.passed.size()) {
            events.push_back({MissionEvent::Type::LaneLeft, own.name, ring_name(own.ride.from), ring_name(ring)});
            own.riding = false;
            skirmish_.battle().fly_inside(own.id);
            skirmish_.battle().idle(own.id);
        } else {
            const int next = ring_after(space_.sector(), ring, own.ride.way);
            events.push_back({MissionEvent::Type::LaneEntered, own.name, ring_name(ring), ring_name(next)});
        }
    }
}

// ponytail: assumed, the files do not say: a ship that was never given an order list, or is in an order of Delay, holds
// its fire until it is hit; a wingman does as its leader. Else the pirates of M01b would sink the prison ship at once.
bool Fleet::waits(const Member& own) const {
    if (own.provoked) return false;
    if (own.at < own.orders.size() && own.orders[own.at].kind == MissionOrderKind::Delay) return true;
    if (own.ordered) return false;
    const Member* leader = own.leader.empty() ? nullptr : member(own.leader);
    return !leader || waits(*leader);
}

// Whether the ship goes for that enemy: near enough, within its leash, and not at a place the player it follows has
// left.
bool Fleet::within_reach(const Member& own, const Fighter& fighter, const Fighter& enemy) const {
    const Vec3 at = enemy.ship.position;
    const bool in_range = length(at - fighter.ship.position) <= (own.engaged ? kLetGo : kEngage);
    if (!in_range) return false;
    Vec3 anchor = own.anchor;
    if (!own.anchor_name.empty()) position(own.anchor_name, anchor);
    if (own.leash > 0 && length(at - anchor) > own.leash + kBeyond) return false;
    // Assumed: who follows the player does not stay behind at a platform or station the player has left. Else Juni
    // hammers for ever at an armoured platform of M11 and never comes to the rendezvous.
    Vec3 led;
    const bool left_behind = enemy.spec.type == "solar" && same_name(own.leader, "Player") &&
                             position(own.leader, led) && length(led - fighter.ship.position) > kLetGo;
    return !left_behind;
}

bool Fleet::engage(Member& own, const Fighter& fighter) {
    Battle& battle = skirmish_.battle();
    const int enemy =
        own.warrior && !own.always && !waits(own) && !fighter.spec.guns.empty() ? battle.nearest_enemy(own.id) : 0;
    const bool fight = enemy != 0 && within_reach(own, fighter, *battle.find(enemy));
    if (fight && (!own.engaged || fighter.orders.task != Task::Attack))
        battle.attack(own.id, battle.pick_enemy(own.id));
    if (!fight && own.engaged) battle.idle(own.id);
    own.engaged = fight;
    return fight;
}

void Fleet::run_orders(Member& own, std::vector<MissionEvent>& events) {
    while (own.at < own.orders.size()) {
        const MissionOrder order = own.orders[own.at];
        if (!carry_out(own, order, events)) return;
        ++own.at;
        own.point = 0;
        own.until = -1;
    }
    // Nothing left to do: back inside the leash.
    Vec3 anchor = own.anchor;
    if (!own.anchor_name.empty() && !position(own.anchor_name, anchor)) return;
    const Fighter* fighter = skirmish_.battle().find(own.id);
    if (own.leash > 0 && length(anchor - fighter->ship.position) > own.leash) skirmish_.battle().go_to(own.id, anchor);
}

// true when the order is done and the next one is due.
bool Fleet::carry_out(Member& own, const MissionOrder& order, std::vector<MissionEvent>& events) {
    switch (order.kind) {
        case MissionOrderKind::GotoPoint:
            return order.points.empty() || head_for(own, order.points.front(), order);
        case MissionOrderKind::GotoShip: {
            Vec3 at;
            return !position(order.target, at) || head_for(own, at, order);
        }
        case MissionOrderKind::GotoSpline:
            return follow_spline(own, order);
        case MissionOrderKind::Dock:
            return dock(own, order, events);
        case MissionOrderKind::Follow:
            own.leader = order.target;
            own.offset = order.offset;
            return true;
        case MissionOrderKind::StayInRange:
            own.leash = order.range;
            own.anchor_name = order.target;
            if (!order.points.empty()) own.anchor = order.points.front();
            return true;
        case MissionOrderKind::MakeFormation:
            form(own, order);
            return true;
        case MissionOrderKind::FollowPlayer:
            follow_player(order);
            return true;
        case MissionOrderKind::StayOutOfRange:  // ponytail: read, no effect; the ships do not fly out of anyone's way
                                                // yet
            return true;
        case MissionOrderKind::BreakFormation:
            leave_formation(own);
            return true;
        case MissionOrderKind::Delay:
            if (own.until < 0) own.until = time_ + order.seconds;
            return time_ >= own.until;
        case MissionOrderKind::Priority:
            own.always = same_name(order.target, "ALWAYS_EXECUTE");
            return true;
        case MissionOrderKind::Lifetime:
            own.gone_at = time_ + order.seconds;
            return true;
        case MissionOrderKind::Avoidance:  // nothing of ours collides
            return true;
        case MissionOrderKind::Idle:  // what follows never comes
            leave_formation(own);
            skirmish_.battle().idle(own.id);
            return false;
    }
    return true;
}

// The way is from the second point to the third, the outer two only bend it: in all mission files an order begins where
// the one before it ends. Assumed: a Catmull-Rom curve. The ship heads for the point on it that is kAhead away.
bool Fleet::follow_spline(Member& own, const MissionOrder& order) {
    static constexpr size_t kSteps = 16;  // static: MSVC wants a capture for it otherwise
    constexpr float kAhead = 600;
    if (order.points.size() < 4) return true;
    const Vec3 at = skirmish_.battle().find(own.id)->ship.position;
    const auto on_curve = [&order](size_t step) {
        const float t = static_cast<float>(step) / static_cast<float>(kSteps), t2 = t * t, t3 = t2 * t;
        const std::vector<Vec3>& p = order.points;
        return p[0] * ((-t3 + 2 * t2 - t) / 2) + p[1] * ((3 * t3 - 5 * t2 + 2) / 2) +
               p[2] * ((-3 * t3 + 4 * t2 + t) / 2) + p[3] * ((t3 - t2) / 2);
    };
    while (own.point < kSteps && length(on_curve(own.point) - at) < kAhead) ++own.point;
    if (own.point < kSteps) {
        MissionOrder leg = order;
        leg.range = 0;
        head_for(own, on_curve(own.point), leg);
        return false;
    }
    return head_for(own, order.points[2], order);
}

bool Fleet::head_for(Member& own, Vec3 point, const MissionOrder& order) {
    Battle& battle = skirmish_.battle();
    const float arrive = std::max(kNear, order.range);
    if (length(point - battle.find(own.id)->ship.position) <= arrive) {
        battle.idle(own.id);
        return true;
    }
    Orders orders;
    orders.task = Task::Goto;
    orders.point = point;
    orders.arrive = arrive;
    orders.cruise = !same_name(order.travel, "goto_no_cruise");
    battle.order(own.id, orders);
    return false;
}

// A ring takes the ship onto its lane, towards the ring named after it; anything else takes it in.
bool Fleet::dock(Member& own, const MissionOrder& order, std::vector<MissionEvent>& events) {
    const Sector& sector = space_.sector();
    const int target = sector.find(order.target);
    if (target < 0) return true;
    const Thing& thing = sector.things[static_cast<size_t>(target)];
    const bool ring = !thing.object.next_ring.empty() || !thing.object.prev_ring.empty();
    MissionOrder approach;
    approach.range = ring ? kRingReach : thing.radius + kDockReach;
    approach.travel = "goto";
    if (!head_for(own, thing.object.position, approach)) return false;
    if (!ring) {
        docked_.push_back(own.name);
        return true;
    }
    Way way = thing.object.next_ring.empty() ? Way::Back : Way::Onwards;
    const std::string towards = order.names.empty() ? "" : order.names.front();
    for (int at = ring_after(sector, target, Way::Back); at >= 0; at = ring_after(sector, at, Way::Back))
        if (same_name(ring_name(at), towards)) way = Way::Back;
    for (int at = ring_after(sector, target, Way::Onwards); at >= 0; at = ring_after(sector, at, Way::Onwards))
        if (same_name(ring_name(at), towards)) way = Way::Onwards;
    const LaneRide ride{ring_after(sector, target, way), target, way};
    if (ride.ring >= 0 && !space_.broken_rings().count(lower(ring_name(ride.ring)))) board(own, ride, events);
    return true;
}

void Fleet::form(Member& own, const MissionOrder& order) {
    const auto shape = shapes_.find(lower(order.target));
    own.leader.clear();
    for (size_t i = 0; i < order.names.size(); ++i) {
        Member* follower = member(order.names[i]);
        if (!follower || follower == &own) continue;
        follower->leader = own.name;
        follower->orders.clear();
        follower->at = 0;
        follower->engaged = false;
        if (shape != shapes_.end() && i + 1 < shape->second.size())
            follower->offset = shape->second[i + 1] - shape->second[0];
    }
}

// The ships the order names join the player in the shape: the player leads, the first of them takes slot 1.
void Fleet::follow_player(const MissionOrder& order) {
    const auto shape = shapes_.find(lower(order.target));
    for (size_t i = 0; i < order.names.size(); ++i) {
        Member* follower = member(order.names[i]);
        if (!follower) continue;
        follower->leader = "Player";
        follower->ordered = true;  // it has its orders now: it takes on what comes near
        follower->orders.clear();
        follower->at = 0;
        follower->engaged = false;
        if (shape != shapes_.end() && i + 1 < shape->second.size())
            follower->offset = shape->second[i + 1] - shape->second[0];
    }
}

void Fleet::leave_formation(Member& own) {
    own.leader.clear();
    for (auto& entry : members_) {
        if (!same_name(entry.second.leader, own.name)) continue;
        entry.second.leader.clear();
        // ponytail: set free, what a leader that is protected sets free fights on its own now (M08: Ozu); else it waits
        // to be hit as before (M07: friends that fight the blockade of battleships make the battle crawl)
        const auto safe = protected_.find(lower(own.name));
        if (safe != protected_.end() && safe->second.first > 0) entry.second.ordered = true;
        skirmish_.battle().idle(entry.second.id);
    }
}

}  // namespace fl
