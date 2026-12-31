#include "game/space_effects.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/text.h"
#include "game/battle_view.h"

namespace fl {
namespace {

// Of the original: Constants.ini [EngineEquipConsts] MAX_DELTA_FX_THROTTLE, and MAX_ENGINE_FX_THROTTLE of its program.
constexpr float kThrottleChange = 0.25f;  // per second
constexpr float kFullThrottle = 0.9f;
constexpr float kReach = 3000;        // further away a flame is a pixel or two
constexpr float kGateGlows = 900;     // the rings start when the gate opens: our jump happens at its 225 m dock sphere
constexpr float kCompany = 600;       // ships this close after a jump came through with the player
constexpr int kWarmSteps = 600;       // a solar comes into view with its slow clouds already there
constexpr float kSolarReach = 20000;  // the furthest any [EffectType] of an attached effect goes
constexpr int kMostSteps = 120;       // longer than a trail lives
constexpr float kLeap = 1000;         // no ship flies this far in a tick
constexpr double kSplashSeconds = 4;
constexpr float kActivation = 750;  // a ring lights up for a ship this close: activation_start of [TradeLane]
constexpr double kRingSeconds = 2;  // and stays so for a while (assumed)

Mat4 place_of(const ShipState& ship) {
    return translation(ship.position) * ship.rotation;
}

// Within the distance of the [EffectType] of the effect, from the eye; one without a distance is always drawn.
bool seen_from(const EffectAsset& asset, const Mat4& at, Vec3 eye) {
    return asset.type.range <= 0 || length(transform_point(at, Vec3{}) - eye) < asset.type.range;
}

// Where a ring shines on that side of the lane, in its own space.
Mat4 lane_mouth(const Sector& sector, const Thing& ring, bool onwards) {
    const auto asset = sector.scenery.assets.find(ring.object.archetype);
    if (asset == sector.scenery.assets.end() || !asset->second) return {};
    for (const Hardpoint& point : asset->second->model.hardpoints)
        if (same_name(point.name, onwards ? "HpRightLane" : "HpLeftLane")) return point.transform;
    return {};
}

}  // namespace

void EngineGlow::step(const ShipState& ship, const FlightStats& stats) {
    const bool cruise = ship.cruise >= 0;
    float wanted = cruise ? 1 : std::max(0.0f, std::min(1.0f, ship.throttle));
    if (ship.drifting) wanted = 0;
    const float most = kThrottleChange * kTick;
    throttle_ += std::max(-most, std::min(most, wanted - throttle_));
    power_ = throttle_ * kFullThrottle;
    if (cruise && stats.cruise_charge > 0 && !ship.drifting)
        power_ += (1 - kFullThrottle) * std::min(1.0f, ship.cruise / stats.cruise_charge);
    power_ = std::min(1.0f, power_);
}

void SpaceEffects::set_player(const std::string& ship, std::vector<Mounted> equipment) {
    player_.arch = ship;
    player_.equipment = std::move(equipment);
    player_.fitted = false;
    player_.playing.clear();
}

void SpaceEffects::step_ship(Ship& ship, const ShipState& state, const FlightStats& stats, bool thruster) {
    // A jump, a mission that moves the ship: what trails behind must not stretch there.
    if (length(state.position - ship.state.position) > kLeap) {
        ship.restart();
    }
    ship.state = state;
    ship.thruster = thruster;
    ship.engine.step(state, stats);
    ++ship.unseen;
}

void SpaceEffects::ride(Ship& ship, bool player, const LaneRide* ride, const Space& space) {
    if (ride) {
        const auto& things = space.sector().things;
        for (const int ring : {ride->ring, ride->from})
            if (ring >= 0 &&
                length(things[static_cast<size_t>(ring)].object.position - ship.state.position) < kActivation)
                light(ring, ride->way == Way::Onwards);
    } else if (ship.riding && !player) {
        splashes_.push_back({{},
                             fittings() ? fittings()->lane().ship_exit : std::string(),
                             place_of(ship.state),
                             0,
                             time_ + kSplashSeconds});
    }
    ship.riding = ride != nullptr;
}

void SpaceEffects::arrive(const Space& space) {
    if (same_name(system_, space.sector().system)) return;
    system_ = space.sector().system;
    others_.clear();
    rings_.clear();
    splashes_.clear();
    solars_.clear();
    gate_ = {};
}

// The other ships that are seen; what the last tick knew of each goes on.
void SpaceEffects::follow_others(const Space& space, const Traffic& traffic) {
    std::map<int, Ship> flying;
    if (traffic.battle)
        for (const auto& entry : traffic.battle->fighters()) {
            const Fighter& fighter = entry.second;
            if (entry.first == traffic.player || !fighter.alive || fighter.cloaked() || fighter.spec.type == "solar")
                continue;
            const auto known = others_.find(entry.first);
            Ship ship;
            // A loaded or restarted mission counts its ships anew.
            if (known != others_.end() && known->second.arch == fighter.spec.arch) {
                ship = std::move(known->second);
            } else {
                ship.arch = fighter.spec.arch;
                ship.equipment = fighter.spec.fitted;
                ship.state = fighter.ship;
            }
            step_ship(ship, fighter.ship, fighter.spec.flight, fighter.helm.controls.thruster);
            const auto rider = traffic.riders.find(entry.first);
            ride(ship, false, rider == traffic.riders.end() ? nullptr : &rider->second, space);
            flying.emplace(entry.first, std::move(ship));
        }
    others_.swap(flying);
}

// The original plays it at every ship that arrives, the player's too (freelancer.exe 0x00504470).
void SpaceEffects::splash_arrivals(const Space& space) {
    splashes_.push_back({{}, jumps()->arrival, place_of(space.ship()), 0, time_ + kSplashSeconds, true});
    for (const auto& entry : others_)
        if (length(entry.second.state.position - space.ship().position) < kCompany)
            splashes_.push_back({{}, jumps()->arrival, place_of(entry.second.state), 0, time_ + kSplashSeconds});
}

void SpaceEffects::tick(const Space& space, const Traffic& traffic) {
    time_ += kTick;
    arrive(space);
    step_ship(player_, space.ship(), space.stats(), traffic.thruster);
    ride(player_, true, space.current_order() == Order::Lane ? &space.ride() : nullptr, space);
    approach(space);
    follow_others(space, traffic);
    if (arriving_ && jumps()) splash_arrivals(space);
    arriving_ = false;
    open_gate(space);
    for (Splash& splash : splashes_) {
        ++splash.unseen;
        if (splash.follows) splash.at = place_of(space.ship());
    }
    splashes_.erase(std::remove_if(splashes_.begin(), splashes_.end(),
                                   [this](const Splash& splash) { return splash.until < time_; }),
                    splashes_.end());
}

void SpaceEffects::light(int ring, bool onwards) {
    Ring& lit = rings_[ring];
    if (lit.onwards != onwards) lit.playing = {};
    lit.onwards = onwards;
    lit.until = time_ + kRingSeconds;
}

void SpaceEffects::approach(const Space& space) {
    const int target = space.target();
    if (space.current_order() != Order::Dock || target < 0) return;
    const Thing& thing = space.sector().things[static_cast<size_t>(target)];
    LaneRide ride;
    if (same_name(thing.type, "TRADELANE_RING") &&
        length(thing.object.position - space.ship().position) < kActivation &&
        board_lane(space.sector(), target, space.ship(), ride))
        light(target, ride.way == Way::Onwards);
}

const EffectFittings* SpaceEffects::fittings() {
    if (tried_) return fittings_.get();
    tried_ = true;
    try {
        fittings_ = std::make_unique<EffectFittings>(install_);
    } catch (const std::exception& error) {
        std::printf("effects of the ships: %s\n", error.what());
    }
    return fittings_.get();
}

std::vector<EffectMount> SpaceEffects::flames(const std::string& ship, const std::vector<Mounted>& equipment) {
    std::vector<EffectMount> found;
    if (!fittings()) return found;
    try {
        for (EffectMount& mount : fittings()->of(ship, equipment))
            if (mount.drive == EffectDrive::Flame) found.push_back(std::move(mount));
    } catch (const std::exception& error) {
        std::printf("flames of %s: %s\n", ship.c_str(), error.what());
    }
    return found;
}

SpaceEffects::Playing SpaceEffects::start(const std::string& effect, const Mat4& place, EffectDrive drive) {
    Playing playing;
    playing.asset = library_->find(effect);
    playing.place = place;
    playing.drive = drive;
    if (playing.asset)
        playing.system = std::make_unique<ParticleSystem>(playing.asset->file, *playing.asset->effect, seed_++);
    return playing;
}

void SpaceEffects::fit(Ship& ship) {
    if (ship.fitted) return;
    ship.fitted = true;
    if (!fittings()) return;
    try {
        for (const EffectMount& mount : fittings()->of(ship.arch, ship.equipment)) {
            if (mount.drive == (&ship == &player_ ? EffectDrive::Trail : EffectDrive::PlayerTrail)) continue;
            Playing playing = start(mount.effect, mount.place, mount.drive);
            if (playing.system) ship.playing.push_back(std::move(playing));
        }
    } catch (const std::exception& error) {
        std::printf("effects of %s: %s\n", ship.arch.c_str(), error.what());
    }
}

void SpaceEffects::travel(Ship& ship) {
    if (!ship.riding) ship.travel = {};
    if (ship.riding && !ship.travel.system && fittings())
        ship.travel = start(&ship == &player_ ? fittings()->lane().player_travel : fittings()->lane().ship_travel,
                            Mat4{}, EffectDrive::Steady);
}

void SpaceEffects::draw_ship(Scene& scene, Ship& ship, Vec3 eye, bool inside) {
    if (ship.unseen > kMostSteps) {  // too long ago: a trail would stretch from there
        ship.restart();
    }
    fit(ship);
    travel(ship);
    const int steps = std::min(ship.unseen, kMostSteps);
    ship.unseen = 0;
    const auto run = [&](Playing& playing) {
        float power = 1;
        if (playing.drive == EffectDrive::Throttle) power = ship.engine.throttle();
        if (playing.drive == EffectDrive::Flame || playing.drive == EffectDrive::Trail ||
            playing.drive == EffectDrive::PlayerTrail)
            power = ship.engine.power();
        playing.system->set_emitting(playing.drive != EffectDrive::Thruster || ship.thruster);
        // The ticks nobody saw are made up for along the straight way the ship came.
        for (int left = steps - 1; left >= 0; --left) {
            ShipState then = ship.state;
            then.position = then.position - then.velocity * (static_cast<float>(left) * kTick);
            playing.system->update(kTick, place_of(then) * playing.place, power);
        }
    };
    for (Playing& playing : ship.playing) run(playing);
    const auto show = [&](const Playing& playing) {
        if (seen_from(*playing.asset, place_of(ship.state) * playing.place, eye))
            playing.system->draw(scene, playing.asset->sprites);
    };
    if (!inside)
        for (const Playing& playing : ship.playing) show(playing);
    if (!ship.travel.system) return;
    run(ship.travel);
    show(ship.travel);
}

// The lit ring glows at the mouth of the lane in use, HpRightLane or HpLeftLane of its model.
void SpaceEffects::draw_rings(Scene& scene, const Space& space, Vec3 eye) {
    for (auto entry = rings_.begin(); entry != rings_.end();) {
        Ring& ring = entry->second;
        const Thing& thing = space.sector().things[static_cast<size_t>(entry->first)];
        const int steps = std::min(static_cast<int>(std::lround((time_ - ring.drawn) / kTick)), kMostSteps);
        ring.drawn = time_;
        const bool lit = ring.until > time_;
        if (!ring.playing.system && lit && fittings())
            ring.playing = start(fittings()->lane().ring_active, lane_mouth(space.sector(), thing, ring.onwards),
                                 EffectDrive::Steady);
        if (!ring.playing.system || (!lit && ring.playing.system->finished())) {
            entry = lit ? std::next(entry) : rings_.erase(entry);
            continue;
        }
        ring.playing.system->set_emitting(lit);
        for (int step = 0; step < steps; ++step)
            ring.playing.system->update(kTick, thing.world * ring.playing.place, 1);
        if (seen_from(*ring.playing.asset, thing.world * ring.playing.place, eye))
            ring.playing.system->draw(scene, ring.playing.asset->sprites);
        ++entry;
    }
}

void SpaceEffects::draw_splashes(Scene& scene, Vec3 eye) {
    for (Splash& splash : splashes_) {
        if (!splash.playing.system) splash.playing = start(splash.effect, splash.at, EffectDrive::Steady);
        if (!splash.playing.system) continue;
        for (; splash.unseen > 0; --splash.unseen) splash.playing.system->update(kTick, splash.at, 1);
        if (seen_from(*splash.playing.asset, splash.at, eye))
            splash.playing.system->draw(scene, splash.playing.asset->sprites);
    }
}

SpaceEffects::Solar SpaceEffects::start_solar(const Body& body) {
    Solar solar{time_ - kWarmSteps * kTick, {}};
    for (const EffectMount& mount : fittings()->of_solar(body.asset->model, body.loadout)) {
        Playing playing = start(mount.effect, mount.place, mount.drive);
        if (playing.system) solar.playing.push_back(std::move(playing));
    }
    return solar;
}

// What an [AttachedFX] of a solar keeps around it runs all the time: smoke, gas, the funnel of a jump hole. Only what
// is near enough to be drawn is played, and it starts as if it had been running. ponytail: at the resting pose of the
// model, what sits on a turning part stands still.
void SpaceEffects::draw_solars(Scene& scene, const Space& space, Vec3 eye) {
    const std::vector<Body>& bodies = space.sector().scenery.bodies;
    for (size_t i = 0; i < bodies.size(); ++i) {
        const Body& body = bodies[i];
        if (body.loadout.empty() || !fittings()) continue;
        const float away = length(transform_point(body.world, {}) - eye);
        auto known = solars_.find(i);
        if (known == solars_.end()) {
            if (away > kSolarReach) continue;
            known = solars_.emplace(i, start_solar(body)).first;
        }
        Solar& solar = known->second;
        const int steps = std::min(static_cast<int>(std::lround((time_ - solar.drawn) / kTick)), kWarmSteps);
        solar.drawn = time_;
        for (const Playing& playing : solar.playing) {
            const Mat4 at = body.world * playing.place;
            // As far as its [EffectType] says, from where it is: the smoke of a station only from close by.
            const float range = playing.asset->type.range;
            if (length(transform_point(at, Vec3{}) - eye) > (range > 0 ? range : kReach)) continue;
            for (int step = 0; step < steps; ++step) playing.system->update(kTick, at, 1);
            playing.system->draw(scene, playing.asset->sprites);
        }
    }
}

const JumpData* SpaceEffects::jumps() {
    if (jumps_tried_) return jumps_.get();
    jumps_tried_ = true;
    try {
        jumps_ = std::make_unique<JumpData>(load_jump_data(install_));
    } catch (const std::exception& error) {
        std::printf("effects of a jump: %s\n", error.what());
    }
    return jumps_.get();
}

// The glow rings of a [JumpGateEffect] appear at the gate as the player comes in to jump.
// Assumption: their times count from then, the original's start of the sequence has not been read.
void SpaceEffects::open_gate(const Space& space) {
    const int target = space.target();
    if (space.current_order() != Order::Dock || target < 0 || target == gate_.thing) return;
    const Thing& thing = space.sector().things[static_cast<size_t>(target)];
    if (thing.object.jump_effect.empty() || length(thing.object.position - space.ship().position) > kGateGlows) return;
    gate_ = {target, time_, time_, {}};
}

void SpaceEffects::draw_gate(Scene& scene, const Space& space, Vec3 eye) {
    if (gate_.thing < 0 || !jumps()) return;
    const Thing& thing = space.sector().things[static_cast<size_t>(gate_.thing)];
    const auto effect = jumps()->effects.find(thing.object.jump_effect);
    const auto asset = space.sector().scenery.assets.find(thing.object.archetype);
    if (effect == jumps()->effects.end() || asset == space.sector().scenery.assets.end()) return;
    const std::vector<GateGlow>& glows = effect->second.glows;
    gate_.glows.resize(glows.size());
    const int steps = std::min(static_cast<int>(std::lround((time_ - gate_.drawn) / kTick)), kMostSteps);
    gate_.drawn = time_;
    for (size_t i = 0; i < glows.size(); ++i) {
        if (time_ - gate_.since < glows[i].at) continue;
        Playing& playing = gate_.glows[i];
        if (!playing.system) {
            for (const Hardpoint& point : asset->second->model.hardpoints)
                if (same_name(point.name, glows[i].hardpoint))
                    playing = start(glows[i].effect, point.transform, EffectDrive::Steady);
            if (!playing.system) continue;
        }
        for (int step = 0; step < steps; ++step) playing.system->update(kTick, thing.world * playing.place, 1);
        if (seen_from(*playing.asset, thing.world * playing.place, eye))
            playing.system->draw(scene, playing.asset->sprites);
    }
}

void SpaceEffects::draw_passage(Scene& scene, const std::string& effect, const Mat4& hull, double time) {
    if (!passage_.system || time < passage_drawn_) {
        passage_ = start(effect, Mat4{}, EffectDrive::Steady);
        passage_drawn_ = 0;
    }
    if (!passage_.system) return;
    const int steps = std::min(static_cast<int>(std::lround((time - passage_drawn_) / kTick)), kMostSteps);
    passage_drawn_ = time;
    for (int step = 0; step < steps; ++step) passage_.system->update(kTick, hull, 1);
    passage_.system->draw(scene, passage_.asset->sprites);
}

void SpaceEffects::draw(Scene& scene, const Space& space, bool inside) {
    arrive(space);
    const size_t first = scene.draws.size();
    const Vec3 eye = transform_point(inverse_rigid(scene.view), {});
    draw_ship(scene, player_, eye, inside);
    for (auto& entry : others_) {
        Ship& ship = entry.second;
        if (length(ship.state.position - eye) > kReach) {
            ship.restart();
            continue;
        }
        draw_ship(scene, ship, eye);
    }
    draw_solars(scene, space, eye);
    draw_rings(scene, space, eye);
    draw_splashes(scene, eye);
    draw_gate(scene, space, eye);
    behind_cockpit(scene, first);
}

size_t SpaceEffects::particles() const {
    size_t count = 0;
    const auto add = [&count](const Playing& playing) { count += playing.system ? playing.system->count() : 0; };
    const auto add_ship = [&add](const Ship& ship) {
        for (const Playing& playing : ship.playing) add(playing);
        add(ship.travel);
    };
    add_ship(player_);
    for (const auto& entry : others_) add_ship(entry.second);
    for (const auto& entry : rings_) add(entry.second.playing);
    for (const auto& entry : solars_)
        for (const Playing& playing : entry.second.playing) add(playing);
    for (const Splash& splash : splashes_) add(splash.playing);
    for (const Playing& playing : gate_.glows) add(playing);
    return count;
}

}  // namespace fl
