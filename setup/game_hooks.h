#pragma once
#include "re/setup.h"

namespace fl::setup {

std::vector<std::string> likely_game_folders();
bool remember_game(const re::setup::Places& places, const re::setup::Choice& choice,
                   const re::setup::Progress& progress, std::string* error);
void remove_untouched_ini(const re::setup::Places& places);

}  // namespace fl::setup
