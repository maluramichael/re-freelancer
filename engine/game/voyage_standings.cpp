#include <cstdio>
#include <exception>

#include "game/voyage.h"

namespace fl {

void Voyage::list_standings() {
    try {
        standings_.feed(standing_lines(skirmish_.reputation(), job_book(), texts_));
    } catch (const std::exception& error) {
        standings_.show(false);
        std::printf("standings: %s\n", error.what());
    }
}

bool Voyage::standings_key(int code) {
    if (keys_.matches(KeyAction::Standings, code, KeyBindings::modifiers(held_))) {
        standings_.show(!standings_.open());
        if (standings_.open()) {
            map_.close();
            hold_list_.show(false);
            list_standings();
        }
        return true;
    }
    return standings_.open() && standings_.press(code);
}

}  // namespace fl
