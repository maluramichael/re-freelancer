#include "game/scene_view.h"

#include <algorithm>
#include <cstdio>

#include "core/files.h"
#include "core/load_trace.h"
#include "core/text.h"
#include "game/flight.h"
#include "render/model_scene.h"

namespace fl {
namespace {

// The room draws it already.
bool repeats_set(const SceneEntity& entity, const Stage& set) {
    const std::string look = lower(entity.template_name);
    return lower(entity.name).compare(0, 4, "set_") == 0 &&
           std::any_of(set.models.begin(), set.models.end(),
                       [&](const StageModel& model) { return model.petal == look; });
}

}  // namespace

SceneView::SceneView(const Install& install, const Stage& stage, const std::string& path, SceneRole role)
    : taken_(std::move(role.taken)),
      ship_(std::move(role.ship)),
      effects_(role.effects ? std::move(role.effects) : std::make_shared<EffectLibrary>(install)) {
    const LoadTimer loading("scene", path);
    SceneScript script = read_scene_script(parse_script(read_file(path)));
    const std::map<std::string, Archetype> known =
        role.room_effects ? std::map<std::string, Archetype>() : load_templates(install);
    for (const SceneEntity& entity : script.entities) {
        if (role.room_effects && entity.kind != SceneEntityKind::Effect) continue;
        if (role.beside && repeats_set(entity, stage)) continue;
        try {
            add_entity(install, entity, known);
        } catch (const std::exception& error) {
            std::printf("scene, %s: %s\n", entity.name.c_str(), error.what());
        }
    }
    std::set<std::string> wanted;
    for (const SceneEvent& event : script.events)
        if (event.kind == SceneEventKind::Motion && !role.room_effects)
            wanted.insert(lower(text_in(&event.props, "animation")));
    // The landings and launches move nobody, and the files are large.
    const std::vector<std::string> files = wanted.empty() ? std::vector<std::string>() : motion_files(install);
    for (const std::string& file : files) add_motions(Utf::parse(read_file(file)), wanted, motions_);
    if (role.room_effects) again_ = std::make_unique<Stage>(stage);
    run_ = make_run(std::move(script), stage);
}

std::unique_ptr<SceneRun> SceneView::make_run(SceneScript script, const Stage& stage) {
    return std::make_unique<SceneRun>(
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
    if (entity.kind == SceneEntityKind::Effect && look == kPlayerShipEngines) {
        // The name stands for the flames of the engine the player has mounted, whatever the effect table says of it
        // (freelancer.exe 0x00447d70).
        if (ship_)
            for (const EffectMount& flame : ship_->flames) add_glow(name, flame.effect, &flame.place);
    } else if (entity.kind == SceneEntityKind::Effect) {
        add_glow(name, look, nullptr);
    }
    // Hidden or not: the original draws it either way, s006x lands with a ship marked so (freelancer.exe 0x0044ed90).
    if (entity.kind == SceneEntityKind::Model && look == kPlayerShip && ship_) {
        ship_name_ = name;
        models_[name] = ship_->asset.get();
        return;
    }
    const auto found = known.find(look);
    if (entity.kind != SceneEntityKind::Model || entity.hidden || found == known.end()) return;
    std::unique_ptr<Asset>& asset = props_[look];
    if (!asset) asset = load_asset(install, found->second);
    models_[name] = asset.get();
}

void SceneView::add_glow(const std::string& name, const std::string& effect, const Mat4* nozzle) {
    Glow glow;
    glow.entity = name;
    glow.asset = effects_->find(effect);
    glow.nozzle = nozzle;
    glow.seed = static_cast<std::uint32_t>(glows_.size() + 1);  // the same effect twice must not move in step
    if (glow.asset) glows_.push_back(std::move(glow));
}

Mat4 SceneView::place_of(const Glow& glow) const {
    return glow.nozzle ? ship_place() * ship_->seat * *glow.nozzle : run_->world(glow.entity);
}

void SceneView::step_glow(Glow& glow) {
    SceneShine shine = run_->shine(glow.entity);
    if (glow.nozzle && !has_ship()) shine.on = false;  // the script burns the engines of a ship it does not show
    if (shine.on && !glow.system) {
        glow.system = std::make_unique<ParticleSystem>(glow.asset->file, *glow.asset->effect, glow.seed);
        glow.age = 0;
    }
    if (!glow.system) return;
    const double run_time = glow.asset->type.run_time;
    glow.system->set_emitting(shine.on && (run_time <= 0 || glow.age < run_time));
    glow.system->update(kTick, place_of(glow), shine.sparam);
    glow.age += kTick;
    if (!shine.on && glow.system->finished()) glow.system.reset();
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
    // The systems live on, so the smoke goes on where it was.
    if (again_ && run_->over() && run_->script().length > 0) run_ = make_run(run_->script(), *again_);
    // What was posed while the step was made saw a scene only half moved.
    for (auto& entry : puppets_) entry.second.posed = -1;
    for (Glow& glow : glows_) step_glow(glow);
}

void SceneView::leave_props() {
    puppets_.clear();
    glows_.clear();
    models_.erase(ship_name_);
    lit_.erase(ship_name_);
    ship_name_.clear();
}

size_t SceneView::particles() const {
    size_t count = 0;
    for (const Glow& glow : glows_)
        if (glow.system) count += glow.system->count();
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
        out = seat_of(name) * hardpoint.transform;
        return true;
    }
    return false;
}

LitBy SceneView::lit_by(const std::string& name) const {
    const SceneEntity* entity = run_->script().entity(name);
    return entity ? entity->lit : LitBy{};
}

void SceneView::add(Scene& scene) {
    for (auto& entry : puppets_) {
        pose(entry.second, entry.first);
        const Mat4 place = run_->world(entry.first);
        entry.second.puppet->draw(scene, place, run_->lighting(), lit_by(entry.first));
    }
    for (const auto& entry : models_) {
        const Mat4 place = run_->world(entry.first);
        const size_t first = scene.draws.size();
        if (entry.first == ship_name_)
            add_own_ship(scene, *ship_, place);
        else
            add_model(scene, entry.second->model, entry.second->materials, place);
        std::vector<LitDraw>& lit = lit_[entry.first];
        lit.resize(scene.draws.size() - first);
        const LitBy by = lit_by(entry.first);
        for (size_t i = first; i < scene.draws.size(); ++i) lit[i - first].light(scene.draws[i], run_->lighting(), by);
    }
    // Last: particles test the depth of what stands and leave none. The range of their effect type counts in flight
    // only: freelancer.exe starts them without it (0x00557360, not 0x004f86c0), footage shows the engine from 240 m,
    // not 75.
    for (const Glow& glow : glows_)
        if (glow.system) glow.system->draw(scene, glow.asset->sprites);
}

}  // namespace fl
