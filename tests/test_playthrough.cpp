// The whole story in one run (docs/durchspielen.md): from "New game" to the success of the last mission, one game, one
// ship, one purse (pilot/campaign.h, the same flight as `freelancer -story`).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "campaign.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/story_kit.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_test.h"

namespace {

std::string setting(const char* name) {
    const char* value = std::getenv(name);
    return value ? value : "";
}

// Where the state at the start of a mission is kept, for a run that begins there. Such a run is for working on a
// part, it proves nothing about the whole. "" when no folder is set.
std::string state_file(const std::string& mission) {
    const std::string folder = setting("FREELANCER_PLAY_FOLDER");
    return folder.empty() ? "" : folder + "/" + mission + ".fl";
}

void keep_state(const fl::Voyage& voyage, const std::string& mission) {
    if (state_file(mission).empty()) return;
    std::ofstream(state_file(mission)) << (voyage.docked().empty() ? "space" : "base") << "\n"
                                       << fl::player_text(voyage.carried());  // with the standings
}

// Without a folder of kept states: as the switch -mission begins it.
void begin_with_kit(const fl::Install& install, const fl::Texts& texts, fl::Voyage& voyage,
                    const std::string& mission) {
    voyage.set_player(fl::story_kit(install, voyage.carried(), fl::load_catalog(install, texts), mission));
    voyage.begin_mission(mission, nullptr);
}

void begin_at(fl::Voyage& voyage, const std::string& mission) {
    std::ifstream file(state_file(mission));
    std::string place;
    re::test::check(static_cast<bool>(std::getline(file, place)), "a kept state for " + mission);
    const std::string text((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const fl::PlayerState player = fl::parse_player(fl::Bytes(text.begin(), text.end()));
    voyage.set_player(player);
    voyage.begin_mission(mission, nullptr);
    if (place == "space")
        voyage.launch(player.base);
    else if (!fl::same_name(voyage.docked(), player.base))
        voyage.land(player.base);
}

}  // namespace

FL_LONG_FLIGHT(data_playthrough) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    const std::string from = setting("FREELANCER_PLAY_FROM");
    if (from.empty())
        voyage.begin_mission("M01a", nullptr);
    else if (state_file(from).empty())
        begin_with_kit(install, texts, voyage, from);
    else
        begin_at(voyage, from);
    fltest::Autopilot pilot(voyage);
    fltest::play_story(install, pilot, setting("FREELANCER_PLAY_TO"),
                       [&](const std::string&, const fltest::Verdict& verdict) {
                           re::test::check(verdict.ok, verdict.what);
                           const std::string next = fltest::current(voyage);
                           if (!next.empty()) keep_state(voyage, next);
                       });
}
