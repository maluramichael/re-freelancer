// The voyage's part in the ships that fly around outside the missions (game/population.h): when there are any.
#include <cstdio>
#include <stdexcept>

#include "game/voyage.h"

namespace fl {

void Voyage::populate(bool on) {
    clear_population();
    population_.reset();
    if (!on) return;
    try {
        population_ = std::make_unique<Population>(install_, space_, skirmish_);
    } catch (const std::exception& error) {
        std::printf("no traffic: %s\n", error.what());
    }
}

// Before everything that rebuilds the fight, begins a mission or puts the player elsewhere.
void Voyage::clear_population() {
    if (population_) population_->clear();
}

// ponytail: a mission of the story or the board has space for itself. In the original it goes on beside them unless the
// script says no (docs/original-population.md, section 6).
void Voyage::tick_population() {
    if (story_ || job_)
        clear_population();  // one can begin in the middle of a flight
    else if (population_)
        population_->tick();
}

}  // namespace fl
