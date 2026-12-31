// Saving by hand: the tab Saves of the options, what such a save holds and when the row is grey.
#include <algorithm>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "core/files.h"
#include "data/save.h"
#include "data/save_slots.h"
#include "front_end_test.h"
#include "story_test.h"
#include "temp_folder.h"

namespace {

using re::test::check;
using namespace fltest;

// F10, on to the tab Saves, and its row `id` chosen if it can be.
void open_saves_tab(fl::FrontEnd& front) {
    front.key(re::kVkF10);
    check(front.screen() == fl::Screen::Options, "F10 opens the options");
    const re::menu::Menu& menu = front.options();
    for (size_t i = 0; i < menu.tabs().size() && menu.tabs()[static_cast<size_t>(menu.tab())] != "saves"; ++i)
        front.key(re::kVkNext);
    check(menu.tabs()[static_cast<size_t>(menu.tab())] == "saves", "there is a tab Saves");
}

bool can_press(const fl::FrontEnd& front, const std::string& id) {
    for (const re::menu::Entry* row : front.options().rows())
        if (id == row->id) return front.options().enabled(*row);
    check(false, "the tab has the row " + id);
    return false;
}

void press_row(fl::FrontEnd& front, const std::string& id) {
    const re::menu::Menu& menu = front.options();
    check(can_press(front, id), id + " can be pressed");
    for (size_t i = 0; i < menu.rows().size() && id != menu.rows()[static_cast<size_t>(menu.row())]->id; ++i)
        front.key(re::kVkDown);
    front.key(re::kVkReturn);
}

// The saves made by hand in that folder.
std::vector<std::string> hand_saves(const std::string& folder) {
    std::vector<std::string> files;
    for (const fl::SaveSlot& slot : fl::list_saves(folder))
        if (!slot.autosave) files.push_back(slot.file);
    return files;
}

// On the planet Manhattan, with the ship and money of a new game.
std::unique_ptr<fl::FrontEnd> on_manhattan(const std::string& game, re::IniFile& ini, fl::Mixer& mixer,
                                           const std::string& folder) {
    auto front = front_end(game, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    front->fly({});
    fl::Voyage& voyage = *front->voyage();
    voyage.set_player(fl::load_new_player(fl::open_install(game)));
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    hear_the_story_out(*front);
    return front;
}

}  // namespace

RE_TEST_DATA(data_front_end_saves_by_hand_on_a_base) {
    const std::string folder = empty_save_folder("front_by_hand");
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    open_saves_tab(*front);
    keep(*front, "saves-tab-base");
    check(hand_saves(folder).empty(), "none yet");
    press_row(*front, "save_game");
    keep(*front, "saves-tab-saved");
    press_row(*front, "save_game");
    const std::vector<std::string> files = hand_saves(folder);
    check(files.size() == 1, "one more file, and only one until the menu closes");
    const fl::PlayerState file = fl::parse_player(fl::read_file(files.at(0)));
    const fl::PlayerState& now = front->voyage()->player();
    check(file.money == now.money && file.ship == now.ship && file.base == now.base && file.done == now.done,
          "with the money, the ship, the base and the missions done");
    check(file.description.find("Manhattan") != std::string::npos && file.description.find(", ") != std::string::npos &&
              file.time > 0,
          "named by the place: " + file.description);

    front->key(re::kVkEscape);
    launch_by(*front, '1');
}

// The game takes no job beside a mission; here one goes along with the player, to see that the save leaves nothing out.
RE_TEST_DATA(data_front_end_hand_save_keeps_the_mission_and_the_job) {
    const std::string folder = empty_save_folder("front_mission_job");
    const fl::Install install = fl::open_install(game_dir);
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    fl::Voyage& voyage = *front->voyage();
    fl::PlayerState player = voyage.player();
    player.done = {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06", "M07", "M08", "M09", "M10", "M11", "M12", "M13"};
    voyage.set_player(player);
    voyage.enter_room("Bar");
    check(voyage.accept_job(), "a job is taken");
    const fl::Bytes job = voyage.saved().job;
    voyage.begin_mission("M01b", &mixer);
    voyage.launch("Li01_01_Base");
    voyage.advance(fl::kTick * 1.5);
    const std::string trigger = voyage.story()->runner().mission().triggers.front().nickname;
    voyage.story()->act(fltest::called(fl::MissionActKind::Save, {trigger}));
    voyage.advance(fl::kTick * 1.5);
    voyage.land("Li01_01_Base");
    hear_the_story_out(*front);
    player = voyage.carried();
    player.job = job;
    voyage.set_player(player);

    open_saves_tab(*front);
    press_row(*front, "save_game");
    const fl::PlayerState expected = voyage.saved();
    const fl::PlayerState file = fl::parse_player(fl::read_file(hand_saves(folder).at(0)));
    check(file.mission == "M01b" && file.resume == trigger && !file.state.empty() && !file.job.empty(),
          "mission, save point, state and job are in it");
    check(file.mission == expected.mission && file.resume == expected.resume && file.state == expected.state &&
              file.job == expected.job,
          "as the voyage saves them");

    front->key(re::kVkEscape);
    leave_flight(*front);
    open_saves(*front);
    front->key(re::kVkDown);  // the autosave is first
    front->key(re::kVkReturn);
    const fl::Voyage& loaded = *front->voyage();
    check(loaded.story() && loaded.story()->name() == "M01b" && loaded.story()->saved() == trigger,
          "loading it goes on in the mission");
}

RE_TEST_DATA(data_front_end_does_not_save_in_flight) {
    const std::string folder = empty_save_folder("front_in_flight");
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    std::remove((folder + "/autosave.fl").c_str());
    fl::Voyage& voyage = *front->voyage();

    front->key('1');  // the ship takes off, in its scene
    check(voyage.film() && !voyage.docked().empty(), "a scene on the base");
    open_saves_tab(*front);
    check(!can_press(*front, "save_game"), "not while a scene plays");
    front->key(re::kVkEscape);

    voyage.launch("Li01_01_Base");
    check(voyage.docked().empty(), "in space");
    std::remove((folder + "/autosave.fl").c_str());
    open_saves_tab(*front);
    check(!can_press(*front, "save_game") && !can_press(*front, "load_game"), "neither saved nor anything to load");
    keep(*front, "saves-tab-flight");
    front->key(re::kVkReturn);
    check(fl::list_saves(folder).empty(), "nothing is written");
    front->key(re::kVkEscape);

    // A flight that keeps nothing, as after a jump of the teleporter: not on a base either.
    fl::FlightStart start;
    start.from_mission = "M02";
    front->fly(start);
    front->voyage()->land("Li01_01_Base");
    open_saves_tab(*front);
    check(!can_press(*front, "save_game"), "nothing is saved there");
}

RE_TEST_DATA(data_front_end_loads_what_it_saved_by_hand) {
    const std::string folder = empty_save_folder("front_hand_loads");
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    const int money = front->voyage()->player().money;
    open_saves_tab(*front);
    press_row(*front, "save_game");
    front->key(re::kVkEscape);
    for (int button = '2'; button <= '6' && front->voyage()->player().money == money; ++button) {
        front->key(button);
        front->key(re::kVkAdd);
    }
    check(front->voyage()->player().money < money, "one unit bought at the trader");

    open_saves_tab(*front);
    press_row(*front, "load_game");
    check(front->screen() == fl::Screen::Saves, "the list of saves");
    front->key(re::kVkDown);  // the autosave is first
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == money, "the money is the old one");
}
