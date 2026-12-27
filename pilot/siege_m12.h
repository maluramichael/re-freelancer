// The fight for the three shield generators of the lair (M12), against the clock.
#pragma once
#include "story_pilot.h"

namespace fltest {

int enemies_around(const Autopilot& pilot, const fl::Vec3& place);

// Each generator has a guard that stays with it until the player comes, and takes fifteen seconds of all guns. Whoever
// stops in front of a full guard is dead in six. Nobody hits a cruising ship: it draws the guard away in passes above
// the generator, goes in when at most a wing of four is left there and behind it, and out again when the shield is low.
class Siege {
public:
    void restart() { losses_ = -1; }
    // Flies the ship as long as this is no time to shoot at the generator. Returns false when it is.
    bool flies(Autopilot& pilot, const fl::Fighter& generator);
    // Ten minutes after the launch the lair collapses. The game saves on the way in, and from there the way out takes a
    // minute and a half: a player who hears that this is no longer left loads the save from the start of the mission.
    bool too_late(const Autopilot& pilot) const;

private:
    void begin(const Autopilot& pilot);
    bool keeps_away(const Autopilot& pilot, const fl::Fighter& own, const fl::Fighter& generator);
    bool shakes_off(const Autopilot& pilot, const fl::Fighter& own);
    void pass_above(Autopilot& pilot, const fl::Fighter& generator);

    int losses_ = -1;  // when it began
    int first_ = -1;   // the losses when the mission began
    double begun_ = 0, out_since_ = 0;
    bool out_ = false;                        // to recharge
    bool shaking_off_ = false;                // fights those who follow it
    const fl::Fighter* going_for_ = nullptr;  // only compared: the generator it has decided to attack
    fl::Vec3 turn_{};                         // where the pass above the generator ends
};

}  // namespace fltest
