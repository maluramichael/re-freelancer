// The runner's frame and its conditions; what the actions do is in mission_actions.cpp.
#include "game/mission.h"

#include <algorithm>

#include "core/math.h"
#include "core/text.h"
#include "game/state_io.h"

namespace fl {
namespace {

enum class Test {
    True,
    Timer,
    WatchTrigger,
    Destroyed,
    DistShip,
    DistVec,
    DistVecLabel,
    HealthDec,
    ProjHit,
    InSpace,
    InZone,
    DistCircle,
    WatchVibe,
    HasMission,
    InLane,
    Tether,
    Event
};

struct ConditionKind {
    const char* name;
    Test test;
    MissionEvent::Type event;  // of Test::Event
};

using Type = MissionEvent::Type;

constexpr ConditionKind kConditions[] = {
    {"True", Test::True, {}},
    {"Timer", Test::Timer, {}},
    {"WatchTrigger", Test::WatchTrigger, {}},
    {"Destroyed", Test::Destroyed, {}},
    {"DistShip", Test::DistShip, {}},
    {"DistVec", Test::DistVec, {}},
    {"DistVecLbl", Test::DistVecLabel, {}},
    {"HealthDec", Test::HealthDec, {}},
    {"ProjHit", Test::ProjHit, {}},
    {"ProjHitShipToLbl", Test::ProjHit, {}},
    {"CommComplete", Test::Event, Type::CommDone},
    {"SpaceEnter", Test::Event, Type::SpaceEnter},
    {"SpaceExit", Test::Event, Type::SpaceExit},
    {"SystemExit", Test::Event, Type::SystemExit},
    {"InSpace", Test::InSpace, {}},
    {"InZone", Test::InZone, {}},
    {"DistCircle", Test::DistCircle, {}},
    {"WatchVibe", Test::WatchVibe, {}},
    {"LocExit", Test::Event, Type::RoomExit},
    {"CargoScanned", Test::Event, Type::CargoScanned},
    {"LootAcquired", Test::Event, Type::LootTaken},
    {"BaseEnter", Test::Event, Type::BaseEnter},
    {"BaseExit", Test::Event, Type::BaseExit},
    {"LocEnter", Test::Event, Type::RoomEnter},
    {"CharSelect", Test::Event, Type::CharacterSelected},
    {"LaunchComplete", Test::Event, Type::LaunchDone},
    {"TLEntered", Test::Event, Type::LaneEntered},
    {"TLExited", Test::Event, Type::LaneLeft},
    {"PlayerManeuver", Test::Event, Type::Maneuver},
    {"NPCSystemEnter", Test::Event, Type::SystemEnter},
    {"SystemEnter", Test::Event, Type::PlayerSystemEnter},
    {"JumpInComplete", Test::Event, Type::JumpDone},
    {"PlayerLaunch", Test::Event, Type::PlayerLaunched},
    {"HasMsn", Test::HasMission, {}},
    {"InTradelane", Test::InLane, {}},
    {"TetherBroke", Test::Tether, {}},
    {"RTCDone", Test::Event, Type::SceneDone},
    {"MsnResponse", Test::Event, Type::OfferAnswered},
    {"PopUpDialog", Test::Event, Type::PopupClosed},
    {"EncLaunched", Test::Event, Type::EncounterLaunched},
};

const ConditionKind* condition_kind(const std::string& name) {
    for (const ConditionKind& kind : kConditions)
        if (same_name(name, kind.name)) return &kind;
    return nullptr;
}

std::string word(const MissionCall& call, size_t at) {
    return at < call.args.size() ? call.args[at].text : std::string();
}

float amount(const MissionCall& call, size_t at) {
    return at < call.args.size() ? number(call.args[at]) : 0.0f;
}

bool yes(const MissionCall& call, size_t at) {
    return same_name(word(call, at), "true") || amount(call, at) != 0;
}

// Paths are written with one or two backslashes.
std::string plain_path(const std::string& text) {
    std::string out;
    for (const char c : lower(text)) {
        const char next = c == '\\' ? '/' : c;
        if (next != '/' || out.empty() || out.back() != '/') out += next;
    }
    return out;
}

// A condition's word against what happened; "ANY" takes everything.
bool fits(const std::string& wanted, const std::string& got) {
    return same_name(wanted, "ANY") || plain_path(wanted) == plain_path(got);
}

// The words of the condition one for one against a, b and c.
bool fields_fit(const MissionCall& condition, const MissionEvent& event) {
    const std::string* fields[] = {&event.a, &event.b, &event.c};
    for (size_t i = 0; i < condition.args.size() && i < 3; ++i)
        if (!fits(word(condition, i), *fields[i])) return false;
    return true;
}

bool all_of_kind(const MissionTrigger& trigger, const char* condition) {
    return std::all_of(trigger.conditions.begin(), trigger.conditions.end(),
                       [&](const MissionCall& call) { return same_name(call.name, condition); });
}

bool waits_for_time(const MissionTrigger& trigger) {
    return std::all_of(trigger.conditions.begin(), trigger.conditions.end(), [](const MissionCall& call) {
        return same_name(call.name, "Timer") || same_name(call.name, "True");
    });
}

bool fails(const MissionTrigger& trigger) {
    return std::any_of(trigger.actions.begin(), trigger.actions.end(), [](const MissionCall& action) {
        return same_name(action.name, "ChangeState") && same_name(word(action, 0), "FAIL");
    });
}

}  // namespace

std::set<std::string> mission_unhandled(const Mission& mission) {
    std::set<std::string> out = mission.unknown;
    for (const MissionTrigger& trigger : mission.triggers) {
        for (const MissionCall& condition : trigger.conditions)
            if (!condition_kind(condition.name)) out.insert("Cnd_" + condition.name);
        for (const MissionCall& action : trigger.actions)
            if (!MissionRunner::knows_action(action.name)) out.insert("Act_" + action.name);
    }
    return out;
}

MissionRunner::MissionRunner(Mission mission, MissionWorld& world) : mission_(std::move(mission)), world_(world) {
    build_groups();
    triggers_.resize(mission_.triggers.size());
    for (size_t i = 0; i < triggers_.size(); ++i)
        if (mission_.triggers[i].active) arm(i);
}

void MissionRunner::add_to_group(const std::string& group, const std::string& ship) {
    std::vector<std::string>& list = groups_[lower(group)];
    if (std::none_of(list.begin(), list.end(), [&](const std::string& s) { return same_name(s, ship); }))
        list.push_back(ship);
}

// Of a name defined twice the first counts.
void MissionRunner::build_groups() {
    std::set<std::string> seen;
    for (const MissionFormation& formation : mission_.formations) {
        if (!seen.insert(lower(formation.nickname)).second) continue;
        for (const std::string& ship : formation.ships) {
            add_to_group(formation.nickname, ship);
            for (const std::string& label : formation.labels) add_to_group(label, ship);
        }
    }
    for (const MissionShip& ship : mission_.ships)
        for (const std::string& label : ship.labels) add_to_group(label, ship.nickname);
    for (const MissionSolar& solar : mission_.solars)
        for (const std::string& label : solar.labels) add_to_group(label, solar.nickname);
}

std::vector<std::string> MissionRunner::members(const std::string& name) const {
    if (same_name(name, "Player")) return {"Player"};
    if (const MissionShip* ship = find_named(mission_.ships, name)) return {ship->nickname};
    if (const MissionSolar* solar = find_named(mission_.solars, name)) return {solar->nickname};
    const auto group = groups_.find(lower(name));
    if (group != groups_.end()) return group->second;
    return {name};
}

bool MissionRunner::contains(const std::string& group, const std::string& name) const {
    if (same_name(group, "ANY")) return true;
    const std::vector<std::string> list = members(group);
    return std::any_of(list.begin(), list.end(), [&](const std::string& s) { return same_name(s, name); });
}

std::vector<const MissionTrigger*> MissionRunner::waiting() const {
    std::vector<const MissionTrigger*> out;
    for (size_t i = 0; i < triggers_.size(); ++i)
        if (triggers_[i].state == State::Waiting) out.push_back(&mission_.triggers[i]);
    return out;
}

int MissionRunner::trigger_index(const std::string& name) const {
    for (size_t i = 0; i < mission_.triggers.size(); ++i)
        if (same_name(mission_.triggers[i].nickname, name)) return static_cast<int>(i);
    return -1;
}

void MissionRunner::arm(size_t at) {
    Trigger& trigger = triggers_[at];
    trigger.state = State::Waiting;
    trigger.since = time_;
    trigger.watches.assign(mission_.triggers[at].conditions.size(), {});
}

bool MissionRunner::resume(const std::string& trigger) {
    const int at = trigger_index(trigger);
    if (at < 0) return false;
    for (Trigger& each : triggers_) each.state = State::Idle;
    talks_.clear();
    events_.clear();
    ships_.clear();  // gone with the world; the save builds them anew
    arm(static_cast<size_t>(at));
    return true;
}

std::vector<size_t> MissionRunner::armed_by(size_t at) const {
    std::vector<size_t> out;
    for (const MissionCall& action : mission_.triggers[at].actions) {
        if (!same_name(action.name, "ActTrig") || action.args.empty()) continue;
        const int next = trigger_index(action.args[0].text);
        if (next >= 0) out.push_back(static_cast<size_t>(next));
    }
    return out;
}

// Triggers that wait for nothing but time, and fail the mission themselves or arm one of these.
std::vector<bool> MissionRunner::countdowns() const {
    std::vector<bool> counting(triggers_.size(), false);
    for (bool grown = true; grown;) {
        grown = false;
        for (size_t i = 0; i < triggers_.size(); ++i) {
            const MissionTrigger& each = mission_.triggers[i];
            if (counting[i] || !waits_for_time(each)) continue;
            const std::vector<size_t> next = armed_by(i);
            if (!fails(each) && std::none_of(next.begin(), next.end(), [&](size_t at) { return counting[at]; }))
                continue;
            counting[i] = grown = true;
        }
    }
    return counting;
}

// At a Save act the original writes only the trigger the act names, none of the armed ones (content.dll 0x06ebabb0),
// so no countdown outlives a load there.
void MissionRunner::reset_countdowns(const std::string& trigger) {
    const int saved = trigger_index(trigger);
    if (saved < 0) return;
    std::vector<bool> anew(triggers_.size(), false);
    std::vector<size_t> todo{static_cast<size_t>(saved)};
    for (size_t k = 0; k < todo.size(); ++k)
        for (const size_t next : armed_by(todo[k])) {
            if (anew[next]) continue;
            anew[next] = true;
            if (all_of_kind(mission_.triggers[next], "True")) todo.push_back(next);  // fires at once
        }
    const std::vector<bool> counting = countdowns();
    for (size_t i = 0; i < triggers_.size(); ++i) {
        if (!counting[i] || triggers_[i].state != State::Waiting) continue;
        if (anew[i])
            arm(i);
        else
            triggers_[i].state = State::Idle;
    }
}

void MissionRunner::Watch::io(Archive& a) {
    a(count, held_since, happened);
}

void MissionRunner::Trigger::io(Archive& a) {
    a(state, since, fired_step, watches);
}

void MissionRunner::Life::io(Archive& a) {
    a(alive);
}

void MissionRunner::io(Archive& a) {
    a(triggers_, groups_, ships_, events_, in_lane_, vibes_, outcome_, outcome_ids_, time_, step_, showed_objective_);
    const auto fits = [](bool good) {
        if (!good) throw std::runtime_error("state: not of this mission file");
    };
    fits(triggers_.size() == mission_.triggers.size());
    for (size_t i = 0; i < triggers_.size(); ++i)
        fits(triggers_[i].watches.empty() || triggers_[i].watches.size() == mission_.triggers[i].conditions.size());
    // A talk points into the mission: written as the number of its dialog.
    const std::uint32_t talks = a.count(talks_.size());
    if (a.loading()) talks_.assign(talks, {});
    for (Talk& talk : talks_) {
        auto dialog = static_cast<std::uint32_t>(a.loading() ? 0 : talk.dialog - mission_.dialogs.data());
        auto line = static_cast<std::uint32_t>(talk.line);
        a(dialog, line, talk.ready, talk.speaking);
        if (!a.loading()) continue;
        fits(dialog < mission_.dialogs.size() && line < mission_.dialogs[dialog].lines.size());
        talk.dialog = &mission_.dialogs[dialog];
        talk.line = line;
    }
}

void MissionRunner::post(MissionEvent event) {
    events_.push_back(std::move(event));
}

// One step: what waits for nothing but the state goes first, then one event after the other.
void MissionRunner::step(double seconds) {
    if (outcome_ != MissionOutcome::Running) return;
    time_ += seconds;
    ++step_;
    settle();
    while (!events_.empty() && outcome_ == MissionOutcome::Running) {
        const MissionEvent event = std::move(events_.front());
        events_.pop_front();
        apply(event);
        settle();
    }
    talk();
}

// Fires until nothing is ready. A trigger fires once a step at most, so this ends.
void MissionRunner::settle() {
    bool fired = true;
    while (fired) {
        fired = false;
        for (size_t i = 0; i < triggers_.size(); ++i) {
            if (outcome_ != MissionOutcome::Running) return;
            if (triggers_[i].state != State::Waiting || triggers_[i].fired_step == step_ || !ready(i)) continue;
            fire(i);
            fired = true;
        }
    }
}

bool MissionRunner::ready(size_t at) {
    const MissionTrigger& trigger = mission_.triggers[at];
    bool all = true;
    for (size_t c = 0; c < trigger.conditions.size(); ++c)
        all = met(trigger.conditions[c], at, triggers_[at].watches[c]) && all;
    return all;
}

void MissionRunner::fire(size_t at) {
    triggers_[at].fired_step = step_;
    if (mission_.triggers[at].repeatable)
        arm(at);
    else
        triggers_[at].state = State::Fired;
    showed_objective_ = false;
    for (const MissionCall& action : mission_.triggers[at].actions) run(action);
}

bool MissionRunner::met(const MissionCall& condition, size_t at, Watch& watch) {
    const ConditionKind* kind = condition_kind(condition.name);
    if (!kind) {
        unknown_.insert("Cnd_" + condition.name);
        return false;
    }
    switch (kind->test) {
        case Test::True:
            return true;
        case Test::Timer:
            return timer_met(condition, at);
        case Test::WatchTrigger:
            return watch_met(condition);
        case Test::Destroyed:
            return watch.happened;
        case Test::DistShip:
        case Test::DistVec:
        case Test::DistVecLabel:
            return distance_met(condition, mission_.triggers[at].system, watch);
        case Test::HealthDec:
            return health_met(condition);
        case Test::ProjHit:
            return static_cast<float>(watch.count) >= amount(condition, 1);
        case Test::InSpace: {  // "true|false": is the player out there
            Vec3 spot;
            return world_.position("Player", spot) == (word(condition, 0).empty() || yes(condition, 0));
        }
        case Test::InZone: {  // "true|false, ship, zone": no zone is known by that name (assumed), nobody is inside
            Vec3 spot;
            return !yes(condition, 0) && world_.position(word(condition, 1), spot);
        }
        case Test::DistCircle:
            return circle_met(condition);
        case Test::WatchVibe:
            return vibe_met(condition);
        case Test::HasMission:  // "yes|no": a job of the board is never beside a mission of the story
            return !same_name(word(condition, 0), "yes");
        case Test::InLane:  // "true|false, ship": is it in a trade lane (the lanes the player and the fleet ride)
            return (in_lane_.count(lower(word(condition, 1))) != 0) == yes(condition, 0);
        case Test::Tether:
            return tether_met(condition, watch);
        case Test::Event:
            return watch.happened;
    }
    return false;
}

// The clock also runs while the player is on a base, as in the original: only RUN_IN_SPACE_ONLY would stop it there.
// That word and a second value (a random time between both) are in no mission, so they are not read.
bool MissionRunner::timer_met(const MissionCall& condition, size_t at) const {
    return time_ - triggers_[at].since >= amount(condition, 0);
}

// "name, ON|ACTIVE|OFF|COMPLETE": is that trigger waiting, not waiting, or has it fired.
bool MissionRunner::watch_met(const MissionCall& condition) const {
    const int at = trigger_index(word(condition, 0));
    const State state = at < 0 ? State::Idle : triggers_[static_cast<size_t>(at)].state;
    const std::string mode = lower(word(condition, 1));
    if (mode == "off") return state != State::Waiting;
    if (mode == "complete") return state == State::Fired;
    return state == State::Waiting;
}

bool MissionRunner::any_left(const std::string& name) const {
    const std::vector<std::string> names = members(name);
    return std::any_of(names.begin(), names.end(), [&](const std::string& each) {
        const auto ship = ships_.find(lower(each));
        return ship != ships_.end() && ship->second.alive;
    });
}

// "target, count, kind, by". The kind: EXPLODE, SILENT (docked, expired or taken away), ALL, or ALL_IGNORE_LANDING,
// which takes both but only while the player is in space, and which is also what counts without a word.
bool MissionRunner::loss_counts(const MissionCall& condition, const MissionEvent& loss) const {
    if (!contains(word(condition, 0), loss.a)) return false;
    if (condition.args.size() > 3 && !contains(word(condition, 3), loss.b)) return false;
    const bool silent = loss.c == kSilentLoss;
    const std::string kind = word(condition, 2);
    if (same_name(kind, "EXPLODE")) return !silent;
    if (same_name(kind, "SILENT")) return silent;
    Vec3 spot;
    return same_name(kind, "ALL") || world_.position("Player", spot);
}

// "inside|outside, name, x, y, z, range" for DistVec; with a label "inside, any, label, x, y, z, range".
bool MissionRunner::near_any(const MissionCall& condition) const {
    const bool labelled = condition_kind(condition.name)->test == Test::DistVecLabel;
    const size_t first = labelled ? 3 : 2;
    const Vec3 centre{amount(condition, first), amount(condition, first + 1), amount(condition, first + 2)};
    const float range = amount(condition, first + 3);
    const bool inside = same_name(word(condition, 0), "inside");
    for (const std::string& name : members(word(condition, first - 1))) {
        Vec3 at;
        if (world_.position(name, at) && (length(at - centre) <= range) == inside) return true;
    }
    return false;
}

// With seconds after the range ("..., range, seconds") it has to hold that long without a break; the distance to a
// point has one more argument after them (TICK_AWAY), which DistShip has only sometimes.
bool MissionRunner::distance_met(const MissionCall& condition, const std::string& system, Watch& watch) const {
    const Test test = condition_kind(condition.name)->test;
    size_t after = 4;  // DistShip: inside|outside, a, b, range
    bool holds = false;
    if (test == Test::DistShip) {
        Vec3 a;
        Vec3 b;
        if (world_.position(members(word(condition, 1)).front(), a) &&
            world_.position(members(word(condition, 2)).front(), b))
            holds = (length(a - b) <= amount(condition, 3)) == same_name(word(condition, 0), "inside");
    } else {
        after = test == Test::DistVecLabel ? 7 : 6;
        const bool inside = same_name(word(condition, 0), "inside");
        // "outside" counts only in the trigger's system: M04 leaves Liberty before the trigger that switches the
        // distance to the jump gate off has run.
        const bool elsewhere = !inside && !system.empty() && !same_name(system, "ANY") && !world_.player_in(system);
        holds = !elsewhere && near_any(condition);
    }
    const size_t needed = test == Test::DistShip ? after : after + 1;
    const double seconds = condition.args.size() > needed ? amount(condition, after) : 0.0f;
    if (!holds) {
        watch.held_since = -1;
        return false;
    }
    if (watch.held_since < 0) watch.held_since = time_;
    return time_ - watch.held_since >= seconds;
}

// "ship, ring": the ship is at the ring. ponytail: the ring is a model of 109 across (measured on the track rings of
// Br05); being inside a ball of that size around its centre counts as flying through it.
bool MissionRunner::circle_met(const MissionCall& condition) const {
    constexpr float kRingRange = 110;
    Vec3 ring;
    if (!world_.position(word(condition, 1), ring)) return false;
    for (const std::string& name : members(word(condition, 0))) {
        Vec3 at;
        if (world_.position(name, at) && length(at - ring) <= kRingRange) return true;
    }
    return false;
}

// "ship, other, range, seconds[, more]": the two are farther apart than `range` for that long without a break (assumed;
// the third number of M04's lines, 2500, is not used).
bool MissionRunner::tether_met(const MissionCall& condition, Watch& watch) const {
    Vec3 a;
    Vec3 b;
    const std::vector<std::string> ships = members(word(condition, 0));
    const bool apart = !ships.empty() && world_.position(ships.front(), a) &&
                       world_.position(members(word(condition, 1)).front(), b) && length(a - b) > amount(condition, 2);
    if (!apart) {
        watch.held_since = -1;
        return false;
    }
    if (watch.held_since < 0) watch.held_since = time_;
    return time_ - watch.held_since >= amount(condition, 3);
}

// "ship, share": its health is down to that share or below (assumed).
bool MissionRunner::health_met(const MissionCall& condition) const {
    for (const std::string& name : members(word(condition, 0))) {
        const auto ship = ships_.find(lower(name));
        if (ship != ships_.end() && ship->second.alive && world_.health(name) <= amount(condition, 1)) return true;
    }
    return false;
}

void MissionRunner::apply(const MissionEvent& event) {
    if (event.type == MissionEvent::Type::Destroyed) {
        const auto ship = ships_.find(lower(event.a));
        if (ship != ships_.end()) ship->second.alive = false;
    }
    if (event.type == MissionEvent::Type::CommDone) line_done(event.a);
    if (event.type == MissionEvent::Type::LaneEntered) in_lane_.insert(lower(event.a));
    if (event.type == MissionEvent::Type::LaneLeft || event.type == MissionEvent::Type::Destroyed)
        in_lane_.erase(lower(event.a));
    for (size_t i = 0; i < triggers_.size(); ++i) {
        if (triggers_[i].state != State::Waiting) continue;
        for (size_t c = 0; c < mission_.triggers[i].conditions.size(); ++c)
            count(mission_.triggers[i].conditions[c], event, triggers_[i].watches[c]);
    }
}

void MissionRunner::count(const MissionCall& condition, const MissionEvent& event, Watch& watch) {
    const ConditionKind* kind = condition_kind(condition.name);
    if (!kind) return;
    if (kind->test == Test::Destroyed && event.type == MissionEvent::Type::Destroyed) {
        if (!loss_counts(condition, event)) return;
        ++watch.count;
        // Without a count, or with -1: this loss leaves none of them. Losses before the trigger waited do not count.
        const int wanted = condition.args.size() > 1 ? to_int(amount(condition, 1)) : -1;
        watch.happened = watch.happened || (wanted < 0 ? !any_left(word(condition, 0)) : watch.count >= wanted);
    } else if (kind->test == Test::ProjHit && event.type == MissionEvent::Type::Hit) {
        // "target, hits, shooter"
        if (contains(word(condition, 0), event.a) &&
            (condition.args.size() < 3 || contains(word(condition, 2), event.b)))
            ++watch.count;
    } else if (kind->test == Test::Event && event.type == kind->event) {
        watch.happened = watch.happened || matches(condition, event);
    }
}

bool MissionRunner::matches(const MissionCall& condition, const MissionEvent& event) const {
    const size_t words = condition.args.size();
    switch (event.type) {
        case MissionEvent::Type::SpaceEnter:
        case MissionEvent::Type::SpaceExit:
        case MissionEvent::Type::PlayerLaunched:
        case MissionEvent::Type::SystemExit:
        case MissionEvent::Type::PopupClosed:
            return true;  // "no_params" or the button
        case MissionEvent::Type::LaunchDone:
            return contains(word(condition, 0), event.a) && (words < 2 || fits(word(condition, 1), event.b) ||
                                                             (!event.c.empty() && fits(word(condition, 1), event.c)));
        case MissionEvent::Type::PlayerSystemEnter:  // "system[, system left]"
            return fits(word(condition, 0), event.a) && (words < 2 || fits(word(condition, 1), event.b));
        case MissionEvent::Type::JumpDone:
            return fits(word(condition, 0), event.a);
        case MissionEvent::Type::LaneEntered:
            return contains(word(condition, 0), event.a) && fits(word(condition, 1), event.b) &&
                   fits(word(condition, 2), event.c);
        case MissionEvent::Type::LaneLeft:  // "ship, ring left at[, ring got on at]"
            return contains(word(condition, 0), event.a) && fits(word(condition, 1), event.c) &&
                   (words < 3 || fits(word(condition, 2), event.b));
        case MissionEvent::Type::SystemEnter: {  // "system, ship, ..."
            if (!fits(word(condition, 0), event.a)) return false;
            for (size_t i = 1; i < words; ++i)
                if (contains(word(condition, i), event.b)) return true;
            return words < 2;
        }
        default:
            return fields_fit(condition, event);
    }
}

}  // namespace fl
