#include "game/scene_view.h"

#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "render/model_scene.h"

namespace fl {
namespace {

constexpr float kChest = 1.3f;  // metres above the floor, where the light on a person is measured

// The colour with that light on it, its alpha as it was.
std::uint32_t shaded(std::uint32_t color, std::uint32_t light) {
    std::uint32_t out = color & 0xFF000000u;
    for (const int shift : {0, 8, 16}) out |= (color >> shift & 255u) * (light >> shift & 255u) / 255u << shift;
    return out;
}

}  // namespace

SceneView::SceneView(const Install& install, const Stage& stage, const std::string& path, std::set<std::string> taken)
    : stage_(stage), taken_(std::move(taken)) {
    SceneScript script = read_scene_script(parse_script(read_file(path)));
    const std::map<std::string, std::string> petals = load_petals(install);
    for (const SceneEntity& entity : script.entities) {
        const std::string name = lower(entity.name), look = lower(entity.template_name);
        try {
            if (entity.kind == SceneEntityKind::Person) {
                const Person person = load_costume(install, look);
                if (!person.body.empty()) puppets_[name].puppet = std::make_unique<Puppet>(person);
            }
            const auto petal = petals.find(look);
            if (entity.kind != SceneEntityKind::Model || entity.hidden || petal == petals.end()) continue;
            std::unique_ptr<Asset>& asset = props_[look];
            if (!asset) {
                Archetype archetype;
                archetype.model = petal->second;
                asset = load_asset(install, archetype);
            }
            models_[name] = asset.get();
        } catch (const std::exception& error) {
            std::printf("scene, %s: %s\n", entity.name.c_str(), error.what());
        }
    }
    std::set<std::string> wanted;
    for (const SceneEvent& event : script.events)
        if (event.kind == SceneEventKind::Motion) wanted.insert(lower(text_in(&event.props, "animation")));
    for (const std::string& file : motion_files(install)) add_motions(Utf::parse(read_file(file)), wanted, motions_);
    run_ = std::make_unique<SceneRun>(
        std::move(script), motions_, stage.markers,
        [this](const std::string& entity, const std::string& part, Mat4& out) { return find(entity, part, out); });
}

void SceneView::pose(Actor& actor, const std::string& name) {
    if (!run_ || actor.posed == run_->time()) return;  // while the run is made nobody has moved yet
    actor.posed = run_->time();
    actor.puppet->pose(run_->layers(name), true);
}

bool SceneView::find(const std::string& entity, const std::string& part, Mat4& out) {
    const std::string name = lower(entity);
    const auto actor = puppets_.find(name);
    if (actor != puppets_.end()) {
        pose(actor->second, name);
        return actor->second.puppet->find(part, out);
    }
    const auto model = models_.find(name);
    if (model == models_.end()) return false;
    for (const Hardpoint& hardpoint : model->second->model.hardpoints) {
        if (!same_name(hardpoint.name, part)) continue;
        out = hardpoint.transform;
        return true;
    }
    return false;
}

// What reaches a point from the side of the camera.
std::uint32_t SceneView::light(Vec3 point) const {
    return argb(light_at(stage_, point, normalize(transform_point(run_->lens().world, {}) - point)));
}

void SceneView::add(Scene& scene) {
    for (auto& entry : puppets_) {
        pose(entry.second, entry.first);
        const Mat4 place = run_->world(entry.first);
        entry.second.puppet->draw(scene, place, light(transform_point(place, {0, kChest, 0})));
    }
    for (const auto& entry : models_) {
        const Mat4 place = run_->world(entry.first);
        const size_t first = scene.draws.size();
        add_model(scene, entry.second->model, entry.second->materials, place);
        const std::uint32_t shade = light(transform_point(place, {}));
        for (size_t i = first; i < scene.draws.size(); ++i) {
            scene.draws[i].color = shaded(scene.draws[i].color, shade);
            scene.draws[i].prelit = true;
        }
    }
}

}  // namespace fl
