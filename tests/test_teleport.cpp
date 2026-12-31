// The teleporter for testers: driven by the keys of the menu, into every mission, system and base of the data; it
// only shows with [testing] cheats = 1, and nothing is saved after a jump.
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/universe.h"
#include "game/front_end.h"
#include "game/teleport.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/soft_renderer.h"
#include "temp_folder.h"

#ifdef _WIN32
#include "platform/window.h"
#include "re/vk.h"
#endif

namespace {

using re::test::check;

// The rows of the tab.
constexpr int kKitRow = 0, kMissionRow = 1, kStartRow = 2, kSystemRow = 3, kPlaceRow = 4, kGoRow = 5;
constexpr char kCheats[] = "[testing]\ncheats = 1\n";
#ifdef _WIN32
constexpr bool kHidden = true;  // a test window is never shown
#endif

std::unique_ptr<fl::FrontEnd> front_end(const std::string& game, re::IniFile& ini, fl::Mixer& mixer) {
    auto front = std::make_unique<fl::FrontEnd>(
        fl::open_install(game), ini, mixer,
        [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    front->skip_films();
    front->frame(0.0, 640, 360);
    return front;
}

// Opens the menu with its key and goes to a row of the teleporter, the last tab.
void open_at(fl::FrontEnd& front, int row) {
    front.key(re::kVkF10);
    front.key(re::kVkPrior);
    for (int i = 0; i < row; ++i) front.key(re::kVkDown);
}

// From the row one is on to "Go there" or "Start", and the jump. false if the menu is still open.
bool jump(fl::FrontEnd& front, int from, int to) {
    for (int i = from; i < to; ++i) front.key(re::kVkDown);
    front.key(re::kVkReturn);
    if (front.screen() != fl::Screen::Space) {
        front.key(re::kVkEscape);
        return false;
    }
    front.frame(0.1, 640, 360);
    return true;
}

void picture(fl::FrontEnd& front, const char* name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::write_bmp(std::string(folder) + "/" + name + ".bmp",
                  fl::render_software(front.frame(0.0, 1280, 720), 1280, 720));
}

std::string text_of(const std::string& path) {
    const fl::Bytes bytes = fl::read_file(path);
    return std::string(bytes.begin(), bytes.end());
}

}  // namespace

RE_TEST_DATA(data_teleport_only_with_cheats) {
    fl::Mixer mixer;
    re::IniFile plain = fl::new_ini();
    const auto without = front_end(game_dir, plain, mixer);
    without->key(re::kVkF10);
    check(without->options().is_open() && without->options().tabs().back() != "teleporter",
          "no teleporter without cheats");

    re::IniFile cheats = fl::new_ini(kCheats);
    const auto with = front_end(game_dir, cheats, mixer);
    with->key(re::kVkF10);
    check(with->options().tabs().back() == "teleporter", "with cheats the options have the tab");
    with->key(re::kVkPrior);
    for (int i = 0; i < kSystemRow; ++i) with->key(re::kVkDown);
    picture(*with, "teleporter-menu");

    re::IniFile shut = fl::new_ini(kCheats);
    const auto unattended = front_end(game_dir, shut, mixer);
    unattended->allow_menu(false);
    unattended->key(re::kVkF10);
    check(unattended->screen() == fl::Screen::Menu, "an unattended run keeps the menu shut");

    re::IniFile bound = fl::new_ini("[controls]\nmenu = F11\n");
    const auto rebound = front_end(game_dir, bound, mixer);
    rebound->key(re::kVkF10);
    check(rebound->screen() == fl::Screen::Menu, "F10 does nothing once the menu has another key");
    rebound->key(re::kVkF11);
    check(rebound->screen() == fl::Screen::Options, "which opens it");
    rebound->key(re::kVkF11);
    check(rebound->screen() == fl::Screen::Menu, "and closes it");
}

// No release before the teleporter wrote the entry: these are the lines as the launcher writes them since.
RE_TEST_DATA(settings_of_0_6_0_still_turn_cheats_on) {
    re::IniFile ini = fl::new_ini("[display]\r\nwidth = 1280\r\n[testing]\r\ncheats = 1\r\n");
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->key(re::kVkF10);
    check(front->options().tabs().back() == "teleporter", "the old entry still brings the tab");
}

namespace {

// Starts every mission from the menu and lets it run for a moment. The names of those that did not start.
std::vector<std::string> jump_to_missions(fl::FrontEnd& front, const std::vector<std::string>& missions) {
    std::vector<std::string> failed;
    for (size_t i = 0; i < missions.size(); ++i) {
        open_at(front, kMissionRow);
        if (i > 0) front.key(re::kVkRight);
        if (!jump(front, kMissionRow, kStartRow) || !front.voyage()->story() ||
            front.voyage()->story()->name() != missions[i]) {
            failed.push_back(missions[i]);
            continue;
        }
        for (int frame = 0; frame < 50; ++frame) front.frame(0.1, 640, 360);  // the mission gets going
        if (i == 4) picture(front, "teleported-mission");
    }
    return failed;
}

// Lands on every base of the system the player is in; `failed` gets those that did not take them. Returns how many.
int jump_to_bases(fl::FrontEnd& front, const fl::Install& install, std::vector<std::string>& failed) {
    const std::vector<std::string> bases = fl::teleport_bases(install, front.voyage()->space().sector().system);
    for (const std::string& base : bases) {
        open_at(front, kPlaceRow);
        front.key(re::kVkRight);
        if (fl::same_name(base, "Li01_01_Base")) picture(front, "teleporter-place");
        if (!jump(front, kPlaceRow, kGoRow) || !fl::same_name(front.voyage()->docked(), base) ||
            !front.voyage()->visit())
            failed.push_back(base);
    }
    return static_cast<int>(bases.size());
}

}  // namespace

// Every level of the game, loaded once: each mission, each system and each base.
RE_TEST_DATA(data_teleport_reaches_every_level) {
    const fl::Install install = fl::open_install(game_dir);
    const std::vector<std::string> missions = fl::teleport_missions(install);
    check(missions.size() == 14 && missions.front() == "M01a" && missions.back() == "M13",
          "the story missions of the data: " + std::to_string(missions.size()));
    const std::vector<fl::StarSystem> systems = fl::list_systems(install);

    // A saved game of the player: no jump may write it.
    const std::string folder = empty_save_folder("teleport_saves"), save = folder + "/autosave.fl";
    {
        fl::PlayerState mine = fl::load_new_player(install);
        mine.money = 4321;
        mine.base = "Li01_01_Base";
        check(fl::write_player(save, mine), "a saved game to watch");
    }
    const std::string saved = text_of(save);

    re::IniFile ini = fl::new_ini(kCheats);
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->set_save_folder(folder);
    std::vector<std::string> failed = jump_to_missions(*front, missions);

    int bases = 0;
    for (size_t i = 0; i < systems.size(); ++i) {
        // To the next system: its open space first.
        open_at(*front, kSystemRow);
        front->key(re::kVkRight);
        front->key(re::kVkDown);  // the place, "in space"
        if (jump(*front, kPlaceRow, kGoRow))
            bases += jump_to_bases(*front, install, failed);
        else
            failed.push_back("system after " + front->voyage()->space().sector().system);
    }
    std::printf("     %zu missions, %zu systems, %d bases\n", missions.size(), systems.size(), bases);
    std::string list;
    for (const std::string& name : failed) list += " " + name;
    check(failed.empty(), "every level loads:" + list);
    check(systems.size() > 40 && bases > 100, "the whole universe");
    check(text_of(save) == saved, "the saved game is as it was");
}

RE_TEST_DATA(data_teleport_kits) {
    re::IniFile ini = fl::new_ini(kCheats);
    fl::Mixer mixer;
    {
        const std::string folder = empty_save_folder("teleport_carries");
        fl::PlayerState mine = fl::load_new_player(fl::open_install(game_dir));
        mine.money = 4321;
        mine.base = "Li01_01_Base";
        check(fl::write_player(folder + "/autosave.fl", mine), "a saved game to carry over");
        const auto saved = front_end(game_dir, ini, mixer);
        saved->set_save_folder(folder);
        open_at(*saved, kSystemRow);
        check(jump(*saved, kSystemRow, kGoRow) && saved->voyage()->player().money == 4321,
              "as carried before the first flight: as the saved game has it");
    }
    const auto front = front_end(game_dir, ini, mixer);
    open_at(*front, kSystemRow);
    check(jump(*front, kSystemRow, kGoRow), "from the main menu into space");
    check(front->voyage()->player().money == 500, "as carried, without a game: that of a new one");
    front->voyage()->pay(1000);
    open_at(*front, kGoRow);
    check(jump(*front, kGoRow, kGoRow) && front->voyage()->player().money == 1500, "as carried: the money goes along");

    open_at(*front, kKitRow);
    front->key(re::kVkRight);
    const int pictures = front->generation();
    check(jump(*front, kKitRow, kGoRow) && front->voyage()->player().money == 500, "as in a new game");
    check(front->generation() > pictures, "the renderer forgets the textures of the flight before");

    open_at(*front, kKitRow);
    front->key(re::kVkRight);
    check(jump(*front, kKitRow, kGoRow), "with everything");
    const fl::PlayerState& all = front->voyage()->player();
    std::string mounted;
    for (const fl::Mounted& piece : all.equipment) mounted += " " + piece.item;
    std::printf("     %s:%s\n", all.ship.c_str(), mounted.c_str());
    check(all.money >= 1'000'000 && all.ship != "ge_fighter" && all.equipment.size() > 8 && !all.cargo.empty(),
          "a better ship, guns, ammunition and money");

    // By the mouse: onto the row and a click.
    open_at(*front, 0);
    front->frame(0.0, 640, 360);
    int y = 0;
    for (; y < 360 && front->options().row() != kGoRow; y += 2) front->move(320, y);
    front->click(320, y);
    check(front->screen() == fl::Screen::Space, "a click on the row jumps");
}

#ifdef _WIN32
// Real window messages: F10 is a system key to Windows, and a key that is held repeats.
RE_TEST_DATA(data_teleport_by_window_messages) {
    constexpr LPARAM kRepeat = 1 << 30;
    re::IniFile ini = fl::new_ini(kCheats);
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    fl::Window window("test", 640, 360, kHidden);
    const auto send = [&](UINT message, WPARAM key, LPARAM flags = 0) {
        SendMessageA(window.handle(), message, key, flags);
        for (const fl::Event& event : window.take_events()) {
            if (event.type == fl::Event::Type::Key) front->key(event.key);
            if (event.type == fl::Event::Type::Release) front->release(event.key);
        }
    };
    const auto f10 = [&] {
        send(WM_SYSKEYDOWN, VK_F10);
        send(WM_SYSKEYDOWN, VK_F10, kRepeat);  // held: nothing more
        send(WM_SYSKEYUP, VK_F10);
    };
    const auto press = [&](int key) {
        send(WM_KEYDOWN, static_cast<WPARAM>(key));
        send(WM_KEYDOWN, static_cast<WPARAM>(key), kRepeat);
        send(WM_KEYUP, static_cast<WPARAM>(key));
    };
    const auto go = [&] {
        press(VK_PRIOR);
        for (int i = 0; i < kSystemRow; ++i) press(VK_DOWN);
        press(VK_RIGHT);
        press(VK_DOWN);
        press(VK_DOWN);
        press(VK_RETURN);
    };
    f10();
    check(front->screen() == fl::Screen::Options, "F10 opens the menu in the main menu");
    go();
    check(front->screen() == fl::Screen::Space, "and a jump leads into the game");
    const std::string first = front->voyage()->space().sector().system;
    front->frame(0.1, 640, 360);
    f10();
    check(front->screen() == fl::Screen::Options, "F10 opens it in a level");
    const double time = front->voyage()->space().time();
    front->frame(1.0, 640, 360);
    check(front->voyage()->space().time() == time, "the game stands still meanwhile");
    f10();
    check(front->screen() == fl::Screen::Space, "F10 closes it, held down too");
    f10();
    go();
    check(front->screen() == fl::Screen::Space && front->voyage()->space().sector().system != first,
          "from a level into another system");
    f10();
    send(WM_KEYDOWN, VK_ESCAPE);
    send(WM_KEYDOWN, VK_ESCAPE, kRepeat);
    send(WM_KEYUP, VK_ESCAPE);
    check(front->screen() == fl::Screen::Space, "a held Escape closes the menu and no more");
}
#endif
