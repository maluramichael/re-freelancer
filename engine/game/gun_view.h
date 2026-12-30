// The guns on the ships in the picture: each sits on its hardpoint, turns towards what the ship aims at as far as its
// joints go, and plays the motion of a shot.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <utility>

#include "data/combat_data.h"
#include "data/moving.h"
#include "data/scenery.h"
#include "render/scene.h"

namespace fl {

// A ship with its guns.
struct Armed {
    int ship = 0;  // its number in the fight
    const ShipSpec& spec;
    Mat4 hull;
    const Vec3* aim = nullptr;  // a point of the world, nullptr: the guns go back to rest
};

class GunView {
public:
    explicit GunView(Install install) : install_(std::move(install)) {}

    void tick(double seconds) { clock_ += seconds; }
    // All guns of this kind on the ship have just gone off.
    void fired(int ship, const std::string& weapon) { shots_[{ship, weapon}] = clock_; }
    // Appends the guns of a ship.
    void add(Scene& scene, const Armed& armed);
    void clear();

private:
    struct Kind {
        EquipmentLook look;
        std::unique_ptr<Asset> asset;  // nullptr: it has no model that can be read
        Mat4 from_seat;                // undoes the hardpoint the gun is held by
        std::string pitching;          // the part that lifts the barrel, "" for none
        float low = 0, high = 0;       // how far
        const Motion* fire = nullptr;
    };
    struct Aimed {
        float yaw = 0, pitch = 0;
        double at = 0;
    };
    const Kind& kind(const std::string& weapon);

    Install install_;
    bool read_ = false;
    std::map<std::string, EquipmentLook> looks_;
    std::map<std::string, Kind> kinds_;
    std::map<std::pair<int, std::string>, double> shots_;  // when, by ship and weapon
    std::map<std::pair<int, size_t>, Aimed> aimed_;        // by ship and mount
    double clock_ = 0;
};

}  // namespace fl
