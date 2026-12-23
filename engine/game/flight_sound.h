// The sounds of the flight and of the buttons on a base. Watches the voyage and changes nothing in it: what lasts
// (engine, cruise, trade lane) is a loop that runs while it should, what happens (a dock, a jump, a click) is heard
// once when the state changes. Which sound belongs to which moment is our assumption (docs/formate.md, sound).
#pragma once
#include <array>
#include <map>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/sounds.h"
#include "game/voyage.h"

namespace fl {

// What can be heard of a voyage at one moment.
struct FlightState {
    bool docked = false;
    std::string system;
    Order order = Order::None;
    int target = -1;
    std::string target_type;  // archetype of the target, "" without one
    float throttle = 0;
    bool cruise_on = false;    // switched on, charging or running
    bool cruise_runs = false;  // charged
    bool drifting = false;
    bool boosting = false;
    bool film = false;  // a scene plays
    int pictures = 0;   // counts up with another room
    int money = 0;
    std::array<int, 3> choice{};   // on a base: button, person of the bar, ware of the trader
    std::vector<std::string> bay;  // what the cargo bay made heard since the last look
    GunSounds guns;                // shots since the last look
};

FlightState observe(Voyage& voyage);

class FlightSound {
public:
    // The mixer must live as long as this. Throws std::runtime_error if the player's data cannot be read.
    FlightSound(const Install& install, Mixer& mixer);
    ~FlightSound() { silence(); }
    FlightSound(const FlightSound&) = delete;
    FlightSound& operator=(const FlightSound&) = delete;
    FlightSound(FlightSound&&) = delete;
    FlightSound& operator=(FlightSound&&) = delete;

    // Once a frame; `volume` 0..1 is the setting for sounds.
    void update(const FlightState& now, float volume);
    // Ends the loops while the flight is not on the screen; the next update starts them again.
    void silence();
    // For combat: the shot of a weapon by its nickname, and the click of an empty one.
    void fire(const std::string& weapon);
    void dry_fire(const std::string& weapon);

private:
    enum Loop { kEngine, kRumble, kCruise, kThruster, kLane, kLoops };

    void play(const std::string& nickname);
    // Runs the loop at this gain; a gain of 0 ends it.
    void keep(Loop loop, const std::string& nickname, float gain);
    void loops(const FlightState& now);
    void flight_events(const FlightState& now);
    void engine_events(const FlightState& now);
    void base_events(const FlightState& now);

    Mixer& mixer_;
    SoundBank bank_;
    EngineSounds engine_;
    std::map<std::string, WeaponSounds> weapons_;
    std::map<std::string, std::string> open_sounds_;
    FlightState before_;
    bool heard_ = false;  // before_ holds a state
    float volume_ = 1;
    std::array<int, kLoops> voices_{};
    int cruise_start_voice_ = 0;
};

}  // namespace fl
