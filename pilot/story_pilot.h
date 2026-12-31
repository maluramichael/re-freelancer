// The story pilot: it plays the story missions, for the tests and for `freelancer -story`. It gives the orders a player
// gives: keys, the mouse, and what the screen offers; the fights are flown by the combat autopilot (Skirmish::hunt). It
// reads the objective, the room and the ship and sets nothing in the game. If the ship is destroyed, the game goes back
// to the mission's save point, as for a player. What differs from mission to mission is in the three plans a test sets.
#pragma once
#include <cmath>
#include <functional>
#include <set>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/texts.h"
#include "game/story_kit.h"
#include "game/voyage.h"

namespace fltest {

constexpr int kRightButton = 0x02;  // the guns, in mouse flight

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

    explicit Autopilot(fl::Voyage& voyage) : voyage(voyage) { voyage.fly_through_cameras(); }

    fl::Voyage& voyage;
    int restock_cost = 0;  // credits paid for kits, batteries and repairs so far
    double time = 0;
    double again = 0;      // when an order may be given again
    double looked_at = 0;  // for a job: when the pilot last noted where the ship was
    fl::Vec3 was_at{};
    std::string said;                // the last line of the log
    double next_repair = 0;          // when a repair kit may be used again
    double next_battery = 0;         // the same for a shield battery: a player presses the two apart
    float mend_below = 0.5f;         // the share of the hull from which a repair kit is used
    double mend_pause = kMendPause;  // a plan that needs more of them (the ambush of M06) takes less
    bool thrifty = false;            // for a job that must earn more than it costs: no battery while the hull holds
    bool mouse_flight = false;
    // The mission has failed: loads the last saved game as a player does. Without it, or if it returns false, a failed
    // mission ends the run.
    std::function<bool()> reload;
    std::string pictures = "m01a";  // the start of the file names of FREELANCER_PICTURES

    // Called at the end of every step: the game draws its picture there.
    std::function<void()> shown;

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
    bool stocked = false;      // kits and batteries were bought on this stay
    bool mended = false;       // the repair of the hull was asked for on this stay
    bool rejoins = false;      // M08: on the way back to the transport it has run far from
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
    // The same on something with a guard whose guns reach far: in from the side turned away from that and out again
    // before it can fire.
    void strike(const fl::Fighter& target, fl::Vec3 guard, float reach);
    // Fires at it from a place where its turrets or those of its guards do not reach the ship.
    void fire_from(fl::Vec3 spot, const fl::Fighter& target);
    // The next point on the way there that leads round the reach of a battleship.
    fl::Vec3 round_the_guard(fl::Vec3 there, fl::Vec3 guard, float reach) const;
    // The next point on the way there that leads round a station: a ship that flies against one stands still under
    // fire.
    fl::Vec3 round_the_walls(fl::Vec3 there);
    std::vector<fl::Vec3> detour;  // round a wall, the next point first; empty while the straight way is free
    double walls_seen = -1;        // when the pilot last looked for walls
    void break_the_circle();       // for a plan that hunts by itself; in_space() does it for the other fights
    void step();
    // Goes on with the plans of another pilot; what the hands hold and the clock stay.
    void take_plans(const Autopilot& other);

private:
    void on_base();
    bool skips_entrance();
    bool pays_for_repair(const std::vector<std::string>& buttons);
    void stock_up();
    void press_button(const std::vector<std::string>& buttons, const std::string& wanted, bool talk);
    void in_space();
    void fly_aside();
    void start_late();
    void hesitate_at_new_objective();
    void note_loss();
    void mend();
    void picture(const std::string& name) const;
    void log();
    void trace() const;
};

// A mission that failed or cannot be won any more is not the end for a player: the last saved game is loaded, from the
// text that is in the file.
struct SavedGame {
    std::string text;
    int reloads = 0;

    // Keeps what the voyage saves and lets the pilot load it. It must outlive the pilot's run.
    void follow(Autopilot& pilot);
};

// Puts the player into that ship with full stocks, without paying.
void buy_ship(const fl::Install& install, const fl::Texts& texts, fl::Voyage& voyage, const fl::Outfit& outfit);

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
std::string current(const fl::Voyage& voyage);
// How a mission went, `what` in words.
struct Verdict {
    bool ok;
    std::string what;
};
// Between two missions (game/story.h, worth_before): flies jobs from the board until the next one begins.
bool earn_the_next(Autopilot& pilot, const fl::Install& install);  // the install must outlive the pilot
// Plays until the story has gone on from `mission` (it has succeeded then) or something ends the run.
Verdict play_mission(fl::Voyage& voyage, Autopilot& pilot, const std::string& mission);

// Does the mission wait for this trigger?
bool waits(const Autopilot& pilot, const char* trigger);

// What the mission runner has said so far, kept by the plans of M08 to M10: the story goes on at once after a success.
struct Books {
    std::set<std::string> not_done, unknown;
};
Books& books();

inline std::set<std::string> waiting_triggers(const fl::Story& story) {
    std::set<std::string> out;
    for (const fl::MissionTrigger* trigger : story.runner().waiting()) out.insert(trigger->nickname);
    return out;
}

inline std::set<std::string> ships_of(const fl::Story& story) {
    const std::vector<std::string> names = story.fleet().names();
    return {names.begin(), names.end()};
}

}  // namespace fltest
