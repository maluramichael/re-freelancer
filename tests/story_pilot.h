// The autopilot of the story tests. It gives the orders a player gives: keys, the mouse, and what the screen offers;
// the fights are flown by the combat autopilot (Skirmish::hunt). It reads the objective, the room and the ship and sets
// nothing in the game. If the ship is destroyed, the game goes back to the mission's save point, as for a player.
// What differs from mission to mission is in the three plans a test sets.
#pragma once
#include <functional>
#include <string>

#include "game/voyage.h"

// A case that flies one of M03 to M13. The check builds (tools/check.ps1, ASan and debug heap) do not register it:
// a single flight takes longer there than the time limit of a case. The stand-in cases run the same missions there.
// ponytail: all or nothing; give a short flight back to the check builds if one is found that fits the limit.
// NOLINTBEGIN(cppcoreguidelines-macro-usage): registers a case like RE_TEST_DATA, no function can do that
#ifdef FREELANCER_CHECK_BUILD
#define FL_LONG_FLIGHT(name) [[maybe_unused]] static void name([[maybe_unused]] const std::string& game_dir)
#else
#define FL_LONG_FLIGHT(name) RE_TEST_DATA(name)
#endif
// NOLINTEND(cppcoreguidelines-macro-usage)

namespace fltest {

constexpr int kTab = 0x09, kEnter = 0x0D, kShift = 0x10, kSpace = 0x20, kF2 = 0x71, kF3 = 0x72, kF4 = 0x73;
constexpr double kLongest = 6000;  // seconds of the game
constexpr float kDanger = 2000;    // an enemy this close is fought
constexpr double kMendPause = 3;   // seconds between two uses of a repair kit or a shield battery

struct Autopilot {
    // On a base: the room to go to, "" to take off, "~" to stay where one is.
    using RoomPlan = std::function<std::string(const Autopilot&)>;
    // On a base: talk to the people in the room.
    using TalkPlan = std::function<bool(const Autopilot&)>;
    // In space: keep out of the fight (leave an enemy behind).
    using FleePlan = std::function<bool(const Autopilot&)>;
    // In space: where to go and what to press when nothing is to be fought.
    using FlightPlan = std::function<void(Autopilot&)>;

    explicit Autopilot(fl::Voyage& voyage) : voyage(voyage) {}

    fl::Voyage& voyage;
    double time = 0;
    double again = 0;                // when an order may be given again
    std::string said;                // the last line of the log
    double next_mend = 0;            // when a repair kit or a battery may be used again
    float mend_below = 0.5f;         // the share of the hull from which a repair kit is used
    double mend_pause = kMendPause;  // a plan that needs more of them (the ambush of M06) takes less
    bool mouse_flight = false;
    std::string pictures = "m01a";  // the start of the file names of FREELANCER_PICTURES

    RoomPlan room;
    TalkPlan talks;
    FleePlan flees;
    FlightPlan flight;

    fl::Story& story() const { return *voyage.story(); }
    float nearest_enemy() const;
    // Chooses a thing of the system with the target key and orders the ship there: F2 flies to it, F3 docks (a ring:
    // takes the lane).
    void order_to(const std::string& nickname, int key);
    // Flies by hand to a point: the mouse steers, W and S open and close the throttle, Shift+W is the cruise engine.
    void fly_to_point(fl::Vec3 point, float arrive);
    // Where the mission wants the player to go: its marker, or the ship it names.
    bool objective_place(fl::Vec3& out) const;
    // Picks the ship in the wing list and takes the formation with it (F4).
    void fly_with(const std::string& ship);
    void step();

private:
    void on_base();
    void in_space();
    void mend();
    void picture(const std::string& name) const;
    void log();
    void trace() const;
};

// The mission the game is in, "" when the story is over.
std::string current(fl::Voyage& voyage);
// Plays until the story has gone on from `mission` (it has succeeded then) or something ends the run; checks that.
void play_through(fl::Voyage& voyage, Autopilot& pilot, const std::string& mission);

}  // namespace fltest
