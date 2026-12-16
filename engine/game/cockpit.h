// The cockpit of a ship, as the ini of shiparch.ini names it: a model around the pilot with a camera node in it.
#pragma once
#include <memory>

#include "data/install.h"
#include "data/scenery.h"
#include "data/ships.h"
#include "render/scene.h"

namespace fl {

class Cockpit {
public:
    // Of the ship with this model. nullptr if the ship has none or its model has no camera. Throws std::runtime_error
    // on damaged files.
    static std::unique_ptr<Cockpit> load(const Install& install, const ShipArch& ship, const Model& hull);

    // Where the pilot's eye is, in the ship's own space.
    Vec3 eye() const { return eye_; }
    // Adds what one sees of the cockpit from that eye; `ship` places the ship in the world.
    void add(Scene& scene, const Mat4& ship) const;

private:
    Asset asset_;
    Vec3 camera_;  // in the cockpit model
    Vec3 eye_;
};

}  // namespace fl
