#include "data/scenery.h"

#include <stdexcept>

#include "assets/sphere.h"
#include "core/files.h"
#include "core/text.h"
#include "data/moving.h"

namespace fl {
namespace {

Utf open_utf(const Install& install, const std::string& name) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) throw std::runtime_error("missing game file: " + name);
    return Utf::parse(read_file(path));
}

}  // namespace

std::unique_ptr<Asset> load_asset(const Install& install, const Archetype& archetype) {
    const Utf model = open_utf(install, archetype.model);
    auto asset = std::make_unique<Asset>();
    asset->model = extension(lower(archetype.model)) == ".sph" ? load_sphere(model) : load_model(model);
    set_lod_ranges(asset->model, {{"", archetype.lod_ranges}});
    asset->materials.add(model);
    for (const std::string& name : archetype.materials) asset->materials.add(open_utf(install, name));
    return asset;
}

Scenery load_scenery(const Install& install, const StarSystem& system) {
    const std::map<std::string, Archetype> archetypes = load_archetypes(install);
    const std::map<std::string, std::vector<std::string>> motions = load_loadout_motions(install);
    Scenery scenery;
    scenery.lights = load_system_lights(install, system.nickname);
    for (const SystemObject& object : system.objects) {
        const auto found = archetypes.find(object.archetype);
        if (found == archetypes.end() || found->second.model.empty() || same_name(found->second.type, "SUN")) continue;
        std::unique_ptr<Asset>& asset = scenery.assets[object.archetype];
        if (!asset) asset = load_asset(install, found->second);
        const Archetype& archetype = found->second;
        Body body;
        body.nickname = object.nickname;
        body.type = archetype.type;
        body.asset = asset.get();
        body.world = translation(object.position) * turned(object.rotation);
        body.gate = !archetype.opens.empty();
        // Ships dock at the first place of a base (see place_mount in game/sector.cpp), so that is the door that opens.
        body.opens = lower(body.gate || archetype.docks.empty() ? archetype.opens : archetype.docks.front().opens);
        body.loadout = object.loadout.empty() ? archetype.loadout : object.loadout;
        const auto lasting = motions.find(body.loadout);
        if (lasting != motions.end()) body.lasting = lasting->second;
        scenery.bodies.push_back(std::move(body));
    }
    return scenery;
}

}  // namespace fl
