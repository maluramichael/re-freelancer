// The ship the player flies as rooms and scenes show it: what they call "PlayerShip". The original has one such object;
// a room stands it on its place and a scene that names it takes it from there (freelancer.exe 0x0044e430).
#pragma once
#include <memory>
#include <vector>

#include "core/math.h"
#include "data/scenery.h"
#include "data/ship_effects.h"
#include "game/attachment.h"
#include "render/scene.h"

namespace fl {

struct OwnShip {
    std::shared_ptr<const Asset> asset;
    Mat4 seat;  // from the model to the place it is given: it stands on its hardpoint HpMount (0x00448c40)
    std::vector<EffectMount> flames;   // of the engine it has mounted, one per nozzle
    std::vector<Attachment> attached;  // the equipment on its outside
};

std::shared_ptr<const OwnShip> own_ship(std::shared_ptr<const Asset> asset, std::vector<EffectMount> flames = {},
                                        std::vector<Attachment> attached = {});

// Appends the ship with its equipment; `place` is that of its HpMount.
void add_own_ship(Scene& scene, const OwnShip& ship, const Mat4& place);

}  // namespace fl
