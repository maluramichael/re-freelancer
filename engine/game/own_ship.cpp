#include "game/own_ship.h"

#include <utility>

#include "core/text.h"

namespace fl {

std::shared_ptr<const OwnShip> own_ship(std::shared_ptr<const Asset> asset, std::vector<EffectMount> flames) {
    auto ship = std::make_shared<OwnShip>();
    for (const Hardpoint& point : asset->model.hardpoints)
        if (same_name(point.name, "HpMount")) ship->seat = inverse_rigid(point.transform);
    ship->asset = std::move(asset);
    ship->flames = std::move(flames);
    return ship;
}

}  // namespace fl
