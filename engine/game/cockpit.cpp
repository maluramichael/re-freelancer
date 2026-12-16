#include "game/cockpit.h"

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "render/model_scene.h"

namespace fl {
namespace {

// The camera nodes of the cockpits see from 0.1, the flight from 2. Grown by this around the eye the interior looks
// the same and nothing of it is cut off.
constexpr float kGrown = 20;

Vec3 place_of(const Mat4& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

// The camera of a cockpit model is a part without a surface, "cockpit cam" or "cockpit camera". All of them look
// straight ahead, so only its place counts.
const ModelPart* camera_of(const Model& model) {
    for (const ModelPart& part : model.parts)
        if (part.levels.empty() && lower(part.name).find("cam") != std::string::npos) return &part;
    return nullptr;
}

// [Cockpit] mesh of the cockpit's ini, "" without one.
std::string mesh_of(const Install& install, const std::string& ini) {
    for (const IniSection& section : parse_ini(read_file(ini)))
        if (same_name(section.name, "Cockpit")) {
            const std::string mesh = text_value(section, "mesh");
            if (!mesh.empty()) return resolve(install.data_dir, mesh);
        }
    return "";
}

}  // namespace

std::unique_ptr<Cockpit> Cockpit::load(const Install& install, const ShipArch& ship, const Model& hull) {
    const std::string mesh = ship.cockpit.empty() ? "" : mesh_of(install, ship.cockpit);
    if (mesh.empty()) return nullptr;
    const Utf utf = Utf::parse(read_file(mesh));
    auto cockpit = std::make_unique<Cockpit>();
    cockpit->asset_.model = load_model(utf);
    cockpit->asset_.materials.add(utf);
    for (const std::string& path : ship.materials) cockpit->asset_.materials.add(Utf::parse(read_file(path)));
    const ModelPart* camera = camera_of(cockpit->asset_.model);
    if (!camera) return nullptr;
    cockpit->camera_ = place_of(camera->transform);
    cockpit->eye_ = cockpit->camera_;
    // The cockpit sits at this place of the ship.
    for (const Hardpoint& point : hull.hardpoints)
        if (same_name(point.name, "HpCockpit")) cockpit->eye_ = place_of(point.transform) + cockpit->camera_;
    return cockpit;
}

void Cockpit::add(Scene& scene, const Mat4& ship) const {
    Mat4 grown;
    grown.m[0][0] = grown.m[1][1] = grown.m[2][2] = kGrown;
    const size_t first = scene.draws.size();
    add_model(scene, asset_.model, asset_.materials, ship * translation(eye_) * grown * translation(camera_ * -1.0f));
    for (size_t i = first; i < scene.draws.size(); ++i) scene.draws[i].front = true;
}

}  // namespace fl
