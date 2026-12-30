// The first steps of a start and what freelancer.log says about them.
#pragma once
#include <string>

#include "core/log_sink.h"
#include "data/install.h"

namespace fl {

// Version, system, game folder and edition, then the data files the game names. Throws as open_install does.
Install open_game(const std::string& game, const LogSink& log);

}  // namespace fl
