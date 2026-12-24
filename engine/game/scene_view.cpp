#include "game/scene_view.h"

#include <algorithm>
#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "game/flight.h"
#include "render/model_scene.h"

namespace fl {
namespace {

// What a script means by a template: the model of PetalDB.ini, and beside the player also the ships and goods a dealer
// shows. ponytail: only there. The room sets and films name such things too, but Manhattan's set holds the ships of
// its traffic, which would hang still in the air without the traffic scripts.
std::map<std::string, Archetype> templates(const Install& install, bool beside) {
    std::map<std::string, Archetype> out = beside ? load_props(install) : std::map<std::string, Archetype>();
    for (const auto& [name, model] : load_petals(install)) {
        Archetype archetype;
        archetype.model = model;
        out[name] = std::move(archetype);
    }
    return out;
}

// The room draws it already.
bool repeats_set(const SceneEntity& entity, const Stage& set) {
    const std::string look = lower(entity.template_name);
    return lower(entity.name).compare(0, 4, "set_") == 0 &&
           std::any_of(set.models.begin(), set.models.end(),
                       [&](const StageModel& model) { return model.petal == look; });
}

}  // namespace

SceneView::SceneView(const Install& install, const Stage& stage, const std::string& path, SceneRole role)
    : taken_(std::move(role.taken)), effects_(install) {
    SceneScript script = read_scene_script(parse_script(read_file(path)));
    const std::map<std::string, Archetype> known = templates(install, role.beside);
    for (const SceneEntity& entity : script.entities) {
        if (role.beside && repeats_set(entity, stage)) continue;
        try {
            add_entity(install, entity, known);
        } catch (const std::exception& error) {
            std::printf("scene, %s: %s\n", entity.name.c_str(), error.what());
        }
    }
    std::set<std::string> wanted;
    for (const SceneEvent& event : script.events)
        if (event.kind == SceneEventKind::Motion) wanted.insert(lower(text_in(&event.props, "animation")));
    for (const std::string& file : motion_files(install)) add_motions(Utf::parse(read_file(file)), wanted, motions_);
    run_ = std::make_unique<SceneRun>(
        std::move(script), motions_, stage,
        [this](const std::string& entity, const std::string& part, Mat4& out) { return find(entity, part, out); });
}

void SceneView::add_entity(const Install& install, const SceneEntity& entity,
                           const std::map<std::string, Archetype>& known) {
    const std::string name = lower(entity.name), look = lower(entity.template_name);
    if (entity.kind == SceneEntityKind::Person) {
        const Person person = load_costume(install, look);
        if (!person.body.empty()) puppets_[name].puppet = std::make_unique<Puppet>(person);
    }
    if (entity.kind == SceneEntityKind::Effect)
        if (EffectAsset* asset = effects_.find(look)) glows_[name].asset = asset;
    const auto found = known.find(look);
    if (entity.kind != SceneEntityKind::Model || entity.hidden || found == known.end()) return;
    std::unique_ptr<Asset>& asset = props_[look];
    if (!asset) asset = load_asset(install, found->second);
    models_[name] = asset.get();
}

void SceneView::pose(Actor& actor, const std::string& name) {
    if (!run_ || actor.posed == run_->time()) return;  // while the run is made nobody has moved yet
    actor.posed = run_->time();  // first: two who look at each other must not ask each other forever
    actor.puppet->pose(run_->layers(name), true);
    static const Vec3 axes[6] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {-1, 0, 0}, {0, -1, 0}, {0, 0, -1}};
    std::vector<Aim> aims;
    for (const SceneAim& look : run_->aims(name)) {
        const Mat4 into = inverse_rigid(run_->world(name));
        Aim aim;
        aim.bone = look.bone;
        aim.above = look.above;
        aim.target = transform_point(into, look.target);
        aim.front = axes[look.front];
        aim.up = axes[look.up];
        aim.upward = transform_direction(into, {0, 1, 0});
        aim.reach = look.reach;
        aim.free = look.free;
        aim.share = look.share;
        aims.push_back(std::move(aim));
    }
    actor.puppet->aim(std::move(aims));
}

void SceneView::step() {
    run_->step();
    // What was posed while the step was made saw a scene only half moved.
    for (auto& entry : puppets_) entry.second.posed = -1;
    for (auto& entry : glows_) {
        Glow& glow = entry.second;
        const SceneShine shine = run_->shine(entry.first);
        if (shine.on && !glow.system) {
            glow.system = std::make_unique<ParticleSystem>(glow.asset->file, *glow.asset->effect,
                                                           static_cast<std::uint32_t>(entry.first.size()));
            glow.age = 0;
        }
        if (!glow.system) continue;
        const double run_time = glow.asset->type.run_time;
        glow.system->set_emitting(shine.on && (run_time <= 0 || glow.age < run_time));
        glow.system->update(kTick, run_->world(entry.first), shine.sparam);
        glow.age += kTick;
        if (!shine.on && glow.system->finished()) glow.system.reset();
    }
}

size_t SceneView::particles() const {
    size_t count = 0;
    for (const auto& entry : glows_)
        if (entry.second.system) count += entry.second.system->count();
    return count;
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
    // Last: particles test the depth of what stands and leave none. As in flight, too far away is not drawn.
    const Vec3 eye = transform_point(run_->lens().world, {});
    for (const auto& entry : glows_) {
        const Glow& glow = entry.second;
        if (!glow.system) continue;
        const float range = glow.asset->type.range;
        if (range <= 0 || length(transform_point(run_->world(entry.first), {}) - eye) < range)
            glow.system->draw(scene, glow.asset->sprites);
    }
}

}  // namespace fl
