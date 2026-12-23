// The autopilot of the story tests. It gives the orders a player gives: keys, the mouse, and what the screen offers;
// the fights are flown by the combat autopilot (Skirmish::hunt). It reads the objective, the room and the ship and sets
// nothing in the game. If the ship is destroyed, the game goes back to the mission's save point, as for a player.
// What differs from mission to mission is in the three plans a test sets.
#pragma once
#include <cmath>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/texts.h"
#include "game/voyage.h"
#include "re/test.h"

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

constexpr int kRightButton = 0x02;  // the guns, in mouse flight

constexpr int kTab = 0x09, kEnter = 0x0D, kShift = 0x10, kSpace = 0x20, kF2 = 0x71, kF3 = 0x72, kF4 = 0x73;
constexpr double kLongest = 6000;     // seconds of the game
constexpr double kStandstill = 1200;  // without any news a mission counts as stuck
constexpr float kDanger = 2000;       // an enemy this close is fought
constexpr double kMendPause = 3;      // seconds between two uses of a repair kit or a shield battery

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
    double next_repair = 0;          // when a repair kit may be used again
    double next_battery = 0;         // the same for a shield battery: a player presses the two apart
    float mend_below = 0.5f;         // the share of the hull from which a repair kit is used
    double mend_pause = kMendPause;  // a plan that needs more of them (the ambush of M06) takes less
    bool mouse_flight = false;
    // The mission has failed: loads the last saved game as a player does. Without it, or if it returns false, a failed
    // mission ends the run.
    std::function<bool()> reload;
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
    // Lets go of the mouse and the engine keys, so that an order of the ship is not taken back.
    void hands_off();
    // Flies by hand to a point: the mouse steers, W and S open and close the throttle, Shift+W is the cruise engine.
    void fly_to_point(fl::Vec3 point, float arrive);
    // Where the mission wants the player to go: its marker, or the ship it names.
    bool objective_place(fl::Vec3& out) const;
    // Picks the ship in the wing list and takes the formation with it (F4).
    void fly_with(const std::string& ship);
    bool delayed = false;      // FREELANCER_LATE has been waited for
    std::string hesitated_at;  // FREELANCER_HESITATE: the objective it last waited at, and the steps left of that
    int hesitates = 0;
    int losses_seen = 0;
    bool keeps_up =
        false;  // after a loss: no detour, only a later start, for a fight where the friends must not be alone
    double aside_until = 0;  // after a loss, or in a fight that gets nowhere, the ship first goes off to one side
    fl::Vec3 aside{};
    int duel = 0;  // the enemy fought now, what is left of it and since when that has not become less
    float duel_left = 0;
    double duel_since = 0;
    // In and out of a fight against many: once the shield and a third of the repair kits (at most eight) are gone the
    // ship cruises off, nobody fires from a cruising ship. Whoever follows is fought out there, away from the others.
    // Returns true while it does that.
    struct Retreat {
        double longest;                // seconds
        float distance;                // how far off
        const fl::Fighter* away_from;  // nullptr: from the nearest enemy
    };
    int back_losses = -1, back_kits = 0;  // the ship it was, the kits on the way in
    bool back_out = false, back_chased = false;
    bool draws_back(const Retreat& how);
    // On something that stands still, never standing still oneself: in with the guns open, past it, and round again.
    bool past = false;  // beyond the target, on the way to that point
    fl::Vec3 beyond{};
    void attack_run(const fl::Fighter& target);
    void break_the_circle();  // for a plan that hunts by itself; in_space() does it for the other fights
    void step();
    // Goes on with the plans of another pilot; what the hands hold and the clock stay.
    void take_plans(const Autopilot& other);

private:
    void on_base();
    void in_space();
    void mend();
    void picture(const std::string& name) const;
    void log();
    void trace() const;
};

// A ship with one kind of gun on every free weapon hardpoint and full stocks of repair kits and batteries.
struct Purchase {
    const char* package;
    const char* gun;
    const char* thruster;  // "" for none
};
// The Anubis: the Osiris sells it from level 16 for 1000 credits, and the gun from the same level.
constexpr Purchase kAnubis = {"oe_package", "fc_or_gun02_mark02", ""};
// The Hawk with guns from the same dealers on Kyushu, about 121,000 credits: what the whole run flies in M08 to M10.
constexpr Purchase kHawkShip = {"bhe_package", "ku_gun01_mark01", "ge_s_thruster_03"};
void buy_ship(const fl::Install& install, const fl::Texts& texts, fl::Voyage& voyage, const Purchase& purchase);

// With FREELANCER_PICTURES=<folder> what the player sees now is written there.
void picture_of(fl::Voyage& voyage, const std::string& name);

// The plans for each part of the story, from the files that fly those missions one by one.
Autopilot pilot_m01_m02(fl::Voyage& voyage);
Autopilot pilot_m03(fl::Voyage& voyage);
Autopilot pilot_m04(fl::Voyage& voyage);
Autopilot pilot_m05_m07(fl::Voyage& voyage, const fl::Install& install);  // the install must outlive the pilot
Autopilot pilot_m08_m10(fl::Voyage& voyage);
Autopilot pilot_m11_m13(fl::Voyage& voyage);

// The gate to take in `from` to come towards `to`, "" without a way.
std::string gate_towards(const fl::Install& install, const std::string& from, const std::string& to);

// The mission the game is in, "" when the story is over.
std::string current(fl::Voyage& voyage);
// Plays until the story has gone on from `mission` (it has succeeded then) or something ends the run; checks that.
void play_through(fl::Voyage& voyage, Autopilot& pilot, const std::string& mission);

inline std::set<std::string> waiting_triggers(const fl::Story& story) {
    std::set<std::string> out;
    for (const fl::MissionTrigger* trigger : story.runner().waiting()) out.insert(trigger->nickname);
    return out;
}

inline std::set<std::string> ships_of(const fl::Story& story) {
    const std::vector<std::string> names = story.fleet().names();
    return {names.begin(), names.end()};
}

// No key and no console kills the player: the hull is gone by hand, the game does the rest.
inline void lose_ship(fl::Voyage& voyage) {
    const fl::Battle& battle = voyage.skirmish().battle();
    const int losses = voyage.losses();
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast): the battle gives no way to shoot a ship down by hand
    const_cast<fl::Fighter*>(battle.find(voyage.skirmish().player()))->alive = false;
    voyage.advance(fl::kTick * 1.5);
    re::test::check(voyage.losses() == losses + 1, "the ship is lost");
}

// Where every ship of the mission is, to the metre, after `seconds` with nothing held: the same after two loads of the
// same state if nothing the flight needs was left out of it.
inline std::string places_after(fl::Voyage& voyage, double seconds) {
    voyage.release_all();
    for (int i = 0; i < static_cast<int>(seconds * 10); ++i) voyage.advance(0.1);
    std::string out;
    const auto add = [&](const std::string& name, fl::Vec3 at) {
        out += " " + name + "=" + std::to_string(std::lround(at.x)) + "," + std::to_string(std::lround(at.y)) + "," +
               std::to_string(std::lround(at.z));
    };
    add("Player", voyage.space().ship().position);
    for (const std::string& name : voyage.story()->fleet().names())
        if (const fl::Fighter* ship = voyage.story()->fleet().fighter(name)) add(name, ship->ship.position);
    return out;
}

}  // namespace fltest
