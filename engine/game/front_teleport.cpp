// The teleporter of the options, the tab Cheats that [testing] cheats = 1 brings (the launcher switches it). Every
// story mission, every star system and every base of the data can be jumped to. A flight begun that way saves nothing:
// the player's saved game stays as it was.
#include <algorithm>
#include <cstdio>
#include <utility>

#include "core/text.h"
#include "data/universe.h"
#include "game/front_end.h"
#include "game/story_kit.h"
#include "game/teleport.h"
#include "re/menu_standard.h"

namespace fl {
namespace {

using re::menu::Kind;

std::vector<const char*> pointers(const std::vector<std::string>& names) {
    std::vector<const char*> out;
    out.reserve(names.size());
    for (const std::string& name : names) out.push_back(name.c_str());
    return out;
}

re::menu::Entry row(const char* id, Kind kind, int now, const std::vector<const char*>& names) {
    re::menu::Entry entry{id, re::menu::kTabCheats, kind};
    entry.def = now;
    entry.max = std::max(0, static_cast<int>(names.size()) - 1);
    entry.names = names.empty() ? nullptr : names.data();
    entry.developer = true;
    return entry;
}

const std::vector<const char*> all_kits = {"kit_carried", "kit_fresh", "kit_all"};  // in the order of Kit

}  // namespace

// The lists of the tab, with the places of the chosen system; place 0 is open space.
void FrontEnd::fill_teleporter() {
    if (teleport_missions_.empty()) {
        teleport_missions_ = teleport_missions(install_);
        for (const StarSystem& system : list_systems(install_)) {
            teleport_systems_.push_back(system.nickname);
            const std::string name = names_.name(system.name);
            teleport_labels_[system.nickname] = name.empty() ? system.nickname : name + " (" + system.nickname + ")";
        }
        teleport_labels_["in_space"] = german_ ? "im All" : "in space";
    }
    teleport_places_ = {"in_space"};
    if (!teleport_systems_.empty()) {
        const std::map<std::string, Base> bases = load_bases(install_);
        for (const std::string& base :
             teleport_bases(install_, teleport_systems_[static_cast<size_t>(teleport_system_)])) {
            teleport_places_.push_back(base);
            teleport_labels_[base] = base_title(bases, names_, base);
        }
    }
    mission_choices_ = pointers(teleport_missions_);
    system_choices_ = pointers(teleport_systems_);
    place_choices_ = pointers(teleport_places_);
}

void FrontEnd::teleporter_entries(std::vector<re::menu::Entry>& entries) const {
    entries.push_back(row("tp_kit", Kind::Choice, teleport_kit_, all_kits));
    entries.push_back(row("tp_mission", Kind::Choice, teleport_mission_, mission_choices_));
    entries.push_back(row("tp_go_mission", Kind::Action, 0, {}));
    entries.push_back(row("tp_system", Kind::Choice, teleport_system_, system_choices_));
    entries.push_back(row("tp_place", Kind::Choice, teleport_place_, place_choices_));
    entries.push_back(row("tp_go_place", Kind::Action, 0, {}));
}

// true if the row was one of the teleporter.
bool FrontEnd::teleporter_changed(const std::string& id, int value) {
    if (id == "tp_kit") teleport_kit_ = value;
    if (id == "tp_mission") teleport_mission_ = value;
    if (id == "tp_place") teleport_place_ = value;
    if (id == "tp_system") {
        teleport_system_ = value;
        teleport_place_ = 0;
        teleport_stale_ = true;  // other places: a new menu, once this one is done with the key
    }
    return id.compare(0, 3, "tp_") == 0;
}

// Where the player is: the system the teleporter offers first.
void FrontEnd::teleporter_to_here() {
    fill_teleporter();
    if (!voyage_) return;
    const std::string here = voyage_->space().sector().system;
    for (size_t i = 0; i < teleport_systems_.size(); ++i) {
        if (!same_name(teleport_systems_[i], here) || static_cast<int>(i) == teleport_system_) continue;
        teleport_system_ = static_cast<int>(i);
        teleport_place_ = 0;
        fill_teleporter();
    }
}

// What the menu could not do while it was busy with the key or the click.
void FrontEnd::settle_menu() {
    if (teleport_stale_) {
        teleport_stale_ = false;
        const int tab = options_->tab(), line = options_->row();
        fill_teleporter();
        build_options();
        show_options();
        options_->select(tab, line);
    }
    const std::string action = std::exchange(menu_action_, {});
    if (action == "save_game") save_by_hand();
    if (action == "load_game") {
        options_->close();
        load_game();
    }
    if (action == "tp_go_mission" || action == "tp_go_place") jump(action == "tp_go_mission");
}

// The player as they are now: of the flight, else of the saved game, else as a new game has it.
PlayerState FrontEnd::carried() const {
    if (voyage_) return voyage_->carried();
    const std::vector<SaveSlot> saves = offered_saves();  // the autosave first
    return saves.empty() ? load_new_player(install_) : saves.front().player;
}

void FrontEnd::jump(bool to_mission) {
    try {
        auto voyage = std::make_unique<Voyage>(install_, names_, german_);
        const auto kit = static_cast<Kit>(teleport_kit_);
        PlayerState player = kit == Kit::Fresh ? voyage->carried() : carried();
        // The ship, the money and the standings go along, not what they were busy with.
        player.mission.clear();
        player.resume.clear();
        player.state.clear();
        player.job.clear();
        player.worth_due = 0;
        if (kit == Kit::All) player = full_kit(std::move(player), load_catalog(install_, names_));
        std::string mission;
        if (to_mission) {
            mission = teleport_missions_.at(static_cast<size_t>(teleport_mission_));
            player.done.assign(teleport_missions_.begin(), teleport_missions_.begin() + teleport_mission_);
        }
        voyage->set_player(std::move(player));
        if (to_mission) {
            voyage->begin_mission(mission, &mixer_);
        } else if (teleport_place_ > 0) {
            const std::string base = teleport_places_.at(static_cast<size_t>(teleport_place_));
            voyage->launch(base);
            voyage->land(base);
        } else {
            // At a jump gate or hole, where one comes in; a system without one at its first object.
            const StarSystem system =
                load_system(install_, teleport_systems_.at(static_cast<size_t>(teleport_system_)));
            const auto gate = std::find_if(system.objects.begin(), system.objects.end(),
                                           [](const SystemObject& o) { return !o.goto_system.empty(); });
            voyage->launch(gate != system.objects.end() ? gate->nickname : system.objects.at(0).nickname,
                           system.nickname);
        }
        options_->close();
        std::printf("teleport: %s\n", to_mission        ? mission.c_str()
                                      : teleport_place_ ? teleport_places_[teleport_place_].c_str()
                                                        : teleport_systems_[teleport_system_].c_str());
        start(std::move(voyage), false);
    } catch (const std::exception& error) {
        std::printf("cannot jump: %s\n", error.what());
    }
    std::fflush(stdout);
}

// The switch -mission: like a jump it writes no saved game, so that of the player stays as it was.
void FrontEnd::take_over(const std::string& mission, int time_factor) {
    auto voyage = std::make_unique<Voyage>(install_, names_, german_);
    voyage->set_player(story_kit(install_, voyage->carried(), load_catalog(install_, names_), mission));
    voyage->begin_mission(mission, &mixer_);
    voyage->set_time_factor(time_factor);
    start(std::move(voyage), false);
}

}  // namespace fl
