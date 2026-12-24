#include "game/scene_view.h"

#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "render/model_scene.h"

namespace fl {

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
        [this](const std::string& entity, const std::string& part, Mat4& out) { return find(entity, part, out); },
        stage_);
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
int SceneView::group_of(const std::string& name) const {
    const SceneEntity* entity = run_->script().entity(name);
    return entity ? entity->group : 0;
}

void SceneView::add(Scene& scene) {
    for (auto& entry : puppets_) {
        pose(entry.second, entry.first);
        const Mat4 place = run_->world(entry.first);
        entry.second.puppet->draw(scene, place, run_->lighting(), group_of(entry.first));
    }
    for (const auto& entry : models_) {
        const Mat4 place = run_->world(entry.first);
        const size_t first = scene.draws.size();
        add_model(scene, entry.second->model, entry.second->materials, place);
        std::vector<LitDraw>& lit = lit_[entry.first];
        lit.resize(scene.draws.size() - first);
        const int group = group_of(entry.first);
        for (size_t i = first; i < scene.draws.size(); ++i)
            lit[i - first].light(scene.draws[i], run_->lighting(), group);
    }
}

}  // namespace fl
