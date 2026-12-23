// Where things glow: the effects the equipment names (engine, thruster, contrails, the smoke of a station) at the
// hardpoints of the model of its carrier, and the effects of a trade lane.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "assets/model.h"
#include "core/math.h"
#include "data/install.h"
#include "data/loadout.h"

namespace fl {

// What an effect follows. An engine has one trail for the ship of the player and another for all others.
enum class EffectDrive : std::uint8_t { Flame, Trail, PlayerTrail, Thruster, Throttle, Steady };

struct EffectMount {
    std::string effect;  // an [Effect] name
    Mat4 place;          // in the carrier's own space
    EffectDrive drive = EffectDrive::Steady;
};

// [TradeLane] of the equipment: [Effect] names, "" for none.
struct LaneEffects {
    std::string ring_active;             // at the ring a ship uses
    std::string player_travel;           // around the player's ship on the way
    std::string ship_travel, ship_exit;  // around another ship on the way, and where it leaves
};

class EffectFittings {
public:
    // Throws std::runtime_error if a file is damaged.
    explicit EffectFittings(const Install& install);

    // Throws std::runtime_error for an unknown ship.
    std::vector<EffectMount> of(const std::string& ship, const std::vector<Mounted>& equipment) const;
    // What a station, a jump hole or a satellite with this loadout keeps glowing, on its model.
    std::vector<EffectMount> of_solar(const Model& model, const std::string& loadout) const;
    const LaneEffects& lane() const { return lane_; }

private:
    struct Engine {
        std::string flame, trail, player_trail;
    };
    struct Thruster {
        std::string particles;
        Mat4 nozzle;  // from the hardpoint it is mounted at
    };
    struct Attached {
        std::string particles;
        bool throttle = false;
    };
    Install install_;
    std::map<std::string, Engine> engines_;  // these by nickname, lower case
    std::map<std::string, Thruster> thrusters_;
    std::map<std::string, Attached> attached_;
    std::map<std::string, int> nozzles_;  // of the ships
    std::map<std::string, std::vector<Mounted>> loadouts_;
    LaneEffects lane_;
};

}  // namespace fl
