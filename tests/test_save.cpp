// The save file without a window: what the player keeps and where the story stands.
#include <set>
#include <string>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/voyage.h"
#include "old_mission_state.h"
#include "re/test.h"
#include "story_test.h"

namespace {

using re::test::check;

constexpr bool kGerman = false;

fl::PlayerState read(const std::string& text) {
    return fl::parse_player(fl::Bytes(text.begin(), text.end()));
}

fl::Bytes unpacked(const std::string& hex) {
    fl::Bytes bytes;
    for (size_t i = 0; i < hex.size(); i += 2) {
        const bool zeros = hex[i] == 'z';
        if (zeros) ++i;
        const int value = std::stoi(hex.substr(i, 2), nullptr, 16);
        if (zeros)
            bytes.resize(bytes.size() + static_cast<size_t>(value));
        else
            bytes.push_back(static_cast<std::uint8_t>(value));
    }
    return bytes;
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

RE_TEST(a_save_keeps_its_description_and_time) {
    fl::PlayerState player;
    player.base = "Li01_01_Base";
    player.description =
        "Trent: \xc3\x9c"
        "ber New York \xf0\x9f\x9a\x80";  // UTF-8: an umlaut and a rocket
    player.time = 1798675200;
    const fl::PlayerState back = read(fl::player_text(player));
    check(back.description == player.description && back.time == player.time, "both: " + back.description);
    // the form of the original: UTF-16 in hex, a FILETIME with the high half first
    const fl::PlayerState epoch = read("[Player]\ndescription = 00480069\ntstamp = 27111902,3577643008\n");
    check(epoch.description == "Hi" && epoch.time == 0, "the start of 1970");
    check(read("[Player]\ntstamp = 27111902,3587643008\n").time == 1, "one second later");
    check(read("[Player]\ndescription = 0041zz\ntstamp = x\n").description == "A", "damage ends it");
}

RE_TEST(a_save_of_the_original_form_still_loads) {
    const fl::PlayerState player = read("[Player]\nmoney = 12\nbase = Li01_01_Base\n");
    check(player.money == 12 && player.done.empty() && player.mission.empty() && player.loadable(), "no story section");
    check(!read("[Player]\nmoney = 12\n").loadable(), "no base, no save point: nothing to load");
    check(read("[Story]\nmission = M01a\nresume = x\n").loadable(), "a save point is enough");
}

RE_TEST_DATA(a_save_keeps_the_music_of_the_mission) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01b", &mixer);
    voyage.launch("Li01_01_Base");
    voyage.advance(fl::kTick * 1.5);
    const std::string trigger = voyage.story()->runner().mission().triggers.front().nickname;
    voyage.story()->act(fltest::called(fl::MissionActKind::Music, {"calm", "tense", "none", "cue", "2.5", "true"}));
    voyage.story()->act(fltest::called(fl::MissionActKind::Save, {trigger}));
    voyage.advance(fl::kTick * 1.5);
    const fl::Bytes state = voyage.story()->state();

    fl::Voyage again(install, texts, kGerman);
    again.resume_mission("M01b", trigger, nullptr, state);
    check(again.story()->kept(), "the whole state is read");
    const fl::MissionMusic& music = again.story()->music();
    check(music.tracks.space == "calm" && music.tracks.danger == "tense" && music.tracks.battle.empty() &&
              music.motif == "cue" && music.fade == 2.5f && music.once,
          "with the music: " + music.motif);
}

RE_TEST_DATA(a_mission_state_of_version_7_still_loads) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    voyage.advance(fl::kTick * 1.5);
    const std::set<std::string> waiting = fltest::waiting_triggers(*voyage.story());
    voyage.story()->act(fltest::called(fl::MissionActKind::Music, {"calm", "none", "none", "cue"}));
    check(voyage.story()->load(unpacked(fltest::kMissionStateOfVersion7), ""), "read to its end");
    check(voyage.story()->music().motif.empty() && voyage.story()->music().tracks.space.empty(), "without music");
    voyage.advance(fl::kTick * 1.5);
    check(fltest::waiting_triggers(*voyage.story()) == waiting, "the mission goes on from there");
}
