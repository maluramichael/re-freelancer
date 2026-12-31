#include "game/room_assets.h"

#include <algorithm>

namespace fl {
namespace {

// Bound what is retained between rooms; the assets of a live view are owned by that view as well.
constexpr size_t kBudget = 48 * 1024 * 1024;
constexpr size_t kMaxAssets = 128;

struct Footprint {
    size_t bytes = 4096;  // allowance for small allocations
    void add(size_t count, size_t width) {
        bytes = count > (kBudget - bytes) / width ? kBudget : bytes + count * width;
    }

    template <class T>
    void add(const std::vector<T>& items) {
        add(items.capacity(), sizeof(T));
    }

    void add(const MaterialLibrary& library) {
        add(library.materials.size(), sizeof(Material));
        for (const auto& texture : library.textures) add(texture.second.pixels);
    }
};

size_t asset_bytes(const Asset& asset) {
    Footprint size;
    size.add(asset.materials);
    size.add(asset.model.parts);
    size.add(asset.model.hardpoints);
    size.add(asset.model.joints.size(), sizeof(ModelJoint));
    for (const auto& mesh : asset.model.meshes) {
        size.add(mesh.second.vertices);
        size.add(mesh.second.indices);
        size.add(mesh.second.groups);
    }
    for (const auto& part : asset.model.parts) {
        size.add(part.levels);
        size.add(part.reach);
    }
    for (const auto& motion : asset.model.motions)
        for (const auto& bone : motion.second.bones) size.add(bone.second);
    return size.bytes;
}

size_t asset_bytes(const FigureAsset& asset) {
    Footprint size;
    size.add(asset.materials);
    size.add(asset.figure.bones);
    size.add(asset.figure.order);
    size.add(asset.figure.vertices);
    size.add(asset.figure.spans);
    size.add(asset.figure.weights);
    size.add(asset.figure.groups);
    size.add(asset.figure.hardpoints);
    for (const FigureGroup& group : asset.figure.groups) size.add(group.indices);
    return size.bytes;
}

}  // namespace

template <class Item, class Load>
std::shared_ptr<const Item> RoomAssets::get(const std::string& name, const Load& load) {
    using Handle = std::shared_ptr<const Item>;
    const auto cached = std::find_if(recent_.begin(), recent_.end(), [&](const Entry& entry) {
        return entry.name == name && std::holds_alternative<Handle>(entry.asset);
    });
    if (cached != recent_.end()) {
        recent_.splice(recent_.begin(), recent_, cached);
        return std::get<Handle>(cached->asset);
    }
    Handle asset = load();
    if (!asset) return {};
    const size_t bytes = asset_bytes(*asset);
    if (bytes >= kBudget) return asset;
    while (bytes > kBudget - bytes_ || recent_.size() == kMaxAssets) {
        bytes_ -= recent_.back().bytes;
        recent_.pop_back();
    }
    recent_.push_front({name, asset, bytes});
    bytes_ += bytes;
    return asset;
}

std::shared_ptr<const Asset> RoomAssets::find(const Install& install, const std::string& name) {
    if (!loaded_) {
        templates_ = load_templates(install);
        loaded_ = true;
    }
    const auto found = templates_.find(name);
    if (found == templates_.end()) return {};
    return get<Asset>(name, [&] { return load_asset(install, found->second); });
}

std::shared_ptr<const FigureAsset> RoomAssets::figure(const std::string& path) {
    return get<FigureAsset>(path, [&] {
        auto asset = std::make_shared<FigureAsset>();
        const Utf utf = Utf::parse(read_file(path));
        asset->figure = load_figure(utf);
        asset->materials.add(utf);
        return asset;
    });
}

}  // namespace fl
