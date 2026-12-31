// The frame of a running mission: what happens in the game goes to the runner, one tick after the other.
#include "game/story.h"

#include <iterator>

#include "core/files.h"
#include "core/text.h"
#include "game/state_io.h"
#include "game/voyage.h"

namespace fl {
namespace {

// Where the player flies in somebody's formation: behind and beside, in the leader's axes.
// ponytail: one place for all leaders; pl_pos of formations.ini when a mission needs the exact one.
constexpr Vec3 kWingPlace{60, 30, 150};
constexpr float kPickUp = 150;  // how close the ship has to come to loot to take it
// Of the saved state; a new one whenever an io() list changes, older saves then go on from their trigger alone.
constexpr std::uint32_t kStateVersion = 9;  // 7: the ambient scripts, 8: no standings, 9: the music
constexpr std::uint32_t kOldestRead = 6;

bool steers(const Controls& controls) {
    return controls.pitch != 0 || controls.yaw != 0 || controls.roll != 0 || controls.strafe != 0 ||
           controls.throttle != 0 || controls.thruster || controls.reverse || controls.toggle_cruise;
}

}  // namespace

Story::Story(Voyage& voyage, const Install& install, const Texts& texts, const std::string& mission, Mixer* mixer)
    : voyage_(voyage),
      name_(mission),
      install_(install),
      texts_(texts),
      mixer_(mixer),
      voices_(install),
      comm_(voices_, texts, mixer),
      shapes_(load_formation_shapes(install)),
      fleet_(voyage.space(), voyage.skirmish(), shapes_),
      fuses_(load_fuses(install)),
      runner_(load_mission(install, mission), *this) {}

namespace {

struct Chapter {
    const char* mission;
    int rank;
    int worth;  // see worth_before()
};
constexpr Chapter kStory[] = {{"M01a", 0, 0},     {"M01b", 1, 0},     {"M02", 3, 3500},   {"M03", 5, 5200},
                              {"M04", 7, 7000},   {"M05", 9, 10000},  {"M06", 11, 16000}, {"M07", 12, 0},
                              {"M08", 14, 36000}, {"M09", 16, 30000}, {"M10", 17, 0},     {"M11", 17, 0},
                              {"M12", 17, 0},     {"M13", 17, 0}};
constexpr int kRankAfterTheStory = 18;

}  // namespace

std::string next_mission(const std::string& name) {
    for (size_t i = 0; i + 1 < std::size(kStory); ++i)
        if (same_name(name, kStory[i].mission)) return kStory[i + 1].mission;
    return "";
}

int rank_in_mission(const std::string& name) {
    for (const Chapter& chapter : kStory)
        if (same_name(name, chapter.mission)) return chapter.rank;
    return name.empty() ? kRankAfterTheStory : 0;
}

int worth_before(const std::string& mission) {
    for (const Chapter& chapter : kStory)
        if (same_name(mission, chapter.mission)) return chapter.worth;
    return 0;
}

void Story::finish() {
    end_camera();
    formation_.clear();
    picked_.clear();
    popups_.clear();
    comm_.clear();
    fleet_.clear();
    end_music();
    voyage_.skirmish().take_events();
    voyage_.space().clear_rules();
}

std::string Story::offer_system() const {
    for (const MissionTrigger& trigger : runner_.mission().triggers)
        for (const MissionCall& action : trigger.actions)
            if (trigger.active && same_name(action.name, "NNPath") && action.args.size() > 3)
                return action.args[3].text;
    return "";
}

std::string Story::start_system() const {
    std::string offer = offer_system();
    if (!offer.empty()) return offer;
    for (const MissionTrigger& trigger : runner_.mission().triggers)
        for (const MissionCall& condition : trigger.conditions)
            if (same_name(condition.name, "SpaceEnter") && !trigger.system.empty()) return trigger.system;
    return "";
}

namespace {

bool is_space_condition(const MissionCall& condition) {
    return same_name(condition.name, "SpaceEnter") || same_name(condition.name, "PlayerLaunch") ||
           same_name(condition.name, "LaunchComplete");
}

bool fires_at_once(const MissionTrigger& trigger) {
    for (const MissionCall& condition : trigger.conditions)
        if (same_name(condition.name, "True")) return true;
    return false;
}

// Breadth first from the triggers in `queue`, then what they arm: the first place the player is waited for. found is
// false if the triggers wait for none (ponytail: depth is not limited, the sets are small).
std::string first_place(const Mission& mission, std::vector<const MissionTrigger*> queue, std::string& room,
                        bool& found) {
    found = true;
    for (size_t i = 0; i < queue.size(); ++i) {
        const MissionTrigger& trigger = *queue[i];
        for (const MissionCall& condition : trigger.conditions) {
            if (same_name(condition.name, "BaseEnter") && !condition.args.empty()) return condition.args[0].text;
            if (same_name(condition.name, "LocEnter") && condition.args.size() > 1) {
                room = condition.args[0].text;
                return condition.args[1].text;
            }
            if (is_space_condition(condition)) return "";
        }
        for (const MissionCall& action : trigger.actions) {
            const MissionTrigger* next = same_name(action.name, "ActTrig") && !action.args.empty()
                                             ? find_named(mission.triggers, action.args[0].text)
                                             : nullptr;
            if (next && std::find(queue.begin(), queue.end(), next) == queue.end()) queue.push_back(next);
        }
    }
    found = false;
    return "";
}

}  // namespace

std::string Story::start_base(std::string& room) const {
    room.clear();
    const Mission& mission = runner_.mission();
    std::vector<const MissionTrigger*> starting, active;
    for (const MissionTrigger& trigger : mission.triggers) {
        if (!trigger.active) continue;
        active.push_back(&trigger);
        if (fires_at_once(trigger)) starting.push_back(&trigger);
    }
    // What the triggers that fire at once lead to decides first: M01a waits for its base from the start, but only for
    // after the first scene in space.
    bool found = false;
    const std::string base = first_place(mission, starting, room, found);
    return found ? base : first_place(mission, active, room, found);
}

void Story::post(MissionEvent::Type type, const std::string& a, const std::string& b, const std::string& c) {
    runner_.post({type, a, b, c});
}

void Story::break_formation() {
    if (formation_.empty()) return;
    formation_.clear();
    post(MissionEvent::Type::Maneuver, "formation", "inverse");
}

void Story::form_up() {
    const Permits& permits = voyage_.space().permits();
    if (!permits.formation_maneuver || permits.maneuvers_locked || !fleet_.fighter(picked_)) return;
    voyage_.space().order(Order::None);
    formation_ = picked_;
    formation_way_.forget();
    leader_rode_ = false;
    post(MissionEvent::Type::Maneuver, "formation", formation_);
}

void Story::take_over(Helm& helm) {
    if (formation_.empty()) return;
    Space& space = voyage_.space();
    const Fighter* leader = fleet_.fighter(formation_);
    const bool locked = space.permits().maneuvers_locked;
    const bool other = space.current_order() == Order::Goto || space.current_order() == Order::Dock;
    const bool own = steers(helm.controls) || other || voyage_.skirmish().fighting();
    if (!leader || !leader->alive || (!locked && own)) {
        break_formation();
        return;
    }
    LaneRide ride;
    const bool rides = fleet_.riding(formation_, ride);
    if (rides && !leader_rode_) space.join(ride);
    leader_rode_ = rides;
    if (space.current_order() != Order::None) return;
    const Vec3 place = leader->ship.position + transform_direction(leader->ship.rotation, kWingPlace);
    if (const std::optional<Vec3> point = formation_way_.next(space.sector(), space.ship().position, place))
        helm.controls = fly_towards(space.ship(), space.stats(), *point, 0);
    else
        helm.controls = keep_station(space.ship(), space.stats(), leader->ship, kWingPlace);
}

void Story::hear(const SpaceEvent& event) {
    switch (event.type) {
        case SpaceEvent::Type::LaneEntered:
        case SpaceEvent::Type::LanePassed:
            post(MissionEvent::Type::LaneEntered, "Player", event.name, event.next);
            break;
        case SpaceEvent::Type::LaneLeft:
            post(MissionEvent::Type::LaneLeft, "Player", event.next, event.name);
            break;
        case SpaceEvent::Type::Ordered:
            if (event.order == Order::Dock) post(MissionEvent::Type::Maneuver, "Dock", event.name);
            break;
        case SpaceEvent::Type::Jumped:
            post(MissionEvent::Type::SystemExit);
            post(MissionEvent::Type::SystemEnter, event.name, "Player");
            post(MissionEvent::Type::PlayerSystemEnter, event.name, event.next);
            post(MissionEvent::Type::JumpDone, event.name);
            for (const std::string& ship : brought_) post(MissionEvent::Type::SystemEnter, event.name, ship);
            brought_.clear();
            break;
        case SpaceEvent::Type::Docked:   // watch_place sees it
        case SpaceEvent::Type::Refused:  // no mission meets one, see Voyage::refuse_docks
            break;
    }
}

// The triggers that wait now for the ships of the next system, or that a trigger waiting for the player's arrival there
// arms (M11: the arrival arms the wait for the wing), also by way of triggers that hold at once (M10: two steps).
std::vector<const MissionTrigger*> Story::waiting_for_arrival(const std::string& system) const {
    std::vector<const MissionTrigger*> found = runner_.waiting();
    const size_t waiting = found.size();
    for (size_t i = 0; i < found.size(); ++i) {
        bool arms = false;
        for (const MissionCall& condition : found[i]->conditions)
            arms = arms || (i < waiting ? same_name(condition.name, "SystemEnter") && !condition.args.empty() &&
                                              same_name(condition.args[0].text, system)
                                        : same_name(condition.name, "True"));
        if (!arms) continue;
        for (const MissionCall& action : found[i]->actions)
            if (const MissionTrigger* armed = same_name(action.name, "ActTrig") && !action.args.empty()
                                                  ? find_named(runner_.mission().triggers, action.args[0].text)
                                                  : nullptr)
                if (std::find(found.begin() + static_cast<std::ptrdiff_t>(waiting), found.end(), armed) == found.end())
                    found.push_back(armed);
    }
    return found;
}

// ponytail: the ships of the system left stay behind, except those a waiting NPCSystemEnter names for the new one: they
// come through the gate with the player and stand beside them (assumed; the files only say the mission waits for them).
// The same for a ship that a trigger of the new system wants near the player (M04: Juni in Iw03).
void Story::leave_system(const std::string& system) {
    std::vector<std::string> bring;
    for (const MissionTrigger* trigger : waiting_for_arrival(system))
        for (const MissionCall& condition : trigger->conditions) {
            if (same_name(condition.name, "DistShip") && same_name(trigger->system, system) &&
                condition.args.size() > 2 && same_name(condition.args[0].text, "inside") &&
                same_name(condition.args[1].text, "Player"))
                bring.push_back(condition.args[2].text);
            if (!same_name(condition.name, "NPCSystemEnter") || condition.args.empty()) continue;
            if (!same_name(condition.args[0].text, system)) continue;
            for (size_t i = 1; i < condition.args.size(); ++i)
                if (!same_name(condition.args[i].text, "Player")) bring.push_back(condition.args[i].text);
        }
    const ShipState player = voyage_.space().ship();
    for (const std::string& name : fleet_.names()) {
        const auto kept =
            std::find_if(bring.begin(), bring.end(), [&](const std::string& s) { return same_name(s, name); });
        if (kept == bring.end()) {
            fleet_.remove(name);
            continue;
        }
        brought_.push_back(name);  // they arrive after the player (the wait for them is armed by the arrival)
        ShipState state = player;
        state.position = player.position + transform_direction(player.rotation, {150, 0, -250});
        fleet_.set_state(name, state);
        voyage_.skirmish().carry(fleet_.id(name));
    }
    solars_.clear();
    docks_.clear();
    formation_.clear();
    end_music();  // freelancer.exe 0x005545a0
}

// Flying into loot picks it up, and the tractor beam takes it from as far as it reaches.
void Story::take_loot() {
    const Vec3 at = voyage_.space().ship().position;
    const float reach = std::max(kPickUp, voyage_.skirmish().take_reach());
    for (auto it = loot_.begin(); it != loot_.end();) {
        if (length(it->second - at) > reach) {
            ++it;
            continue;
        }
        cargo_.insert(it->first);
        post(MissionEvent::Type::LootTaken, it->first, "Player");
        it = loot_.erase(it);
    }
}

void Story::hear_battle() {
    for (const BattleEvent& event : voyage_.skirmish().take_events()) {
        if (event.type != BattleEvent::Type::Hit && event.type != BattleEvent::Type::Destroyed) continue;
        const std::string ship = fleet_.name(event.ship);
        if (ship.empty()) continue;
        if (event.type == BattleEvent::Type::Hit) fleet_.provoke(ship);
        if (event.type == BattleEvent::Type::Destroyed) wrecks_[lower(ship)] = event.position;
        post(event.type == BattleEvent::Type::Hit ? MissionEvent::Type::Hit : MissionEvent::Type::Destroyed, ship,
             fleet_.name(event.by));
    }
}

void Story::watch_place() {
    const std::string docked = voyage_.docked();
    if (!started_) {
        started_ = true;
        docked_ = docked;
        if (docked.empty()) {
            // Loaded at a launch save point: its trigger waits for the launch, and what it arms for the arrival.
            if (!saved_.empty()) {
                post(MissionEvent::Type::PlayerLaunched);
                post(MissionEvent::Type::LaunchDone, "Player", "");
            }
            post(MissionEvent::Type::SpaceEnter);
        } else
            post(MissionEvent::Type::BaseEnter, docked);
    }
    if (docked != docked_) {
        if (!docked.empty()) {
            break_formation();
            if (docked_.empty())
                post(MissionEvent::Type::SpaceExit);
            else  // a scene carried the player from one base to another
                post(MissionEvent::Type::BaseExit, docked_);
            post(MissionEvent::Type::BaseEnter, docked);
        } else {
            end_music();  // coming into space loads the system: freelancer.exe 0x0054ab40, 0x005545a0
            post(MissionEvent::Type::BaseExit, docked_);
            post(MissionEvent::Type::PlayerLaunched);
            post(MissionEvent::Type::SpaceEnter);
            const int dock = voyage_.space().sector().find_base(docked_);
            post(MissionEvent::Type::LaunchDone, "Player", docked_,
                 dock < 0 ? "" : voyage_.space().sector().things[static_cast<size_t>(dock)].object.nickname);
        }
        docked_ = docked;
        room_.clear();
    }
    Visit* visit = voyage_.visit();
    if (!visit) return;
    if (visit->room() != room_) {
        if (!room_.empty()) post(MissionEvent::Type::RoomExit, room_, docked_);
        room_ = visit->room();
        played_.clear();
        refused_ = false;
        post(MissionEvent::Type::RoomEnter, room_, docked_);
    }
    visit->set_people(characters());
}

void Story::place_docks() {
    const std::string& system = voyage_.space().sector().system;
    for (const Dock& dock : docks_)
        if (dock.system.empty() || same_name(dock.system, system))
            voyage_.space().add_dock(dock.name, dock.base, dock.place);
}

void Story::tick() {
    if (halted()) return;
    step_ambient();
    if (film_) {
        film_->step();
        if (film_sound_) film_sound_->update(film_->run(), volume_, music_volume_);
        if (film_->run().over()) film_over();
        return;
    }
    if (!started_ && saved_.empty()) keep();  // a loss before the first save point begins the mission again
    watch_place();
    if (docked_.empty()) place_docks();
    play_scenes();
    if (docked_.empty()) {
        hear_battle();  // first: the fleet drops what is gone
        take_loot();
        std::vector<MissionEvent> events;
        fleet_.step(events);
        for (MissionEvent& event : events) runner_.post(std::move(event));
    }
    step_camera();
    comm_.update(kTick, volume_);
    for (const std::string& line : comm_.take_finished()) post(MissionEvent::Type::CommDone, line);
    runner_.step(kTick);
    if (!land_.empty()) {
        const std::string base = land_;
        land_.clear();
        voyage_.land(base, landing_load_.arrive(base));
    }
    preload_landing();
    if (!keep_due_) return;
    keep_due_ = false;
    keep();  // after the tick: what the trigger of the Save act did besides is part of it
}

void Story::Dock::io(Archive& a) {
    a(name, system, base, place);
}

void Story::RoomScene::io(Archive& a) {
    a(file, base, room, relocate, start, relocate_base, offer, autoplay, people);
}

void Story::Ambient::io(Archive& a) {
    a(file, base, room);
}

void Story::io(Archive& a, std::uint32_t version) {
    if (a.loading()) {
        played_.clear();
        refused_ = false;
        ambient_.clear();
        end_music();
        film_sound_.reset();
        film_.reset();
        end_camera();
        formation_way_.forget();
    }
    std::map<std::string, float> standings;  // up to version 7: what SetRep had set, for the end of the mission
    a(solars_, docks_, loot_, cargo_, wrecks_, scenes_, popups_, offering_, objective_, objective_text_, picked_,
      formation_, brought_, leader_rode_, path_);
    if (version < 8) a(standings);
    a(saved_, docked_, room_, started_);
    if (version >= 7) a(ambient_);
    if (version >= 9) a(music_);
    runner_.io(a);
    fleet_.io(a);
    comm_.io(a);
    voyage_.io(a);  // last: read, it writes the save
    for (const auto& standing : standings) voyage_.skirmish().reputation().standing[standing.first] = standing.second;
}

void Story::keep() {
    Archive a;
    std::uint32_t version = kStateVersion;
    std::string mission = name_, trigger = saved_;
    a(version, mission, trigger);
    io(a, version);
    std::uint32_t sum = checksum(a.bytes().data(), a.bytes().size());
    a(sum);
    back_ = std::move(a.bytes());
    if (!saved_.empty()) voyage_.save();  // the beginning is not a save: a new game keeps the old file
}

bool Story::load(const Bytes& state, const std::string& trigger) {
    if (state.size() < sizeof(std::uint32_t)) return false;
    const size_t size = state.size() - sizeof(std::uint32_t);
    if (ByteView{state.data(), state.size()}.read<std::uint32_t>(size) != checksum(state.data(), size)) return false;
    Archive a(ByteView{state.data(), size});
    std::uint32_t version = 0;
    std::string mission, at;
    a(version);
    if (version < kOldestRead || version > kStateVersion) return false;
    a(mission, at);
    if (!same_name(mission, name_) || !same_name(at, trigger)) return false;
    keep_due_ = false;
    land_.clear();
    if (&state != &back_) back_ = state;  // before io(): the save written there holds it; `a` reads back_ on a loss
    io(a, version);
    if (!a.at_end()) throw std::runtime_error("state: more data than this version reads");
    if (!trigger.empty()) runner_.reset_countdowns(trigger);  // the state of the mission's beginning has no save point
    return true;
}

std::string Story::system_of(const std::string& trigger) const {
    const MissionTrigger* found = find_named(runner_.mission().triggers, trigger);
    return found ? found->system : "";
}

// ponytail: a save of an older version, or a damaged one, has no more than the trigger's name: the ships and the room
// scripts added before the save point go, and that trigger builds the mission anew.
bool Story::restore(const std::string& trigger) {
    back_.clear();
    keep_due_ = false;
    formation_.clear();
    picked_.clear();
    popups_.clear();
    comm_.clear();
    fleet_.clear();
    end_music();
    voyage_.skirmish().take_events();
    voyage_.space().permits().maneuvers_locked = false;
    if (!runner_.resume(trigger)) return false;
    saved_ = trigger;
    return true;
}

// A save made on a base (its trigger waits for the launch) goes on as a launch from that base (assumed: the files only
// say what the trigger waits for).
bool Story::saved_on_base() const {
    const MissionTrigger* found = find_named(runner_.mission().triggers, saved_);
    if (!found) return false;
    for (const MissionCall& condition : found->conditions)
        if (same_name(condition.name, "PlayerLaunch") || same_name(condition.name, "LaunchComplete")) return true;
    return false;
}

bool Story::lost() {
    if (runner_.outcome() == MissionOutcome::Succeeded) return false;  // a finished mission is not flown again
    if (!back_.empty() && load(back_, saved_)) return true;
    if (saved_.empty() || !restore(saved_)) return false;
    if (saved_on_base()) {  // both launch events before the arrival, as after a load
        const std::string& base = voyage_.player().base;
        const int dock = voyage_.space().sector().find_base(base);
        post(MissionEvent::Type::PlayerLaunched);
        post(MissionEvent::Type::LaunchDone, "Player", base,
             dock < 0 ? "" : voyage_.space().sector().things[static_cast<size_t>(dock)].object.nickname);
    }
    post(MissionEvent::Type::SpaceEnter);
    return true;
}

}  // namespace fl
