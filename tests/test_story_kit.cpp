// The switch -mission: a tester takes over at the start of any story mission, with a ship and money of the way there,
// and the player's saved game stays as it was.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "game/front_end.h"
#include "game/story.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/soft_renderer.h"
#include "temp_folder.h"

namespace {

using re::test::check;

struct Expected {
    const char* mission;
    const char* ship;
    int least_money;
    bool liberty_hunts, kusari_hunts;
};
// The ships of docs/durchspielen.md: the first one, the Defender, the Hawk and the Anubis. The standings as in a flight
// of the whole story: M12 begins with SetRep = Player, li_n_grp, REP_FRIEND_MAXIMUM.
constexpr Expected kExpected[] = {{"M01a", "ge_fighter", 500, false, false}, {"M01b", "ge_fighter", 1000, false, false},
                                  {"M02", "ge_fighter", 3500, false, false}, {"M03", "li_elite", 1000, false, false},
                                  {"M04", "li_elite", 7000, false, false},   {"M05", "li_elite", 10000, true, false},
                                  {"M06", "li_elite", 16000, true, false},   {"M07", "li_elite", 16000, true, false},
                                  {"M08", "bh_elite", 1000, true, false},    {"M09", "bh_elite", 1000, true, true},
                                  {"M10", "bh_elite", 1000, true, true},     {"M11", "or_elite", 1000, true, true},
                                  {"M12", "or_elite", 1000, true, true},     {"M13", "or_elite", 1000, false, true}};

std::string text_of(const std::string& path) {
    const fl::Bytes bytes = fl::read_file(path);
    return std::string(bytes.begin(), bytes.end());
}

void picture(fl::FrontEnd& front, const std::string& name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::write_bmp(std::string(folder) + "/" + name + ".bmp",
                  fl::render_software(front.frame(0.0, 1280, 720), 1280, 720));
}

bool carries(const fl::PlayerState& player, const char* item) {
    const auto found = player.cargo.find(item);
    return found != player.cargo.end() && found->second > 0;
}

void takes_over(fl::FrontEnd& front, const Expected& expected) {
    const std::string name = expected.mission;
    fl::FlightStart start;
    start.from_mission = name;
    front.fly(start);
    check(front.screen() == fl::Screen::Space && front.voyage()->story() && front.voyage()->story()->name() == name,
          name + " begins");
    const fl::PlayerState player = front.voyage()->carried();
    std::printf("     %s: %s, %zu pieces, %d credits, rank %d, %s\n", name.c_str(), player.ship.c_str(),
                player.equipment.size(), player.money, player.rank, front.voyage()->docked().c_str());
    check(fl::same_name(player.ship, expected.ship), name + ": the ship is " + player.ship);
    check(player.money >= expected.least_money, name + ": credits " + std::to_string(player.money));
    check(player.rank == fl::rank_in_mission(name), name + ": the rank of the story");
    check(player.done.empty() ? name == "M01a" : fl::next_mission(player.done.back()) == name,
          name + ": the missions before it are done");
    const auto hunted_by = [&](const char* group) { return player.reputation.at(group) < -0.5f; };
    check(hunted_by("li_n_grp") == expected.liberty_hunts, name + ": the standing with the navy of Liberty");
    check(hunted_by("ku_n_grp") == expected.kusari_hunts, name + ": the standing with the navy of Kusari");
    if (name != "M01a")
        check(carries(player, "ge_s_repair_01") && carries(player, "ge_s_battery_01"), name + ": kits and batteries");
    for (int frame = 0; frame < 50; ++frame) front.frame(0.1, 640, 360);  // the mission gets going
    check(front.voyage()->story() && front.voyage()->story()->runner().outcome() == fl::MissionOutcome::Running,
          name + " runs");
    picture(front, "mission-" + name);
}

}  // namespace

RE_TEST_DATA(data_takes_over_at_every_mission) {
    const fl::Install install = fl::open_install(game_dir);
    const std::string folder = empty_save_folder("story_kit_saves"), save = folder + "/autosave.fl";
    {
        fl::PlayerState mine = fl::load_new_player(install);
        mine.money = 4321;
        mine.base = "Li01_01_Base";
        check(fl::write_player(save, mine), "a saved game to watch");
    }
    const std::string saved = text_of(save);
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    fl::FrontEnd front(install, ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    front.set_save_folder(folder);

    std::string mission = "M01a";
    for (const Expected& expected : kExpected) {
        check(mission == expected.mission, "every mission in the order of the story: " + mission);
        takes_over(front, expected);
        mission = fl::next_mission(mission);
    }
    check(mission.empty(), "to the last one");
    front.voyage()->save();
    check(text_of(save) == saved, "the saved game is as it was");

    fl::FlightStart wrong;
    wrong.from_mission = "M14";
    std::string message;
    try {
        front.fly(wrong);
    } catch (const std::runtime_error& error) {
        message = error.what();
    }
    check(message.find("M14") != std::string::npos, "a name that is no mission is refused: " + message);
}
