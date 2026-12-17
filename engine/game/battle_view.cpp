#include "game/battle_view.h"

#include <algorithm>
#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "data/ships.h"
#include "game/beam.h"
#include "render/model_scene.h"

namespace fl {
namespace {

constexpr size_t kBursts = 48;  // at once; the oldest goes first
constexpr double kFlashSeconds = 0.2, kHitSeconds = 1.5, kExplosionSeconds = 4;
constexpr float kBoltLength = 14, kBoltWidth = 0.35f;

// At `place`, looking along `direction` (the nose of models and effects is -Z).
Mat4 looking(Vec3 place, Vec3 direction) {
    return translation(place) * heading(direction);
}

}  // namespace

EffectAsset* BattleView::effect(const std::string& name) {
    if (name.empty()) return nullptr;
    const std::string key = lower(name);
    const auto found = effects_.find(key);
    if (found != effects_.end()) return found->second.get();
    std::unique_ptr<EffectAsset>& asset = effects_[key];
    try {
        if (!catalogue_) catalogue_ = std::make_unique<EffectCatalogue>(load_effect_catalogue(install_));
        asset = load_effect(*catalogue_, key);
    } catch (const std::exception& error) {
        std::printf("effect %s: %s\n", key.c_str(), error.what());
    }
    return asset.get();
}

const Asset* BattleView::model(const std::string& arch) {
    const auto found = models_.find(arch);
    if (found != models_.end()) return found->second.get();
    std::unique_ptr<Asset>& asset = models_[arch];
    try {
        asset = load_ship_asset(find_ship(install_, arch));
    } catch (const std::exception& error) {
        std::printf("ship %s: %s\n", arch.c_str(), error.what());
    }
    return asset.get();
}

BattleView::Playing BattleView::start(const std::string& name, const Mat4& at) {
    Playing playing;
    playing.asset = effect(name);
    playing.at = at;
    if (playing.asset)
        playing.system = std::make_unique<ParticleSystem>(playing.asset->file, *playing.asset->effect, seed_++);
    return playing;
}

void BattleView::burst(const Battle& battle, const BattleEvent& event) {
    const Fighter* ship = battle.find(event.ship);
    const Mat4 turn = ship ? ship->ship.rotation : Mat4{};
    Playing playing = start(event.effect, translation(event.position) * turn);
    if (!playing.system) return;
    playing.left = event.type == BattleEvent::Type::Hit ? kHitSeconds : kExplosionSeconds;
    if (event.type == BattleEvent::Type::Fired && ship) {
        playing.left = kFlashSeconds;
        playing.ship = event.ship;
        playing.local = unturn_direction(turn, event.position - ship->ship.position);
    }
    if (bursts_.size() >= kBursts) bursts_.erase(bursts_.begin());
    bursts_.push_back(std::move(playing));
}

void BattleView::age_bursts(const Battle& battle) {
    for (Playing& playing : bursts_) {
        if (const Fighter* ship = battle.find(playing.ship))
            playing.at = translation(ship->ship.position + transform_direction(ship->ship.rotation, playing.local)) *
                         ship->ship.rotation;
        playing.system->update(kTick, playing.at, 1);
        playing.left -= kTick;
    }
    bursts_.erase(
        std::remove_if(bursts_.begin(), bursts_.end(),
                       [](const Playing& playing) { return playing.left <= 0 || playing.system->finished(); }),
        bursts_.end());
}

void BattleView::update(const Battle& battle, const std::vector<BattleEvent>& events) {
    for (const BattleEvent& event : events) burst(battle, event);
    // The effects of the shots follow them and end with them.
    std::map<int, Playing> flying;
    for (const Shot& shot : battle.shots()) {
        const Mat4 at = looking(shot.position, shot.velocity);
        const auto known = shots_.find(shot.id);
        Playing playing = known != shots_.end() ? std::move(known->second) : start(shot.projectile_effect, at);
        playing.at = at;
        if (playing.system) playing.system->update(kTick, at, 1);
        flying.emplace(shot.id, std::move(playing));
    }
    shots_.swap(flying);
    age_bursts(battle);
}

const BeamStyle* BattleView::beam(const std::string& effect) {
    if (effect.empty()) return nullptr;
    try {
        if (!catalogue_) catalogue_ = std::make_unique<EffectCatalogue>(load_effect_catalogue(install_));
    } catch (const std::exception& error) {
        std::printf("effects: %s\n", error.what());
        return nullptr;
    }
    return catalogue_->beam(effect);
}

// The streak of a shot whose [Effect] names a beam: ribbons of beam_effects.ini, added to the picture.
void BattleView::add_beam(Scene& scene, const Shot& shot, const BeamStyle& style) {
    const Vec3 eye = transform_point(inverse_rigid(scene.view), {});
    bolts_.push_back(beam_vertices(style, shot.position, shot.velocity, eye));
    std::vector<Vertex>& strip = bolts_.back();
    Draw draw;
    draw.vertices = strip.data();
    draw.vertex_count = strip.size();
    draw.indices = beam_indices();
    draw.index_count = strip.size() / 4 * 6;
    draw.two_sided = draw.backdrop = true;
    draw.blend = Blend::Add;
    scene.draws.push_back(draw);
}

// For projectiles with neither particles nor a known beam: a plain streak of our own, two crossed strips.
void BattleView::add_bolt(Scene& scene, const Shot& shot) {
    static constexpr std::uint16_t kIndices[] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    const Mat4 at = looking(shot.position, shot.velocity);
    const Vec3 along = normalize(shot.velocity) * kBoltLength;
    bolts_.emplace_back();
    std::vector<Vertex>& strip = bolts_.back();
    for (const Vec3 across : {Vec3{kBoltWidth, 0, 0}, Vec3{0, kBoltWidth, 0}}) {
        const Vec3 side = transform_direction(at, across);
        for (const Vec3 corner :
             {shot.position - side, shot.position + side, shot.position + side - along, shot.position - side - along})
            strip.push_back({corner, {0, 1, 0}, 0xFFFFD080u, 0, 0});
    }
    Draw draw;
    draw.vertices = strip.data();
    draw.vertex_count = strip.size();
    draw.indices = kIndices;
    draw.index_count = sizeof(kIndices) / sizeof(kIndices[0]);
    draw.two_sided = true;
    draw.prelit = true;
    scene.draws.push_back(draw);
}

void BattleView::draw(Scene& scene, const Battle& battle, int own) {
    const size_t before = scene.draws.size();
    for (const auto& entry : battle.fighters()) {
        const Fighter& ship = entry.second;
        if (entry.first == own || !ship.alive) continue;
        if (const Asset* asset = model(ship.spec.arch))
            add_model(scene, asset->model, asset->materials, translation(ship.ship.position) * ship.ship.rotation);
    }
    bolts_.clear();
    bolts_.reserve(battle.shots().size());
    for (const Shot& shot : battle.shots()) {
        const auto playing = shots_.find(shot.id);
        const BeamStyle* style = beam(shot.projectile_effect);
        if (style)
            add_beam(scene, shot, *style);
        else if (playing == shots_.end() || !playing->second.system)
            add_bolt(scene, shot);
    }
    // Particles last: they test the depth of what is solid and leave none.
    for (auto& entry : shots_)
        if (entry.second.system) entry.second.system->draw(scene, entry.second.asset->sprites);
    for (const Playing& playing : bursts_) playing.system->draw(scene, playing.asset->sprites);
    // What lies in front of the world (the cockpit) stays behind all of it in the list.
    const auto middle = scene.draws.begin() + static_cast<std::ptrdiff_t>(before);
    const auto front = std::find_if(scene.draws.begin(), middle, [](const Draw& draw) { return draw.front; });
    std::rotate(front, middle, scene.draws.end());
}

void BattleView::clear() {
    shots_.clear();
    bursts_.clear();
    bolts_.clear();
}

}  // namespace fl
