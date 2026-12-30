#include "mission_player.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <utility>

#include "core/text.h"

namespace fltest {
namespace {

using Type = fl::MissionEvent::Type;

constexpr double kStep = 0.5;

std::string word(const fl::MissionCall& call, size_t at) {
    return at < call.args.size() ? call.args[at].text : std::string();
}

float amount(const fl::MissionCall& call, size_t at) {
    return at < call.args.size() ? fl::number(call.args[at]) : 0.0f;
}

bool is(const fl::MissionCall& call, const char* name) {
    return fl::same_name(call.name, name);
}

// Seconds a trigger waits before the player steps in: launching and landing end a stay, so they come last.
double patience(const fl::MissionCall& condition) {
    if (is(condition, "SpaceExit") || is(condition, "BaseEnter")) return 120;
    if (is(condition, "SpaceEnter") || is(condition, "LaunchComplete") || is(condition, "BaseExit") ||
        is(condition, "PlayerLaunch"))
        return 15;
    return 3;
}

}  // namespace

MissionPlayer::MissionPlayer(const std::map<std::string, fl::Vec3>& things, std::string base) : base_(std::move(base)) {
    for (const auto& thing : things) things_[fl::lower(thing.first)] = thing.second;
    ships_["player"] = {};
}

void MissionPlayer::play(fl::MissionRunner& runner) {
    if (base_.empty())
        runner.post({Type::SpaceEnter, "", "", ""});
    else
        runner.post({Type::BaseEnter, base_, "", ""});
    constexpr double kLimit = 3 * 3600;
    for (time_ = 0; time_ < kLimit && runner.outcome() == fl::MissionOutcome::Running; time_ += kStep) {
        runner.step(kStep);
        watch(runner);
        if (answer(runner)) moved_ = time_;
        if (time_ - moved_ >= 3 && act_on_one(runner)) moved_ = time_;
    }
}

// Notes since when each trigger waits; a change counts as movement.
void MissionPlayer::watch(const fl::MissionRunner& runner) {
    std::map<const fl::MissionTrigger*, double> now;
    for (const fl::MissionTrigger* trigger : runner.waiting()) {
        const auto known = since_.find(trigger);
        if (known == since_.end()) moved_ = time_;
        now[trigger] = known == since_.end() ? time_ : known->second;
    }
    if (now.size() != since_.size()) moved_ = time_;
    since_ = std::move(now);
}

// What the game reports by itself: the forced landing and the lines said, one a step.
bool MissionPlayer::answer(fl::MissionRunner& runner) {
    if (!land_on_.empty()) {
        land(runner, land_on_);
        land_on_.clear();
        return true;
    }
    if (talking_.empty()) return false;
    runner.post({Type::CommDone, talking_.front(), "", ""});
    talking_.pop_front();
    return true;
}

// Does what the least tried of the waiting conditions needs.
bool MissionPlayer::act_on_one(fl::MissionRunner& runner) {
    std::vector<const fl::MissionTrigger*> waiting = runner.waiting();
    std::stable_sort(waiting.begin(), waiting.end(), [&](const fl::MissionTrigger* a, const fl::MissionTrigger* b) {
        return tries_[a] != tries_[b] ? tries_[a] < tries_[b] : way_to(runner, *a) < way_to(runner, *b);
    });
    for (const fl::MissionTrigger* trigger : waiting) {
        if (trigger->conditions.empty()) continue;
        const fl::MissionCall& condition = trigger->conditions.front();
        if (time_ - since_[trigger] < patience(condition)) continue;
        // Not on purpose: what ends in a failed mission (leaving a range, shooting at a friend, flying through a ring
        // too early). For a ship to shoot down only the failure that comes straight from it counts (depth 8: no
        // further), what a timer does comes by itself.
        const int depth = is(condition, "Destroyed") ? 8 : 0;
        const bool risky = fl::same_name(word(condition, 0), "outside") || is(condition, "Destroyed") ||
                           is(condition, "DistCircle") || is(condition, "ProjHit");
        if (risky && leads_to_failure(runner.mission(), *trigger, depth)) continue;
        if (trigger->repeatable && tries_[trigger] > 0) continue;  // once is enough: it would call the player back
        if (!perform(runner, condition)) continue;
        if (std::getenv("FL_TRACE"))  // what the stand-in did, for finding where a mission stops
            std::printf("%7.1f %s: %s(%s)\n", time_, trigger->nickname.c_str(), condition.name.c_str(),
                        word(condition, 0).c_str());
        ++tries_[trigger];
        return true;
    }
    return false;
}

// Does waiting here end in a failed mission? Followed through what fires without the player doing anything.
bool MissionPlayer::leads_to_failure(const fl::Mission& mission, const fl::MissionTrigger& trigger, int depth) {
    for (const fl::MissionCall& action : trigger.actions) {
        if (is(action, "ChangeState") && fl::same_name(word(action, 0), "FAIL")) return true;
        if (!is(action, "ActTrig") || depth > 8) continue;
        for (const fl::MissionTrigger& next : mission.triggers) {
            if (!fl::same_name(next.nickname, word(action, 0)) || next.conditions.empty()) continue;
            const fl::MissionCall& condition = next.conditions.front();
            const bool by_itself = is(condition, "True") || is(condition, "Timer") || is(condition, "CommComplete") ||
                                   fl::same_name(word(condition, 0), "outside");
            if (by_itself && leads_to_failure(mission, next, depth + 1)) return true;
        }
    }
    return false;
}

// Launch, land, jump: the conditions that carry the player from one place to another; empty if it is none of them.
std::optional<bool> MissionPlayer::move_between(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    if (is(condition, "SpaceEnter") && base_.empty()) {  // armed after the start: say it again
        runner.post({Type::SpaceEnter, "", "", ""});
        return true;
    }
    if (is(condition, "SpaceEnter") || is(condition, "LaunchComplete") || is(condition, "BaseExit") ||
        is(condition, "PlayerLaunch"))
        return launch(runner);
    if (is(condition, "SpaceExit")) return base_.empty() && land(runner, "some_base");
    if (is(condition, "BaseEnter")) return land(runner, word(condition, 0)) || relocate(runner, word(condition, 0));
    if (is(condition, "InSpace"))
        return (word(condition, 0).empty() || word(condition, 0) == "true") ? launch(runner)
                                                                            : land(runner, "some_base");
    if (is(condition, "LocEnter") && !fl::same_name(word(condition, 1), base_))  // a room of another base: go there
        return base_.empty() ? land(runner, word(condition, 1)) : launch(runner);
    if (is(condition, "SystemExit") || is(condition, "SystemEnter") || is(condition, "NPCSystemEnter") ||
        is(condition, "JumpInComplete"))
        return jump(runner, condition);
    return std::nullopt;
}

bool MissionPlayer::perform(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    if (is(condition, "DistShip")) return approach(runner, condition);
    if (is(condition, "DistVec") || is(condition, "DistVecLbl")) return reach_point(runner, condition);
    if (is(condition, "DistCircle")) return fly_through(runner, condition);
    if (is(condition, "Destroyed")) return shoot_down(runner, condition);
    if (is(condition, "ProjHit") || is(condition, "ProjHitShipToLbl")) return shoot_at(runner, condition);
    if (is(condition, "HealthDec")) {
        health_[fl::lower(word(condition, 0))] = amount(condition, 1) / 2;
        return true;
    }
    if (const std::optional<bool> moved = move_between(runner, condition)) return *moved;
    if (is(condition, "LocEnter") && !fl::same_name(base_, word(condition, 1))) return land(runner, word(condition, 1));
    return on_base(runner, condition) || in_flight(runner, condition);
}

// The player comes out of the first hole of `system` (assumed: the stand-in has no map), and the ships that wait to
// come through are with them.
void MissionPlayer::arrive(const fl::MissionRunner& runner, const std::string& system) {
    for (const auto& thing : things_)
        if (thing.first.compare(0, system.size() + 4, fl::lower(system) + "_to_") == 0) {
            ships_["player"] = thing.second;
            break;
        }
    for (const fl::MissionTrigger* trigger : runner.waiting())
        for (const fl::MissionCall& condition : trigger->conditions)
            if (is(condition, "NPCSystemEnter") && fl::same_name(word(condition, 0), system))
                for (const std::string& name : runner.members(word(condition, 1)))
                    if (ships_.count(fl::lower(name))) ships_[fl::lower(name)] = ships_["player"];
}

bool MissionPlayer::there(const std::string& name) const {
    if (fl::same_name(name, "Player")) return base_.empty();
    return ships_.count(fl::lower(name)) != 0;
}

// "inside|outside, a, b, range": brings the one that can move to the other, or away from it.
bool MissionPlayer::approach(const fl::MissionRunner& runner, const fl::MissionCall& condition) {
    const std::string a = runner.members(word(condition, 1)).front();
    const std::string b = runner.members(word(condition, 2)).front();
    const std::string& mover = there(a) ? a : b;
    const std::string& other = there(a) ? b : a;
    fl::Vec3 goal;
    if (!there(mover) || !position(other, goal)) return false;
    if (!fl::same_name(word(condition, 0), "inside")) goal.x += amount(condition, 3) * 3 + 1000;
    move_to(mover, goal);
    return true;
}

// A ship goes to a place; the player's escort goes along with the player, and the player with whom they escort.
void MissionPlayer::move_to(const std::string& name, const fl::Vec3& goal) {
    ships_[fl::lower(name)] = goal;
    if (!base_.empty()) return;
    if (!fl::same_name(name, "Player")) ships_["player"] = goal;
    for (const std::string& follower : escort_)
        if (ships_.count(follower)) ships_[follower] = goal;
}

// How far the ship has to go to where the trigger wants it: the nearer place comes first, as on a way. A jump through
// a gate ends the stay in a system, so it comes after everything else.
float MissionPlayer::way_to(const fl::MissionRunner& runner, const fl::MissionTrigger& trigger) const {
    if (trigger.conditions.empty()) return 0;
    const fl::MissionCall& condition = trigger.conditions.front();
    if (is(condition, "SystemEnter") || is(condition, "NPCSystemEnter") || is(condition, "JumpInComplete"))
        return 1e9f;  // the jump ends what is to be done in the system: last
    if (!is(condition, "DistVec")) return 0;
    fl::Vec3 at;
    if (runner.members(word(condition, 1)).empty() || !position(runner.members(word(condition, 1)).front(), at))
        return 0;
    return fl::length(fl::Vec3{amount(condition, 2), amount(condition, 3), amount(condition, 4)} - at);
}

bool MissionPlayer::reach_point(const fl::MissionRunner& runner, const fl::MissionCall& condition) {
    const size_t first = is(condition, "DistVec") ? 2 : 3;
    fl::Vec3 goal{amount(condition, first), amount(condition, first + 1), amount(condition, first + 2)};
    if (!fl::same_name(word(condition, 0), "inside")) goal.x += amount(condition, first + 3) * 3 + 1000;
    for (const std::string& name : runner.members(word(condition, first - 1))) {
        if (!there(name)) continue;
        move_to(name, goal);
        return true;
    }
    return false;
}

// "ship, ring": the ship goes to the ring.
bool MissionPlayer::fly_through(const fl::MissionRunner& runner, const fl::MissionCall& condition) {
    fl::Vec3 ring;
    if (!position(word(condition, 1), ring)) return false;
    for (const std::string& name : runner.members(word(condition, 0))) {
        if (!there(name)) continue;
        ships_[fl::lower(name)] = ring;
        return true;
    }
    return false;
}

float MissionPlayer::attitude(const std::string& of, const std::string& toward) const {
    const auto row = attitudes_.find(fl::lower(of));
    if (row == attitudes_.end()) return 0;
    const auto cell = row->second.find(fl::lower(toward));
    return cell == row->second.end() ? 0 : cell->second;
}

// Is a ship that an enemy of its own is after.
bool MissionPlayer::hunted(const std::string& name) const {
    return std::any_of(ships_.begin(), ships_.end(), [&](const auto& ship) { return attitude(ship.first, name) < 0; });
}

// Against the player, or against one of the player's friends.
bool MissionPlayer::hostile(const std::string& name) const {
    if (attitude(name, "player") < 0) return true;
    // ponytail: a solar nobody made a friend is a target (the dyson generators of M13 have no attitude at all)
    if (solars_.count(fl::lower(name)) && attitude(name, "player") <= 0) return true;
    return std::any_of(ships_.begin(), ships_.end(), [&](const auto& ship) {
        return attitude(ship.first, "player") > 0 && (attitude(name, ship.first) < 0 || attitude(ship.first, name) < 0);
    });
}

bool MissionPlayer::shoot_down(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    const bool by_any = fl::same_name(word(condition, 2), "ALL");  // lost to whoever, not only to the player
    for (const std::string& name : runner.members(word(condition, 0))) {
        if (!ships_.count(fl::lower(name)) || !(hostile(name) || (by_any && hunted(name)))) continue;
        if (!base_.empty()) return !by_any && launch(runner);  // the fight is outside
        ships_.erase(fl::lower(name));
        runner.post({Type::Destroyed, name, "Player", ""});
        return true;
    }
    return false;
}

// The ship that is an enemy of this one and can hit it (for a hit by anyone).
std::string MissionPlayer::enemy_of(const std::string& name) const {
    for (const auto& ship : ships_)
        if (attitude(ship.first, name) < 0) return ship.first;
    return "";
}

// "target, hits[, shooter]": without a shooter it is the player, who only fires at enemies, or else an enemy of the
// target.
bool MissionPlayer::shoot_at(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    std::string shooter = "Player";
    if (condition.args.size() > 2) {
        shooter.clear();
        for (const std::string& name : runner.members(word(condition, 2)))
            if (there(name)) shooter = name;
    }
    if (!there(shooter)) return false;
    for (const std::string& name : runner.members(word(condition, 0))) {
        if (!there(name)) continue;
        if (condition.args.size() < 3 && !hostile(name)) {
            shooter = enemy_of(name);
            if (shooter.empty()) continue;
        }
        for (int i = 0; i < static_cast<int>(amount(condition, 1)); ++i) runner.post({Type::Hit, name, shooter, ""});
        return true;
    }
    return false;
}

bool MissionPlayer::on_base(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    if (is(condition, "PopUpDialog") && popup_) {
        popup_ = false;
        runner.post({Type::PopupClosed, "CLOSE", "", ""});
    } else if (is(condition, "RTCDone") && scenes_.count(fl::lower(word(condition, 0)))) {
        runner.post({Type::SceneDone, word(condition, 0), "", ""});
    } else if (is(condition, "MsnResponse") && fl::same_name(word(condition, 0), "accept") && !scenes_.empty()) {
        runner.post({Type::OfferAnswered, "accept", "", ""});
    } else if (is(condition, "LocEnter") && !fl::same_name(word(condition, 1), base_) &&
               relocate(runner, word(condition, 1))) {
        runner.post({Type::RoomEnter, word(condition, 0), base_, ""});
    } else if (is(condition, "LocEnter") && fl::same_name(word(condition, 1), base_)) {
        runner.post({Type::RoomEnter, word(condition, 0), base_, ""});
    } else if (is(condition, "LocExit") && fl::same_name(word(condition, 1), base_)) {
        runner.post({Type::RoomExit, word(condition, 0), base_, ""});
    } else if (is(condition, "CharSelect") && fl::same_name(word(condition, 2), base_)) {
        runner.post({Type::CharacterSelected, word(condition, 0), word(condition, 1), base_});
    } else {
        return false;
    }
    return true;
}

bool MissionPlayer::in_flight(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    if (!base_.empty()) return false;
    const std::string first = word(condition, 0);
    if (is(condition, "PlayerManeuver")) {
        runner.post({Type::Maneuver, first, word(condition, 1), ""});
    } else if (is(condition, "TLEntered") && there(first)) {
        runner.post({Type::LaneEntered, first, word(condition, 1), word(condition, 2)});
    } else if (is(condition, "TLExited") && there(first)) {
        const std::string from = condition.args.size() > 2 ? word(condition, 2) : "";
        runner.post({Type::LaneLeft, first, from, word(condition, 1)});
    } else {
        return loot(runner, condition);
    }
    return true;
}

// Loot: the event the conditions of M11 to M13 wait for (jumps are `jump`).
bool MissionPlayer::loot(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    if (!is(condition, "LootAcquired")) return false;
    runner.post({Type::LootTaken, word(condition, 0), "Player", ""});
    return true;
}

// Through a jump gate: "SystemExit(from, to)", "SystemEnter(to[, from])", "NPCSystemEnter(to, ships...)",
// "JumpInComplete(to)". The ships of an NPCSystemEnter that are not the player come out next to the player.
bool MissionPlayer::jump(fl::MissionRunner& runner, const fl::MissionCall& condition) {
    if (!base_.empty()) return launch(runner);
    const bool leaving = is(condition, "SystemExit");
    const std::string to = leaving ? word(condition, 1) : word(condition, 0);
    const bool npc = is(condition, "NPCSystemEnter");
    const std::string from = leaving ? word(condition, 0) : npc ? "" : word(condition, 1);
    if (to.empty() && !leaving) return false;
    arrive(runner, to);
    if (npc && condition.args.size() > 1 && !fl::same_name(word(condition, 1), "Player")) {
        for (size_t i = 1; i < condition.args.size(); ++i) {
            runner.post({Type::SystemEnter, to, word(condition, i), ""});
            if (ships_.count(fl::lower(word(condition, i)))) ships_[fl::lower(word(condition, i))] = ships_["player"];
        }
        return true;
    }
    runner.post({Type::SystemExit, "", "", ""});
    runner.post({Type::SystemEnter, to, "Player", ""});
    runner.post({Type::PlayerSystemEnter, to, from, ""});
    runner.post({Type::JumpDone, to, "", ""});
    return true;
}

bool MissionPlayer::launch(fl::MissionRunner& runner) {
    if (base_.empty()) return false;
    const std::string base = base_;
    base_.clear();
    runner.post({Type::BaseExit, base, "", ""});
    runner.post({Type::PlayerLaunched, "", "", ""});
    runner.post({Type::SpaceEnter, "", "", ""});
    runner.post({Type::LaunchDone, "Player", base, ""});
    return true;
}

// A room script that carries the player to another base (relocate_player): it plays once the player has waited long.
bool MissionPlayer::relocate(fl::MissionRunner& runner, const std::string& base) {
    if (base_.empty() || fl::same_name(base_, base) || time_ - landed_ < 20) return false;
    base_ = base;
    landed_ = time_;
    runner.post({Type::BaseEnter, base, "", ""});
    return true;
}

bool MissionPlayer::land(fl::MissionRunner& runner, const std::string& base) {
    if (!base_.empty()) return !fl::same_name(base_, base) && launch(runner);  // another base: out first
    base_ = base;
    landed_ = time_;
    runner.post({Type::SpaceExit, "", "", ""});
    runner.post({Type::BaseEnter, base, "", ""});
    return true;
}

void MissionPlayer::spawn(const fl::MissionSpawn& spawn) {
    ++spawned_;
    fl::Vec3 at = spawn.place.position;
    if (!spawn.place.placed && spawn.ship) {
        const fl::MissionNear& near_to =
            spawn.ship->near_to.thing.empty() && spawn.formation ? spawn.formation->near_to : spawn.ship->near_to;
        fl::Vec3 thing;
        if (position(near_to.thing, thing) || position(spawn.ship->arrival, thing)) at = thing;
        at.x += near_to.least;
    }
    ships_[fl::lower(spawn.nickname)] = at;
    if (spawn.solar) solars_.insert(fl::lower(spawn.nickname));
    health_.erase(fl::lower(spawn.nickname));
}

void MissionPlayer::remove(const std::string& name, fl::MissionRemoval) {
    ships_.erase(fl::lower(name));
}

// ponytail: nobody flies here; where a ship has to be, the player of this test puts it.
void MissionPlayer::give_orders(const std::string& ship, const fl::MissionOrderList& orders) {
    if (!fl::same_name(ship, "Player")) return;
    for (const fl::MissionOrder& order : orders.orders)
        if (order.kind == fl::MissionOrderKind::FollowPlayer)
            for (const std::string& name : order.names) escort_.insert(fl::lower(name));
}

void MissionPlayer::place(const std::string& ship, const fl::MissionPlace& place) {
    if (place.placed) ships_[fl::lower(ship)] = place.position;
}

void MissionPlayer::set_attitude(const std::string& of, const std::string& toward, float attitude) {
    attitudes_[fl::lower(of)][fl::lower(toward)] = attitude;
}

bool MissionPlayer::position(const std::string& name, fl::Vec3& out) const {
    const std::string key = fl::lower(name);
    if (key == "player" && !base_.empty()) return false;
    const auto ship = ships_.find(key);
    if (ship != ships_.end()) {
        out = ship->second;
        return true;
    }
    const auto thing = things_.find(key);
    if (thing == things_.end()) return false;
    out = thing->second;
    return true;
}

float MissionPlayer::health(const std::string& name) const {
    const auto found = health_.find(fl::lower(name));
    return found == health_.end() ? 1.0f : found->second;
}

void MissionPlayer::say(const fl::MissionComm& comm) {
    ++lines_;
    talking_.push_back(comm.line);
}

void MissionPlayer::show_objective(const fl::MissionObjective&, fl::MissionObjectiveShown) {
    ++objectives_;
}

void MissionPlayer::permit(const fl::MissionPermit&) {}

bool MissionPlayer::act(const fl::MissionAct& act) {
    const std::string first = act.args.empty() ? "" : act.args[0].text;
    if (act.kind == fl::MissionActKind::AdjHealth && !act.args.empty())
        health_[fl::lower(act.target)] = health(act.target) + fl::number(act.args[0]);
    else if (act.kind == fl::MissionActKind::Popup)
        popup_ = true;
    else if (act.kind == fl::MissionActKind::AddScene)
        scenes_.insert(fl::lower(first));
    else if (act.kind == fl::MissionActKind::ForceLand)
        land_on_ = first;
    else if (act.kind == fl::MissionActKind::Music)
        ++music_;
    return true;
}

}  // namespace fltest
