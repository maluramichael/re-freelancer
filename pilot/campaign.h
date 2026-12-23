// The whole story in one flight of the story pilot (docs/durchspielen.md): one game, one ship at a time, one purse. It
// goes to where the next mission begins, buys the ships of the way and loads the last saved game after a lost mission.
// The test data_playthrough and `freelancer -story` run this.
#pragma once
#include <functional>
#include <string>

#include "data/install.h"
#include "story_pilot.h"

namespace fltest {

// Plays from the mission the voyage is in to the success of `last` ("" for the whole story); `done` hears how each one
// went. false if one did not succeed. It takes over the pilot's plans and the voyage's on_save.
bool play_story(const fl::Install& install, Autopilot& pilot, const std::string& last,
                const std::function<void(const std::string& mission, const Verdict& verdict)>& done);

}  // namespace fltest
