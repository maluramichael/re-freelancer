#include "game/attachment.h"

#include <algorithm>
#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "render/model_scene.h"

namespace fl {

std::unique_ptr<Asset> load_equipment(const EquipmentLook& look, LevelsBy levels) {
    const Utf utf = Utf::parse(read_file(look.model));
    auto asset = std::make_unique<Asset>();
    asset->model = load_model(utf);
    if (levels == LevelsBy::Ini) set_lod_ranges(asset->model, look.lod_ranges);
    asset->materials.add(utf);
    for (const std::string& path : look.materials)
        if (!path.empty()) asset->materials.add(Utf::parse(read_file(path)));
    return asset;
}

Mat4 from_seat(const Model& equipment, const EquipmentLook& look) {
    for (const Hardpoint& point : equipment.hardpoints)
        if (same_name(point.name, look.connects)) return inverse_rigid(point.transform);
    return {};
}

void add_attachment(Scene& scene, const Attachment& piece, const Mat4& hull) {
    add_model(scene, piece.asset->model, piece.asset->materials, hull * piece.place);
}

std::shared_ptr<const Asset> AttachmentLibrary::asset(const std::string& item, const EquipmentLook& look,
                                                      LevelsBy levels) {
    const auto known = assets_.find({item, levels});
    if (known != assets_.end()) return known->second;
    std::shared_ptr<const Asset>& asset = assets_[{item, levels}];
    try {
        asset = load_equipment(look, levels);
    } catch (const std::exception& error) {
        std::printf("equipment %s: %s\n", item.c_str(), error.what());
    }
    return asset;
}

std::vector<Attachment> AttachmentLibrary::of(const Model& ship, const std::vector<Mounted>& equipment,
                                              LevelsBy levels) {
    if (!read_) looks_ = load_equipment_looks(install_);
    read_ = true;
    std::vector<Attachment> attached;
    for (const Mounted& piece : equipment) {
        const std::string item = lower(piece.item);
        const auto look = looks_.find(item);
        if (look == looks_.end() || look->second.model.empty()) continue;
        const auto holder = std::find_if(ship.hardpoints.begin(), ship.hardpoints.end(), [&](const Hardpoint& point) {
            return same_name(point.name, piece.hardpoint);
        });
        if (holder == ship.hardpoints.end()) continue;
        const std::shared_ptr<const Asset> model = asset(item, look->second, levels);
        if (model)
            attached.push_back({model, holder->transform * from_seat(model->model, look->second), look->second.aims});
    }
    return attached;
}

}  // namespace fl
