#include "game/own_ship.h"

#include <utility>

#include "core/text.h"
#include "render/model_scene.h"

namespace fl {

std::shared_ptr<const OwnShip> own_ship(std::shared_ptr<const Asset> asset, std::vector<EffectMount> flames,
                                        std::vector<Attachment> attached) {
    auto ship = std::make_shared<OwnShip>();
    for (const Hardpoint& point : asset->model.hardpoints)
        if (same_name(point.name, "HpMount")) ship->seat = inverse_rigid(point.transform);
    ship->asset = std::move(asset);
    ship->flames = std::move(flames);
    ship->attached = std::move(attached);
    return ship;
}

void add_own_ship(Scene& scene, const OwnShip& ship, const Mat4& place) {
    const Mat4 hull = place * ship.seat;
    add_model(scene, ship.asset->model, ship.asset->materials, hull);
    for (const Attachment& piece : ship.attached) add_attachment(scene, piece, hull);
}

}  // namespace fl
