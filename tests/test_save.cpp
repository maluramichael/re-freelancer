// The save file without a window: what the player keeps and where the story stands.
#include <string>

#include "data/save.h"
#include "re/test.h"

namespace {

using re::test::check;

fl::PlayerState read(const std::string& text) {
    return fl::parse_player(fl::Bytes(text.begin(), text.end()));
}

}  // namespace

RE_TEST(a_save_keeps_the_missions) {
    fl::PlayerState player;
    player.money = 77;
    player.base = "Li01_02_Base";
    player.cargo["commodity_gold"] = 3;
    player.done = {"M01a", "M01b"};
    player.mission = "M02";
    player.resume = "some_trigger";
    player.reputation = {{"li_n_grp", 0.91f}, {"fc_x_grp", -0.65f}};
    player.job = {0x00, 0x7F, 0xFF};
    const fl::PlayerState back = read(fl::player_text(player));
    check(back.money == 77 && back.base == "Li01_02_Base" && back.cargo.at("commodity_gold") == 3, "the player");
    check(back.done == player.done && back.mission == "M02" && back.resume == "some_trigger", "the story");
    check(fl::player_text(back) == fl::player_text(player), "and written again, the same");
    check(back.reputation == player.reputation && back.job == player.job, "the standings and the job");
    check(back.loadable(), "something to load");
}

RE_TEST(a_save_keeps_the_state_of_the_mission) {
    fl::PlayerState player;
    player.mission = "M02";
    player.resume = "some_trigger";
    for (int i = 0; i < 1000; ++i) player.state.push_back(static_cast<std::uint8_t>(i * 7));
    check(read(fl::player_text(player)).state == player.state, "every byte, over several lines");
    check(read("[Story]\nmission = M02\nresume = some_trigger\n").state.empty(), "a save without one has none");
}

RE_TEST(a_save_between_missions_has_no_mission) {
    fl::PlayerState player;
    player.base = "Li01_01_Base";
    player.done = {"M01a"};
    const fl::PlayerState back = read(fl::player_text(player));
    check(back.done.size() == 1 && back.mission.empty() && back.resume.empty() && back.loadable(),
          "done, none under way");
}

RE_TEST(a_save_of_the_original_form_still_loads) {
    const fl::PlayerState player = read("[Player]\nmoney = 12\nbase = Li01_01_Base\n");
    check(player.money == 12 && player.done.empty() && player.mission.empty() && player.loadable(), "no story section");
    check(!read("[Player]\nmoney = 12\n").loadable(), "no base, no save point: nothing to load");
    check(read("[Story]\nmission = M01a\nresume = x\n").loadable(), "a save point is enough");
}
