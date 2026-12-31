// Who is in the mission and how they stand to each other; the order lists are in fleet_orders.cpp.
#include "game/fleet.h"

#include <algorithm>

#include "core/text.h"
#include "game/state_io.h"

namespace fl {
namespace {

constexpr float kHostileFrom = -0.5f;  // an attitude this low shoots

}  // namespace

Fleet::Member* Fleet::member(const std::string& name) {
    const auto found = members_.find(lower(name));
    return found == members_.end() ? nullptr : &found->second;
}

const Fleet::Member* Fleet::member(const std::string& name) const {
    const auto found = members_.find(lower(name));
    return found == members_.end() ? nullptr : &found->second;
}

int Fleet::id(const std::string& name) const {
    if (same_name(name, "Player")) return skirmish_.player();
    const Member* own = member(name);
    return own ? own->id : 0;
}

std::string Fleet::name(int id) const {
    if (id && id == skirmish_.player()) return "Player";
    for (const auto& entry : members_)
        if (entry.second.id == id) return entry.second.name;
    return "";
}

const Fighter* Fleet::fighter(const std::string& name) const {
    const int found = id(name);
    return found ? skirmish_.battle().find(found) : nullptr;
}

std::vector<std::string> Fleet::names() const {
    std::vector<std::string> out;
    out.reserve(members_.size());
    for (const auto& entry : members_) out.push_back(entry.second.name);
    return out;
}

bool Fleet::finished(const std::string& name) const {
    const Member* own = member(name);
    return own && own->at >= own->orders.size();
}

void Fleet::add(const MissionSpawn& spawn, const ShipState& state) {
    remove(spawn.nickname);
    Member own;
    own.name = spawn.nickname;
    own.warrior = spawn.npc->fighter;
    own.id = skirmish_.add(spawn.npc->ship, spawn.npc->loadout, kNeutral, state);
    // The mission names the faction; the one guessed from the loadout is often another.
    if (!spawn.npc->affiliation.empty()) skirmish_.set_group(own.id, spawn.npc->affiliation);
    skirmish_.set_pilot(own.id, spawn.npc->pilot);
    own.ordered = spawn.orders != nullptr;
    settle(own, spawn);
}

void Fleet::add_solar(const MissionSpawn& spawn, const ShipState& state) {
    remove(spawn.nickname);
    Member own;
    own.name = spawn.nickname;
    own.solar = true;
    own.id = skirmish_.add_solar(spawn.solar->archetype, spawn.solar->loadout, kNeutral, state);
    if (!own.id) return;
    if (!spawn.solar->faction.empty()) skirmish_.set_group(own.id, spawn.solar->faction);
    skirmish_.set_pilot(own.id, spawn.solar->pilot);
    settle(own, spawn);
}

void Fleet::settle(Member& own, const MissionSpawn& spawn) {
    const std::string key = lower(own.name);
    members_[key] = own;
    skirmish_.follow_script(own.id);
    if (spawn.formation && spawn.slot > 0) {
        Member& added = members_[key];
        added.leader = spawn.formation->ships.front();
        const auto shape = shapes_.find(lower(spawn.formation->shape));
        const size_t slot = static_cast<size_t>(spawn.slot);
        if (shape != shapes_.end() && slot < shape->second.size())
            added.offset = shape->second[slot] - shape->second[0];
    }
    const auto protection = protected_.find(key);
    if (protection != protected_.end())
        skirmish_.battle().protect(own.id, protection->second.first, protection->second.second);
    for (const auto& entry : attitudes_)
        if (entry.first.first == key || entry.first.second == key)
            apply_attitude(entry.first.first, entry.first.second, entry.second);
}

void Fleet::remove(const std::string& name) {
    const Member* own = member(name);
    if (!own) return;
    skirmish_.battle().remove(own->id);
    members_.erase(lower(name));
}

void Fleet::Member::io(Archive& a) {
    a(name, id, warrior, solar, orders, at, point, until, leader, offset, riding, ride, leader_rode, always, engaged);
    a(provoked, ordered, leash, anchor, anchor_name, gone_at, blown_at);
}

void Fleet::io(Archive& a) {
    a(members_, attitudes_, protected_, marked_, docked_, time_, most_attackers_);
    if (a.loading())
        for (const auto& entry : members_) skirmish_.follow_script(entry.second.id);
}

void Fleet::clear() {
    while (!members_.empty()) remove(members_.begin()->second.name);
    attitudes_.clear();
    protected_.clear();
    marked_.clear();
    most_attackers_ = kUsualAttackers;
}

void Fleet::set_state(const std::string& name, const ShipState& state) {
    if (const int found = id(name)) skirmish_.battle().set_state(found, state);
}

// The player sees those who shoot at them as enemies, else neither a gun sight nor the autopilot would find them.
void Fleet::apply_attitude(const std::string& of, const std::string& toward, float attitude) {
    const int one = id(of), other = id(toward);
    if (!one || !other) return;
    skirmish_.battle().set_hostile(one, other, attitude <= kHostileFrom);
    if (same_name(toward, "Player")) skirmish_.battle().set_hostile(other, one, attitude <= kHostileFrom);
}

void Fleet::set_attitude(const std::string& of, const std::string& toward, float attitude) {
    attitudes_[{lower(of), lower(toward)}] = attitude;
    apply_attitude(of, toward, attitude);
}

void Fleet::protect(const std::string& name, float floor, bool player_passes) {
    protected_[lower(name)] = {floor, player_passes};
    if (const int found = id(name)) skirmish_.battle().protect(found, floor, player_passes);
}

void Fleet::heal(const std::string& name, float share) {
    if (const int found = id(name)) skirmish_.battle().heal(found, share);
}

void Fleet::cloak(const std::string& name, bool on) {
    if (const int found = id(name)) skirmish_.battle().set_cloaked(found, on);
}

void Fleet::expire(const std::string& name, double seconds) {
    if (Member* own = member(name)) own->gone_at = time_ + seconds;
}

void Fleet::kill(const std::string& name, double seconds) {
    if (Member* own = member(name)) own->blown_at = time_ + seconds;
}

void Fleet::provoke(const std::string& name) {
    if (Member* own = member(name)) own->provoked = true;
}

void Fleet::prioritize(const std::string& name, bool always) {
    if (Member* own = member(name)) own->always = always;
}

void Fleet::mark(const std::string& name, bool on) {
    if (on)
        marked_.insert(lower(name));
    else
        marked_.erase(lower(name));
}

bool Fleet::riding(const std::string& name, LaneRide& ride) const {
    if (same_name(name, "Player")) {
        ride = space_.ride();
        return space_.current_order() == Order::Lane;
    }
    const Member* own = member(name);
    if (!own || !own->riding) return false;
    ride = own->ride;
    return true;
}

std::map<int, LaneRide> Fleet::riders() const {
    std::map<int, LaneRide> riders;
    for (const auto& entry : members_)
        if (entry.second.riding) riders.emplace(entry.second.id, entry.second.ride);
    return riders;
}

bool Fleet::position(const std::string& name, Vec3& out) const {
    if (same_name(name, "Player")) {
        out = space_.ship().position;
        return true;
    }
    if (const Fighter* own = fighter(name)) {
        out = own->ship.position;
        return own->alive;
    }
    const int thing = space_.sector().find(name);
    if (thing < 0) return false;
    out = space_.sector().things[static_cast<size_t>(thing)].object.position;
    return true;
}

// Whether the member is gone after this tick; one blown up or at the end of its lifetime is reported destroyed.
bool Fleet::leaves(const Member& own, const Fighter* fighter, std::vector<MissionEvent>& events) const {
    const bool blown = own.blown_at >= 0 && time_ >= own.blown_at;
    if (blown && fighter && fighter->alive) events.push_back({MissionEvent::Type::Destroyed, own.name, "", ""});
    const bool expired = own.gone_at >= 0 && time_ >= own.gone_at;
    if (expired && !blown && fighter && fighter->alive)
        events.push_back({MissionEvent::Type::Destroyed, own.name, "", kSilentLoss});
    return !fighter || !fighter->alive || blown || expired;
}

void Fleet::step(std::vector<MissionEvent>& events) {
    time_ += kTick;
    skirmish_.battle().clamp_attackers(skirmish_.player(), most_attackers_);
    std::vector<std::string> gone;
    for (auto& entry : members_) {
        Member& own = entry.second;
        const Fighter* fighter = skirmish_.battle().find(own.id);
        if (leaves(own, fighter, events))
            gone.push_back(own.name);
        else if (!own.solar)
            fly_member(own, events);
    }
    for (const std::string& name : gone) remove(name);
    for (const std::string& name : docked_) {
        if (member(name)) events.push_back({MissionEvent::Type::Destroyed, name, "", kSilentLoss});
        remove(name);
    }
    docked_.clear();
}

}  // namespace fl
