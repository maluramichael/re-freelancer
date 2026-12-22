#include "game/space_effects.h"

#include <algorithm>
#include <cstdio>

#include "core/text.h"
#include "game/battle_view.h"

namespace fl {
namespace {

// Of the original: Constants.ini [EngineEquipConsts] MAX_DELTA_FX_THROTTLE, and MAX_ENGINE_FX_THROTTLE of its program.
constexpr float kThrottleChange = 0.25f;  // per second
constexpr float kFullThrottle = 0.9f;
constexpr float kReach = 3000;  // further away a flame is a pixel or two
constexpr float kRingReach = 8000;
constexpr int kMostSteps = 120;  // longer than a trail lives
constexpr float kLeap = 1000;    // no ship flies this far in a tick
constexpr double kSplashSeconds = 4;
constexpr float kActivation = 750;  // a ring lights up for a ship this close: activation_start of [TradeLane]
constexpr double kRingSeconds = 2;  // and stays so for a while (assumed)

Mat4 place_of(const ShipState& ship) {
    return translation(ship.position) * ship.rotation;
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
        ship.playing.clear();
        ship.fitted = false;
        ship.travel = {};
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
        splashes_.push_back({{}, place_of(ship.state), 0, time_ + kSplashSeconds});
    }
    ship.riding = ride != nullptr;
}

void SpaceEffects::arrive(const Space& space) {
    if (same_name(system_, space.sector().system)) return;
    system_ = space.sector().system;
    others_.clear();
    rings_.clear();
    splashes_.clear();
}

void SpaceEffects::tick(const Space& space, const Traffic& traffic) {
    time_ += kTick;
    arrive(space);
    step_ship(player_, space.ship(), space.stats(), traffic.thruster);
    ride(player_, true, space.current_order() == Order::Lane ? &space.ride() : nullptr, space);
    approach(space);
    std::map<int, Ship> flying;
    if (traffic.battle)
        for (const auto& entry : traffic.battle->fighters()) {
            const Fighter& fighter = entry.second;
            if (entry.first == traffic.player || !fighter.alive || fighter.cloaked || fighter.spec.type == "solar")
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
    for (Splash& splash : splashes_) ++splash.unseen;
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

SpaceEffects::Playing SpaceEffects::start(const std::string& effect, const Mat4& place, EffectDrive drive) {
    Playing playing;
    playing.asset = library_->find(effect);
    playing.place = place;
    playing.drive = drive;
    if (playing.asset)
        playing.system = std::make_unique<ParticleSystem>(playing.asset->file, *playing.asset->effect, seed_++);
    return playing;
}

void SpaceEffects::fit(Ship& ship, bool player) {
    if (ship.fitted) return;
    ship.fitted = true;
    if (!fittings()) return;
    try {
        for (const EffectMount& mount : fittings()->of(ship.arch, ship.equipment)) {
            if (mount.drive == (player ? EffectDrive::Trail : EffectDrive::PlayerTrail)) continue;
            Playing playing = start(mount.effect, mount.place, mount.drive);
            if (playing.system) ship.playing.push_back(std::move(playing));
        }
    } catch (const std::exception& error) {
        std::printf("effects of %s: %s\n", ship.arch.c_str(), error.what());
    }
}

void SpaceEffects::draw_ship(Scene& scene, Ship& ship) {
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
        playing.system->draw(scene, playing.asset->sprites);
    };
    for (Playing& playing : ship.playing) run(playing);
    if (ship.travel.system) run(ship.travel);
}

// The lit ring glows at the mouth of the lane in use, HpRightLane or HpLeftLane of its model.
void SpaceEffects::draw_rings(Scene& scene, const Space& space, Vec3 eye) {
    for (auto entry = rings_.begin(); entry != rings_.end();) {
        Ring& ring = entry->second;
        const Thing& thing = space.sector().things[static_cast<size_t>(entry->first)];
        const int steps = std::min(static_cast<int>((time_ - ring.drawn) / kTick + 0.5), kMostSteps);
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
        if (length(thing.object.position - eye) < kRingReach)
            ring.playing.system->draw(scene, ring.playing.asset->sprites);
        ++entry;
    }
}

void SpaceEffects::draw_splashes(Scene& scene) {
    for (Splash& splash : splashes_) {
        if (!splash.playing.system && fittings())
            splash.playing = start(fittings()->lane().ship_exit, splash.at, EffectDrive::Steady);
        if (!splash.playing.system) continue;
        for (; splash.unseen > 0; --splash.unseen) splash.playing.system->update(kTick, splash.at, 1);
        splash.playing.system->draw(scene, splash.playing.asset->sprites);
    }
}

void SpaceEffects::draw(Scene& scene, const Space& space, bool inside) {
    arrive(space);
    const size_t first = scene.draws.size();
    const Vec3 eye = transform_point(inverse_rigid(scene.view), {});
    const auto travel = [this](Ship& ship, bool player) {
        if (!ship.riding) ship.travel = {};
        if (ship.riding && !ship.travel.system && fittings())
            ship.travel = start(player ? fittings()->lane().player_travel : fittings()->lane().ship_travel, Mat4{},
                                EffectDrive::Steady);
    };
    if (inside) {
        // From the cockpit only the lane is seen, not what the ship leaves behind.
        player_.playing.clear();
        player_.fitted = false;
    } else {
        fit(player_, true);
    }
    travel(player_, true);
    draw_ship(scene, player_);
    for (auto& entry : others_) {
        Ship& ship = entry.second;
        if (length(ship.state.position - eye) > kReach) {
            ship.playing.clear();
            ship.travel = {};
            ship.fitted = false;
            continue;
        }
        fit(ship, false);
        travel(ship, false);
        draw_ship(scene, ship);
    }
    draw_rings(scene, space, eye);
    draw_splashes(scene);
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
    for (const Splash& splash : splashes_) add(splash.playing);
    return count;
}

}  // namespace fl
