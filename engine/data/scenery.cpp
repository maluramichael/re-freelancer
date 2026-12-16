#include "data/scenery.h"

#include <stdexcept>

#include "assets/sphere.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

Utf open_utf(const Install& install, const std::string& name) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) throw std::runtime_error("missing game file: " + name);
    return Utf::parse(read_file(path));
}

// ponytail: the order of the three turns (z, then x, then y) is taken over from Librelancer, not checked in the game.
Mat4 place(const SystemObject& object) {
    constexpr float kRadians = 3.14159265f / 180.0f;
    const Vec3 r = object.rotation * kRadians;
    return translation(object.position) * rotation_y(r.y) * rotation_x(r.x) * rotation_z(r.z);
}

}  // namespace

std::unique_ptr<Asset> load_asset(const Install& install, const Archetype& archetype) {
    const Utf model = open_utf(install, archetype.model);
    auto asset = std::make_unique<Asset>();
    asset->model = extension(lower(archetype.model)) == ".sph" ? load_sphere(model) : load_model(model);
    asset->materials.add(model);
    for (const std::string& name : archetype.materials) asset->materials.add(open_utf(install, name));
    return asset;
}

Scenery load_scenery(const Install& install, const StarSystem& system) {
    const std::map<std::string, Archetype> archetypes = load_archetypes(install);
    Scenery scenery;
    for (const SystemObject& object : system.objects) {
        const auto found = archetypes.find(object.archetype);
        if (found == archetypes.end() || found->second.model.empty() || same_name(found->second.type, "SUN")) continue;
        std::unique_ptr<Asset>& asset = scenery.assets[object.archetype];
        if (!asset) asset = load_asset(install, found->second);
        scenery.bodies.push_back({object.nickname, found->second.type, asset.get(), place(object)});
    }
    return scenery;
}

}  // namespace fl
