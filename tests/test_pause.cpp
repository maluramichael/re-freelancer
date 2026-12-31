#include "front_end_test.h"
#include "temp_folder.h"

#include <algorithm>

namespace {

using fltest::click_item;
using fltest::keep;
using re::test::check;

bool pause_the_voyage(fl::FrontEnd& front) {
    fl::Voyage& voyage = *front.voyage();
    voyage.enter_room("Bar");

    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Pause, "Esc in the bar pauses");
    if (front.screen() != fl::Screen::Pause) return false;
    check(front.selected() == 0 && front.items().at(1).enabled, "resume is selected and the base allows saving");
    keep(front, "pause-bar");
    const auto base = voyage.docked();
    const auto money = voyage.player().money;
    const auto mission = voyage.saved().mission;
    front.key(re::kVkReturn);
    check(front.screen() == fl::Screen::Space && front.voyage() == &voyage, "resume keeps the voyage");
    if (front.voyage() != &voyage) return false;
    check(voyage.docked() == base && voyage.player().money == money && voyage.saved().mission == mission,
          "resume keeps base, money and mission");

    voyage.launch("Li01_01_Base");
    front.key(re::kVkF6);
    check(voyage.window_open(), "the map opens");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Space && !voyage.window_open(), "Esc first closes a window");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Pause, "Esc in space pauses");
    check(!front.items().at(1).enabled, "space does not allow saving by hand");
    const double paused_at = voyage.space().time();
    front.frame(5, 1280, 720);
    check(voyage.space().time() == paused_at, "the world stands still");
    keep(front, "pause-space");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Space && front.voyage() == &voyage, "Esc resumes the same flight");
    front.key(re::kVkEscape);
    return front.screen() == fl::Screen::Pause && front.voyage() == &voyage;
}

void cancel_leaving(fl::FrontEnd& front) {
    const fl::Voyage* voyage = front.voyage();
    click_item(front, 4, 1280, 720);
    check(front.screen() == fl::Screen::Confirm, "leaving an unsaved flight asks");
    front.key(re::kVkReturn);
    check(front.screen() == fl::Screen::Pause && front.voyage() == voyage,
          "Enter on the default answer keeps the voyage");

    click_item(front, 3, 1280, 720);
    check(front.screen() == fl::Screen::Options, "pause opens options");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Pause, "options return to pause");
    click_item(front, 2, 1280, 720);
    check(front.screen() == fl::Screen::Saves, "pause opens the saves");
    front.key(re::kVkReturn);
    check(front.screen() == fl::Screen::Confirm, "loading over an unsaved flight asks");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Saves && front.voyage() == voyage, "cancelling keeps the voyage");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Pause, "load returns to pause");
    check(!front.request_quit() && front.screen() == fl::Screen::Confirm, "closing the window asks");
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Pause, "cancelling the close returns to pause");
}

void start_over(fl::FrontEnd& front, const std::string& folder, const fl::PlayerState& prior) {
    click_item(front, 5, 1280, 720);
    check(front.screen() == fl::Screen::Confirm, "starting over with a running game asks");
    keep(front, "pause-discard");
    front.key(re::kVkDown);
    front.key(re::kVkReturn);
    check(front.screen() == fl::Screen::Space && front.voyage()->story(), "confirm starts a new game");
    const auto old_file = folder + "/autosave.fl";
    check(fl::parse_player(fl::read_file(old_file)).money == prior.money,
          "starting over leaves the old autosave intact");
    fl::PlayerState fresh = prior;
    fresh.money = 2345;
    front.voyage()->set_player(fresh);
    front.voyage()->save();
    front.voyage()->save();
    const auto slots = fl::list_saves(folder);
    check(slots.size() == 2, "the previous autosave is archived once");
    check(fl::parse_player(fl::read_file(old_file)).money == fresh.money, "the new voyage has its own autosave");

    const auto archive = std::find_if(slots.begin(), slots.end(), [&](const fl::SaveSlot& slot) {
        return !slot.autosave && slot.player.money == prior.money;
    });
    check(archive != slots.end(), "the previous autosave is in the load list");
    front.voyage()->launch("Li01_01_Base");
    front.key(re::kVkF1);
    check(front.screen() == fl::Screen::Pause, "F1 opens pause");
    click_item(front, 2, 1280, 720);
    front.key(re::kVkDown);
    front.key(re::kVkReturn);
    if (front.screen() == fl::Screen::Confirm) {
        front.key(re::kVkDown);
        front.key(re::kVkReturn);
    }
    check(front.screen() == fl::Screen::Space && front.voyage()->player().money == prior.money,
          "the previous autosave can be loaded after starting over");
}

void save_and_quit(fl::FrontEnd& front, const std::string& folder) {
    fl::PlayerState edited = front.voyage()->carried();
    ++edited.money;
    front.voyage()->set_player(edited);
    front.key(re::kVkF1);
    click_item(front, 1, 1280, 720);
    check(fl::list_saves(folder).size() == 3, "the pause menu saves to a new slot on a base");
    check(front.request_quit() && front.screen() == fl::Screen::Quit, "the manual save makes it safe to quit");
}

}  // namespace

RE_TEST_DATA(data_pause_keeps_the_voyage_and_previous_autosave) {
    const std::string folder = empty_save_folder("pause");
    fl::PlayerState prior = fl::load_new_player(fl::open_install(game_dir));
    prior.base = "Li01_01_Base";
    prior.money = 86753;
    check(fl::write_player(folder + "/autosave.fl", prior), "previous autosave");

    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = fltest::front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    front->fly({});
    if (!pause_the_voyage(*front)) return;
    cancel_leaving(*front);
    start_over(*front, folder, prior);
    save_and_quit(*front, folder);
}
