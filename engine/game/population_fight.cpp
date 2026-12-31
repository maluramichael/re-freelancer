// How the wings around the player stand to the player and to each other, and how many of them join a fight.
#include <algorithm>

#include "game/population.h"

namespace fl {
namespace {

constexpr double kLook = 1;          // assumed: seconds until a changed standing is seen
constexpr float kInTheFight = 2500;  // content.dll 0x06f47590

// What the fleet understands: it shoots from -0.5, the factions from -0.6, so a standing must not go there as it is.
float stance(Attitude attitude) {
    if (attitude == Attitude::Hostile) return -1;
    return attitude == Attitude::Friendly ? 1.0f : 0.0f;
}

float stance_between(const FactionBook& book, const std::string& of, const std::string& toward) {
    const Faction* faction = book.find(of);
    if (!faction) return 0;
    const auto feels = faction->toward.find(toward);
    return feels == faction->toward.end() ? 0 : stance(attitude_of(feels->second));
}

}  // namespace

// Before the fleet's step: that one forgets who was destroyed, and the wing of the dead has to know as well.
void Population::hear_hits() {
    const int player = skirmish_.player();
    bool turned = false;
    for (const BattleEvent& event : skirmish_.take_events()) {
        if (event.type != BattleEvent::Type::Hit || event.by != player || event.ship == player) continue;
        const std::string name = fleet_.name(event.ship);
        for (Wing& wing : wings_) {
            if (wing.provoked || std::find(wing.ships.begin(), wing.ships.end(), name) == wing.ships.end()) continue;
            wing.provoked = turned = true;
        }
    }
    if (turned) take_sides();
}

void Population::look_around() {
    until_look_ -= kTick;
    if (until_look_ > 0) return;
    until_look_ += kLook;
    take_sides();
    count_fight();
}

// Every pair is said again, also within a wing: the fleet remembers how the last ships of these names stood.
// The original takes on everything hostile within 5,000 m (common.dll 0x062ed780); here the distance is the one of
// Fleet, 2,500 m to begin and 4,000 m to let go, on which the missions are balanced.
void Population::take_sides() {
    const FactionBook& book = skirmish_.factions();
    const Reputation& reputation = skirmish_.reputation();
    for (const Wing& wing : wings_) {
        const float to_player = wing.provoked ? -1.0f : stance(reputation.attitude(wing.faction));
        for (const std::string& name : wing.ships) fleet_.set_attitude(name, "Player", to_player);
        for (const Wing& other : wings_) {
            const float to_other = &other == &wing ? 0 : stance_between(book, wing.faction, other.faction);
            for (const std::string& name : wing.ships)
                for (const std::string& toward : other.ships)
                    if (name != toward) fleet_.set_attitude(name, toward, to_other);
        }
    }
}

// Who has joined the fight with the player counts until nobody hostile is left near the player, also when destroyed.
void Population::count_fight() {
    bool fighting = false;
    for (const std::string& name : fleet_.names()) {
        const Fighter* ship = fleet_.fighter(name);
        const int id = fleet_.id(name);
        if (!ship || !ship->alive || !skirmish_.battle().hostile(id, skirmish_.player())) continue;
        if (length(ship->ship.position - space_.ship().position) > kInTheFight) continue;
        fighting = true;
        joined_.insert(id);
    }
    if (!fighting) joined_.clear();
}

// No reinforcement for a fight that is as big as the zone allows (content.dll 0x06ef54e0).
bool Population::fight_is_full(const PopulationZone& zone) const {
    return !joined_.empty() && joined_.size() >= static_cast<size_t>(std::max(0, zone.max_battle));
}

}  // namespace fl
