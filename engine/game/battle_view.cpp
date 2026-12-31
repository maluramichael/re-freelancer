#include "game/battle_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "assets/model.h"
#include "assets/utf.h"
#include "core/files.h"
#include "core/text.h"
#include "data/ships.h"
#include "game/beam.h"
#include "render/model_scene.h"
#include "render/world_light.h"

namespace fl {
namespace {

constexpr size_t kBursts = 48;  // at once; the oldest goes first
constexpr size_t kBlazes = 160;
constexpr double kFlashSeconds = 0.2, kHitSeconds = 1.5, kExplosionSeconds = 4;
constexpr float kBoltLength = 14, kBoltWidth = 0.35f;
constexpr float kTetherWidth = 0.25f;
constexpr std::uint32_t kTetherColor = 0xFF7070FFu;  // the tractor's own colour is in the INI: 178, 178, 255

// At `place`, looking along `direction` (the nose of models and effects is -Z).
Mat4 looking(Vec3 place, Vec3 direction) {
    return translation(place) * heading(direction);
}

void light(Scene& scene, size_t first, const Sector* sector, const LitPlace& place) {
    if (sector && scene.draws.size() != first)
        scene.light_from(first, lighting_at(sector->scenery.lights, sector->fields.nebulae, place));
}

}  // namespace

void behind_cockpit(Scene& scene, size_t first) {
    const auto middle = scene.draws.begin() + static_cast<std::ptrdiff_t>(first);
    const auto front = std::find_if(scene.draws.begin(), middle, [](const Draw& draw) { return draw.front; });
    std::rotate(front, middle, scene.draws.end());
}

// Within the distance of its [EffectType]: from further away it is not drawn.
bool BattleView::near_enough(const Playing& playing, Vec3 eye) {
    const float range = playing.asset ? playing.asset->type.range : 0;
    return range <= 0 || length(transform_point(playing.at, {}) - eye) < range;
}

BattleView::Heard BattleView::hearing(const std::string& effect) {
    const EffectAsset* asset = library_->find(effect);
    return asset ? Heard{asset->sound, asset->type.range} : Heard{};
}

const Asset* BattleView::model(const std::string& arch, bool solar) {
    const auto found = models_.find(arch);
    if (found != models_.end()) return found->second.get();
    std::unique_ptr<Asset>& asset = models_[arch];
    try {
        if (solar) {
            if (solars_.empty()) solars_ = load_archetypes(install_);
            const auto known = solars_.find(lower(arch));
            if (known == solars_.end()) throw std::runtime_error("unknown solar");
            asset = load_asset(install_, known->second);
        } else {
            asset = load_ship_asset(find_ship(install_, arch));
        }
    } catch (const std::exception& error) {
        std::printf("ship %s: %s\n", arch.c_str(), error.what());
    }
    return asset.get();
}

BattleView::Playing BattleView::start(const std::string& name, const Mat4& at) {
    Playing playing;
    playing.asset = library_->find(name);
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
    // As long and as far as the [EffectType] of the effect says; an effect that names no time ends by itself.
    const EffectType& type = playing.asset->type;
    playing.left = type.run_time > 0                        ? type.run_time
                   : event.type == BattleEvent::Type::Hit   ? kHitSeconds
                   : event.type == BattleEvent::Type::Fired ? kFlashSeconds
                                                            : kExplosionSeconds;
    if (event.type == BattleEvent::Type::Fired && ship) {
        playing.ship = event.ship;
        playing.local = translation(unturn_direction(turn, event.position - ship->ship.position));
    }
    // As in the original: around a ship that appears it flies on by itself, on one that vanishes it is fixed.
    if (event.type == BattleEvent::Type::Appearing && ship) playing.velocity = ship->ship.velocity;
    if (event.type == BattleEvent::Type::Vanishing) playing.ship = event.ship;
    if (bursts_.size() >= kBursts) bursts_.erase(bursts_.begin());
    bursts_.push_back(std::move(playing));
}

void BattleView::blaze(const Fighter& ship, int id, const FuseEffect& effect) {
    const Asset* asset = model(ship.spec.arch, ship.spec.type == "solar");
    Mat4 local = effect.offset;
    if (asset)
        for (const Hardpoint& point : asset->model.hardpoints)
            if (same_name(point.name, effect.hardpoint)) {
                local = point.transform * effect.offset;
                break;
            }
    const Mat4 at = translation(ship.ship.position) * ship.ship.rotation * local;
    lit_.push_back({effect.effect, transform_point(at, {})});
    Playing playing = start(effect.effect, at);
    if (!playing.system) return;  // only a sound
    playing.left = playing.asset->type.run_time > 0 ? playing.asset->type.run_time : kExplosionSeconds;
    playing.local = local;
    if (effect.attached) playing.ship = id;
    if (blazes_.size() >= kBlazes) blazes_.erase(blazes_.begin());
    blazes_.push_back(std::move(playing));
}

// What the fuses reach in this tick. A fuse ends with its ship.
void BattleView::feed_fires(const Battle& battle) {
    lit_.clear();
    std::vector<Fire> burning;
    for (Fire& fire : fires_) {
        const Fighter* ship = battle.find(fire.ship);
        if (!ship || !ship->alive) continue;
        const Fuse& fuse = fire.fuse;
        for (; fire.effect < fuse.effects.size() && fuse.effects[fire.effect].at <= fire.time; ++fire.effect)
            blaze(*ship, fire.ship, fuse.effects[fire.effect]);
        for (; fire.piece < fuse.breaks.size() && fuse.breaks[fire.piece].at <= fire.time; ++fire.piece)
            broken_[fire.ship].insert(fuse.breaks[fire.piece].part);
        fire.time += kTick;
        if (fire.effect < fuse.effects.size() || fire.piece < fuse.breaks.size()) burning.push_back(std::move(fire));
    }
    fires_.swap(burning);
}

void BattleView::age(std::vector<Playing>& bursts, const Battle& battle) {
    for (Playing& playing : bursts) {
        if (const Fighter* ship = battle.find(playing.ship))
            playing.at = translation(ship->ship.position) * ship->ship.rotation * playing.local;
        else
            playing.at = translation(playing.velocity * kTick) * playing.at;
        playing.system->update(kTick, playing.at, 1);
        playing.left -= kTick;
    }
    bursts.erase(std::remove_if(bursts.begin(), bursts.end(),
                                [](const Playing& playing) { return playing.left <= 0 || playing.system->finished(); }),
                 bursts.end());
}

void BattleView::tick() {
    clock_ += kTick;
    guns_.tick(kTick);
}

// What the equipment of a ship keeps moving, such as the arms of the mining ships.
ModelPose BattleView::pose_of(const Fighter& ship, const Model& model) {
    ModelPose pose;
    if (model.motions.empty()) return pose;
    if (!lasting_read_) lasting_ = load_lasting_motions(install_);
    lasting_read_ = true;
    for (const Mounted& piece : ship.spec.fitted) {
        const auto name = lasting_.find(piece.item);
        if (name == lasting_.end()) continue;
        const auto motion = model.motions.find(name->second);
        if (motion != model.motions.end() && motion->second.length > 0)
            pose.motions.push_back({&motion->second, std::fmod(clock_, motion->second.length)});
    }
    return pose;
}

void BattleView::update(const Battle& battle, const std::vector<BattleEvent>& events) {
    for (const BattleEvent& event : events) {
        burst(battle, event);
        if (event.type == BattleEvent::Type::Fired) guns_.fired(event.ship, event.weapon);
    }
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
    feed_fires(battle);
    age(bursts_, battle);
    age(blazes_, battle);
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

void BattleView::add_ship(Scene& scene, int id, const Fighter& ship, const Sector* sector) {
    const Asset* asset = model(ship.spec.arch, ship.spec.type == "solar");
    if (!asset) return;
    const size_t first = scene.draws.size();
    const Mat4 hull = translation(ship.ship.position) * ship.ship.rotation;
    ModelPose pose = pose_of(ship, asset->model);
    const auto broken = broken_.find(id);
    if (broken != broken_.end()) pose.broken = broken->second;
    add_model(scene, asset->model, asset->materials, {hull, pose});
    const Vec3& aim = ship.helm.trigger.aim;  // the middle of the system: it aims at nothing
    guns_.add(scene, {id, ship.spec, hull, length(aim) > 0 ? &aim : nullptr});
    light(scene, first, sector, {ship.ship.position, ship.spec.radius});
    for (size_t i = first; i < scene.draws.size(); ++i) scene.draws[i].opacity = 1 - ship.cloak;
}

// A beam where the effect has one, else a bolt where it plays no particles.
void BattleView::add_shots(Scene& scene, const Battle& battle) {
    bolts_.clear();
    bolts_.reserve(battle.shots().size());
    for (const Shot& shot : battle.shots()) {
        const auto playing = shots_.find(shot.id);
        const BeamStyle* style = library_->beam(shot.projectile_effect);
        if (style)
            add_beam(scene, shot, *style);
        else if (playing == shots_.end() || !playing->second.system)
            add_bolt(scene, shot);
    }
}

void BattleView::add_particles(Scene& scene) {
    const Vec3 eye = transform_point(inverse_rigid(scene.view), {});
    for (auto& entry : shots_)
        if (entry.second.system && near_enough(entry.second, eye))
            entry.second.system->draw(scene, entry.second.asset->sprites);
    for (const std::vector<Playing>* list : {&bursts_, &blazes_})
        for (const Playing& playing : *list)
            if (near_enough(playing, eye)) playing.system->draw(scene, playing.asset->sprites);
}

void BattleView::draw(Scene& scene, const Battle& battle, int own, const Sector* sector) {
    const size_t before = scene.draws.size();
    // The half cloaked last: what lies behind them shines through.
    for (const bool faded : {false, true})
        for (const auto& entry : battle.fighters()) {
            const Fighter& ship = entry.second;
            if (entry.first != own && ship.alive && !ship.cloaked() && (ship.cloak > 0) == faded)
                add_ship(scene, entry.first, ship, sector);
        }
    add_shots(scene, battle);
    add_loot(scene, battle, own, sector);
    // Particles last: they test the depth of what is solid and leave none.
    add_particles(scene);
    behind_cockpit(scene, before);
}

const Asset* BattleView::crate_model(const LootCrate& crate) {
    if (crate.model.empty()) return nullptr;
    const auto found = crates_.find(crate.model);
    if (found != crates_.end()) return found->second.get();
    std::unique_ptr<Asset>& asset = crates_[crate.model];
    try {
        const Utf utf = Utf::parse(read_file(crate.model));
        asset = std::make_unique<Asset>();
        asset->model = load_model(utf);
        set_lod_ranges(asset->model, {{"", crate.lod_ranges}});
        asset->materials.add(utf);
        if (!crate.material.empty()) asset->materials.add(Utf::parse(read_file(crate.material)));
    } catch (const std::exception& error) {
        std::printf("crate %s: %s\n", crate.model.c_str(), error.what());
        asset.reset();
    }
    return asset.get();
}

// The crates as models, and a plain ribbon from the ship to each one the tractor holds.
void BattleView::add_loot(Scene& scene, const Battle& battle, int own, const Sector* sector) {
    if (!loot_ || !loot_table_) return;
    const Fighter* ship = battle.find(own);
    const Vec3 eye = transform_point(inverse_rigid(scene.view), {});
    for (const Crate& crate : loot_->crates()) {
        const LootCrate* look = loot_table_->crate_of(crate.item);
        const Asset* asset = look ? crate_model(*look) : nullptr;
        if (asset) {
            const size_t first = scene.draws.size();
            add_model(scene, asset->model, asset->materials, translation(crate.position));
            light(scene, first, sector, {crate.position});
        }
        if (!crate.pulled || !ship) continue;
        const Vec3 way = ship->ship.position - crate.position;
        const Vec3 side = normalize(cross(way, crate.position - eye)) * kTetherWidth;
        bolts_.emplace_back(std::vector<Vertex>{{crate.position - side, {0, 1, 0}, kTetherColor, 0, 0},
                                                {crate.position + side, {0, 1, 0}, kTetherColor, 0, 0},
                                                {ship->ship.position + side, {0, 1, 0}, 0x00000000u, 0, 0},
                                                {ship->ship.position - side, {0, 1, 0}, 0x00000000u, 0, 0}});
        static constexpr std::uint16_t kQuad[] = {0, 1, 2, 0, 2, 3};
        Draw draw;
        draw.vertices = bolts_.back().data();
        draw.vertex_count = 4;
        draw.indices = kQuad;
        draw.index_count = 6;
        draw.two_sided = draw.backdrop = true;
        draw.blend = Blend::Add;
        scene.draws.push_back(draw);
    }
}

void BattleView::clear() {
    shots_.clear();
    bursts_.clear();
    blazes_.clear();
    fires_.clear();
    broken_.clear();
    lit_.clear();
    bolts_.clear();
    guns_.clear();
}

}  // namespace fl
