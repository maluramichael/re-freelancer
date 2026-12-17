// The frame of a running mission: what happens in the game goes to the runner, one tick after the other.
#include "game/story.h"

#include "core/files.h"
#include "core/text.h"
#include "game/voyage.h"

namespace fl {
namespace {

// Where the player flies in somebody's formation: behind and beside, in the leader's axes.
// ponytail: one place for all leaders; pl_pos of formations.ini when a mission needs the exact one.
constexpr Vec3 kWingPlace{60, 30, 150};
constexpr float kPickUp = 150;  // how close the ship has to come to loot to take it

// The fuses Freelancer.ini lists that end with the ship blowing up, and after how long.
std::map<std::string, double> load_death_fuses(const Install& install) {
    std::map<std::string, double> fuses;
    for (const DataFile& file : install.data_files) {
        if (!same_name(file.key, "fuses") || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path)))
            if (same_name(section.name, "fuse") && find_entry(section, "death_fuse")) {
                const IniEntry* lifetime = find_entry(section, "lifetime");
                fuses[lower(text_value(section, "name"))] =
                    lifetime && !lifetime->values.empty() ? number(lifetime->values[0]) : 0;
            }
    }
    return fuses;
}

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
      death_fuses_(load_death_fuses(install)),
      runner_(load_mission(install, mission), *this) {}

std::string next_mission(const std::string& name) {
    static const char* const order[] = {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06",
                                        "M07",  "M08",  "M09", "M10", "M11", "M12", "M13"};
    for (size_t i = 0; i + 1 < sizeof(order) / sizeof(order[0]); ++i)
        if (same_name(name, order[i])) return order[i + 1];
    return "";
}

void Story::finish() {
    formation_.clear();
    picked_.clear();
    popups_.clear();
    comm_.clear();
    fleet_.clear();
    voyage_.skirmish().take_events();
    voyage_.space().clear_rules();
}

std::string Story::start_system() const {
    for (const MissionTrigger& trigger : runner_.mission().triggers)  // the way to the offer's base, from the start
        for (const MissionCall& action : trigger.actions)
            if (trigger.active && same_name(action.name, "NNPath") && action.args.size() > 3)
                return action.args[3].text;
    for (const MissionTrigger& trigger : runner_.mission().triggers)
        for (const MissionCall& condition : trigger.conditions)
            if (same_name(condition.name, "SpaceEnter") && !trigger.system.empty()) return trigger.system;
    return "";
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
    if (space.current_order() == Order::None)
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
            break;
        case SpaceEvent::Type::Docked:  // watch_place sees it
            break;
    }
}

// ponytail: the ships of the system left stay behind, except those a waiting NPCSystemEnter names for the new one: they
// come through the gate with the player and stand beside them (assumed; the files only say the mission waits for them).
void Story::leave_system(const std::string& system) {
    std::vector<std::string> bring;
    for (const MissionTrigger* trigger : runner_.waiting())
        for (const MissionCall& condition : trigger->conditions) {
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
        ShipState state = player;
        state.position = player.position + transform_direction(player.rotation, {150, 0, -250});
        fleet_.set_state(name, state);
        voyage_.skirmish().carry(fleet_.id(name));
    }
    solars_.clear();
    docks_.clear();
    formation_.clear();
}

// Flying into loot picks it up.
void Story::take_loot() {
    const Vec3 at = voyage_.space().ship().position;
    for (auto it = loot_.begin(); it != loot_.end();) {
        if (length(it->second - at) > kPickUp) {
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
            if (!saved_.empty()) post(MissionEvent::Type::LaunchDone, "Player", "");
            post(MissionEvent::Type::SpaceEnter);
        } else
            post(MissionEvent::Type::BaseEnter, docked);
    }
    if (docked != docked_) {
        if (!docked.empty()) {
            break_formation();
            post(MissionEvent::Type::SpaceExit);
            post(MissionEvent::Type::BaseEnter, docked);
        } else {
            post(MissionEvent::Type::BaseExit, docked_);
            post(MissionEvent::Type::SpaceEnter);
            post(MissionEvent::Type::LaunchDone, "Player", docked_);
        }
        docked_ = docked;
        room_.clear();
    }
    Visit* visit = voyage_.visit();
    if (!visit) return;
    if (visit->room() != room_) {
        if (!room_.empty()) post(MissionEvent::Type::RoomExit, room_, docked_);
        room_ = visit->room();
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
    if (paused()) return;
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
    comm_.update(kTick, volume_);
    for (const std::string& line : comm_.take_finished()) post(MissionEvent::Type::CommDone, line);
    runner_.step(kTick);
    if (land_.empty()) return;
    const std::string base = land_;
    land_.clear();
    voyage_.land(base);
}

std::string Story::system_of(const std::string& trigger) const {
    const MissionTrigger* found = find_named(runner_.mission().triggers, trigger);
    return found ? found->system : "";
}

// ponytail: the original loads the whole saved state; here the ships go and the trigger of the save builds it anew.
// The room scripts a mission added before the save point are not kept (a save has only the trigger's name).
bool Story::restore(const std::string& trigger) {
    formation_.clear();
    picked_.clear();
    popups_.clear();
    comm_.clear();
    fleet_.clear();
    voyage_.skirmish().take_events();
    voyage_.space().permits().maneuvers_locked = false;
    if (!runner_.resume(trigger)) return false;
    saved_ = trigger;
    return true;
}

bool Story::lost() {
    if (saved_.empty() || !restore(saved_)) return false;
    post(MissionEvent::Type::LaunchDone, "Player", "");  // a save point named for a launch waits for it, as after one
    post(MissionEvent::Type::SpaceEnter);
    return true;
}

}  // namespace fl
