#include "game/flight_sound.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

constexpr bool kOnce = false, kLoop = true;
// The ship of a new game, as the voyage flies it.
constexpr char kLoadout[] = "msn_playerloadout";

}  // namespace

FlightState observe(Voyage& voyage) {
    const Space& space = voyage.space();
    const ShipState& ship = space.ship();
    FlightState state;
    state.docked = !voyage.docked().empty();
    state.system = space.sector().system;
    state.order = space.current_order();
    state.target = space.target();
    if (state.target >= 0)
        state.target_type = space.sector().things[static_cast<size_t>(state.target)].object.archetype;
    state.throttle = ship.throttle;
    state.cruise_on = ship.cruise >= 0;
    state.cruise_runs = cruising(ship, space.stats());
    state.drifting = ship.drifting;
    state.boosting = voyage.thrusting();
    state.guns = voyage.skirmish().take_sounds();
    state.bay = voyage.take_bay_sounds();
    state.film = voyage.story() && voyage.story()->film();
    state.pictures = voyage.generation();
    state.money = voyage.player().money;
    state.choice = voyage.choice();
    return state;
}

FlightSound::FlightSound(const Install& install, Mixer& mixer)
    : mixer_(mixer),
      bank_(install),
      engine_(load_engine_sounds(install, kLoadout)),
      weapons_(load_weapon_sounds(install)),
      open_sounds_(load_open_sounds(install)) {}

void FlightSound::play(const std::string& nickname) {
    mixer_.play(bank_.clip(nickname), volume_ * bank_.gain(nickname), kOnce);
}

void FlightSound::keep(Loop loop, const std::string& nickname, float gain) {
    int& voice = voices_[loop];
    if (gain <= 0) {
        mixer_.stop(voice);
        voice = 0;
    } else if (mixer_.playing(voice)) {
        mixer_.set_volume(voice, gain);
    } else {
        voice = mixer_.play(bank_.clip(nickname), gain, kLoop);
    }
}

void FlightSound::silence() {
    for (int& voice : voices_) {
        mixer_.stop(voice);
        voice = 0;
    }
}

void FlightSound::fire(const std::string& weapon) {
    const auto found = weapons_.find(lower(weapon));
    if (found != weapons_.end()) play(found->second.fire);
}

void FlightSound::dry_fire(const std::string& weapon) {
    const auto found = weapons_.find(lower(weapon));
    if (found != weapons_.end()) play(found->second.dry);
}

void FlightSound::loops(const FlightState& now) {
    const auto gain = [this](const std::string& nickname, bool wanted) {
        return wanted ? volume_ * bank_.gain(nickname) : 0.0f;
    };
    const bool flying = !now.docked;
    const bool engine = flying && !now.drifting && now.order != Order::Lane;
    const float rumble = engine_.rumble_idle + (engine_.rumble_full - engine_.rumble_idle) * now.throttle;
    keep(kEngine, engine_.loop, gain(engine_.loop, engine));
    keep(kRumble, engine_.rumble, gain(engine_.rumble, engine) * decibel(rumble));
    keep(kCruise, engine_.cruise_loop, gain(engine_.cruise_loop, flying && now.cruise_runs));
    keep(kThruster, "interior_thruster_sound", gain("interior_thruster_sound", flying && now.boosting));
    keep(kLane, "tl_wind_int", gain("tl_wind_int", flying && now.order == Order::Lane));
}

void FlightSound::engine_events(const FlightState& now) {
    if (now.drifting && !before_.drifting) play(engine_.kill);
    if (!now.drifting && before_.drifting) play(engine_.start);
    if (now.cruise_on && !before_.cruise_on)
        cruise_start_voice_ =
            mixer_.play(bank_.clip(engine_.cruise_start), volume_ * bank_.gain(engine_.cruise_start), kOnce);
    if (!now.cruise_on && before_.cruise_on) {
        mixer_.stop(cruise_start_voice_);  // it may still be charging
        play(engine_.cruise_stop);
    }
}

void FlightSound::flight_events(const FlightState& now) {
    // Through a jump gate or hole everything else is new anyway.
    if (now.system != before_.system) {
        play("jump_out");
        return;
    }
    if (now.order == Order::Lane && before_.order != Order::Lane) play("tl_enter");
    if (now.order != Order::Lane && before_.order == Order::Lane) play("tl_leave_successful");
    if (now.order == Order::Dock && before_.order != Order::Dock) {
        const auto open = open_sounds_.find(now.target_type);
        if (open != open_sounds_.end()) play(open->second);
    }
    if (now.target >= 0 && now.target != before_.target) play("ui_target_change");
    engine_events(now);
}

void FlightSound::base_events(const FlightState& now) {
    if (now.film || before_.film) return;  // its pictures are no button of the room
    if (now.money < before_.money) play("ui_execute_transaction");
    if (now.money > before_.money) play("ui_receive_money");
    // Another room starts with its own choice.
    if (now.pictures != before_.pictures) {
        play("ui_select_confirm");
        return;
    }
    if (now.choice[0] != before_.choice[0]) play("ui_rollover");
    if (now.choice[1] != before_.choice[1] || now.choice[2] != before_.choice[2]) play("ui_select_item");
}

void FlightSound::update(const FlightState& now, float volume) {
    volume_ = volume;
    if (!heard_) {
        if (!now.docked) play(engine_.start);
    } else if (now.docked && before_.docked) {
        base_events(now);
    } else if (now.docked) {
        play("engine_playership_land");
    } else if (before_.docked) {
        play("engine_playership_launch");
        play(engine_.start);
    } else {
        flight_events(now);
    }
    for (const std::string& nickname : now.bay) play(nickname);
    for (const std::string& weapon : now.guns.fired) fire(weapon);
    for (const std::string& weapon : now.guns.empty) dry_fire(weapon);
    for (const std::string& nickname : now.guns.cloaks) play(nickname);
    loops(now);
    before_ = now;
    heard_ = true;
}

}  // namespace fl
