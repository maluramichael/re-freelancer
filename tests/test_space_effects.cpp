// What glows in flight: engines, contrails and trade lanes.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "core/text.h"
#include "data/dealer.h"
#include "data/install.h"
#include "data/jump.h"
#include "data/scenery.h"
#include "data/ship_effects.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/space_effects.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {

constexpr float kWide = 16.0f / 9;
constexpr bool kGerman = false;

void glow_for(fl::EngineGlow& glow, const fl::ShipState& ship, const fl::FlightStats& stats, double seconds) {
    for (int i = 0; i < static_cast<int>(std::lround(seconds / fl::kTick)); ++i) glow.step(ship, stats);
}

bool nearby(float a, float b) {
    return std::abs(a - b) < 0.01f;
}

int count(const std::vector<fl::EffectMount>& mounts, fl::EffectDrive drive) {
    return static_cast<int>(std::count_if(mounts.begin(), mounts.end(),
                                          [drive](const fl::EffectMount& mount) { return mount.drive == drive; }));
}

// The picture of this moment; with FREELANCER_PICTURES=<folder> it is written there.
void picture(fl::Voyage& voyage, const std::string& name) {
    const fl::Scene scene = voyage.show(kWide);
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

// Flies on, a picture every tenth of a second, until `done`; false if that never happens.
template <class Done>
bool fly_until(fl::Voyage& voyage, double seconds, Done done) {
    for (int i = 0; i < static_cast<int>(seconds * 10); ++i) {
        if (done()) return true;
        voyage.advance(0.1);
    }
    return done();
}

}  // namespace

// The numbers are the original's (docs/original.md): a quarter per second, 0.9 at full throttle, the charge on top.
RE_TEST(engine_glow_follows_the_throttle) {
    fl::FlightStats stats;
    stats.cruise_charge = 5;
    fl::ShipState ship;
    fl::EngineGlow glow;
    ship.throttle = 1;
    glow_for(glow, ship, stats, 2);
    check(nearby(glow.throttle(), 0.5f) && nearby(glow.power(), 0.45f), "half way up after two seconds");
    glow_for(glow, ship, stats, 3);
    check(nearby(glow.power(), 0.9f), "full throttle is 0.9: " + std::to_string(glow.power()));
    ship.cruise = 2.5;
    glow_for(glow, ship, stats, 0.1);
    check(nearby(glow.power(), 0.95f), "half charged");
    ship.cruise = 8;
    glow_for(glow, ship, stats, 0.1);
    check(nearby(glow.power(), 1), "cruise");
    ship.cruise = -1;
    ship.drifting = true;
    glow_for(glow, ship, stats, 5);
    check(nearby(glow.power(), 0), "engine off");
}

RE_TEST_DATA(data_effects_of_the_equipment_find_their_place) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectFittings fittings(install);
    const std::vector<fl::EffectMount> mounts =
        fittings.of("ge_fighter", fl::load_mounted(install, "msn_playerloadout"));
    for (const fl::EffectMount& mount : mounts)
        std::printf("     %s at %.1f %.1f %.1f\n", mount.effect.c_str(), mount.place.m[0][3], mount.place.m[1][3],
                    mount.place.m[2][3]);
    check(count(mounts, fl::EffectDrive::Flame) == 1 && count(mounts, fl::EffectDrive::Trail) == 1 &&
              count(mounts, fl::EffectDrive::PlayerTrail) == 1,
          "one nozzle with a flame and both trails");
    check(count(mounts, fl::EffectDrive::Throttle) == 2, "two contrails");
    check(count(mounts, fl::EffectDrive::Thruster) == 1, "one thruster");
    for (const fl::EffectMount& mount : mounts) check(mount.place.m[2][3] > 5, "behind the ship: " + mount.effect);

    fl::EffectLibrary library(install);
    const fl::LaneEffects& lane = fittings.lane();
    for (const std::string& name : {lane.ring_active, lane.player_travel, lane.ship_travel, lane.ship_exit})
        check(library.find(name) != nullptr, "effect of the lane: " + name);
    check(library.find(lane.ring_active) == library.find(lane.ring_active), "loaded once");
    check(library.find("no such effect") == nullptr, "an unknown one is none");
}

RE_TEST_DATA(data_effects_follow_the_flight) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    const fl::SpaceEffects& effects = voyage.effects();
    voyage.advance(0.1);
    voyage.show(kWide);
    voyage.fly_to("Li01_02_Base");

    const auto cruising = [&] { return voyage.space().ship().cruise > voyage.space().stats().cruise_charge; };
    check(fly_until(voyage, 60, cruising), "the autopilot cruises");
    check(nearby(effects.engine().power(), 1), "the flame of the cruise");
    picture(voyage, "effects-cruise");
    check(effects.particles() > 20, "engine and contrails: " + std::to_string(effects.particles()));

    const auto riding = [&] { return voyage.space().current_order() == fl::Order::Lane; };
    check(fly_until(voyage, 300, riding), "it rides a lane");
    const size_t before = effects.particles();
    for (int i = 0; i < 20; ++i) {
        voyage.advance(0.1);
        voyage.show(kWide);
    }
    picture(voyage, "effects-lane");
    check(effects.particles() > before + 100, "the tunnel around the ship: " + std::to_string(effects.particles()));

    voyage.space().enter("Br01");
    const fl::Scene scene = voyage.show(kWide);
    bool finite = true;
    for (const fl::Draw& draw : scene.draws)
        for (size_t i = 0; i < draw.vertex_count; ++i) finite = finite && std::isfinite(draw.vertices[i].position.x);
    check(finite, "a picture right after a change of system");
}

namespace {

// Puts the ship before the first body of this kind that keeps effects and looks at it. false if the system has none.
bool visit_solar(fl::Voyage& voyage, const fl::EffectFittings& fittings, fl::EffectLibrary& library,
                 const std::string& type) {
    for (const fl::Body& body : voyage.space().sector().scenery.bodies) {
        if (body.type != type) continue;
        const std::vector<fl::EffectMount> mounts = fittings.of_solar(body.asset->model, body.loadout);
        if (mounts.empty()) continue;
        for (const fl::EffectMount& mount : mounts)
            check(library.find(mount.effect) != nullptr, "effect of " + body.nickname + ": " + mount.effect);
        const fl::Vec3 at = fl::transform_point(body.world * mounts.front().place, fl::Vec3{});
        const bool hole = type == "JUMP_HOLE";
        voyage.space().ship().position = at + (hole ? fl::Vec3{500, 0, 0} : fl::Vec3{0, 0, 450});
        voyage.space().ship().rotation = hole ? fl::turned({0, 90, 0}) : fl::Mat4{};  // facing it
        voyage.space().ship().velocity = {};
        voyage.advance(0.1);
        picture(voyage, "effects-" + type);
        // Nothing is left of the system just left, and the ship has no trail at a standstill.
        const size_t particles = voyage.effects().particles();
        std::printf("     %s: %d effects, %d particles\n", body.nickname.c_str(), static_cast<int>(mounts.size()),
                    static_cast<int>(particles));
        check(particles > 10, "particles at " + body.nickname);
        return true;
    }
    return false;
}

}  // namespace

// Stations, jump holes and satellites keep what their loadout's [AttachedFX] names at its hardpoints.
RE_TEST_DATA(data_solars_keep_their_effects) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    const fl::EffectFittings fittings(install);
    fl::EffectLibrary library(install);
    // One jump hole and one station, each seen from close by.
    for (const std::string& type : {std::string("JUMP_HOLE"), std::string("STATION")}) {
        bool seen = false;
        for (const fl::StarSystem& system : fl::list_systems(install)) {
            if (type == "JUMP_HOLE" && system.nickname[0] == 'L') continue;  // Liberty's holes lie in thick nebulae
            voyage.space().enter(system.nickname);
            seen = visit_solar(voyage, fittings, library, type);
            if (seen) break;
        }
        check(seen, "a " + type + " with effects");
    }
}

// A gate shows its rings to a ship that comes to jump, and whoever watches sees the tunnel for as long as the data
// says.
RE_TEST_DATA(data_a_jump_shows_rings_and_tunnel) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::JumpData jumps = fl::load_jump_data(install);
    fl::EffectLibrary library(install);
    check(jumps.effects.size() >= 4 && jumps.tunnels.size() >= 3, "jump effects and tunnels");
    check(library.find(jumps.arrival) != nullptr, "the effect of an arrival: " + jumps.arrival);
    for (const auto& entry : jumps.effects)
        for (const fl::GateGlow& glow : entry.second.glows)
            check(library.find(glow.effect) != nullptr, entry.first + ": " + glow.effect);
    for (const char* system : {"Li01", "Br04"}) {
        fl::Voyage voyage(install, texts, kGerman);
        voyage.launch("Li01_01_Base");
        voyage.play_passages(true);
        voyage.space().enter(system);
        const fl::Sector& sector = voyage.space().sector();
        int gate = -1;
        for (size_t i = 0; i < sector.things.size() && gate < 0; ++i)
            if (sector.things[i].type == "JUMP_GATE" && !sector.things[i].object.goto_system.empty())
                gate = static_cast<int>(i);
        check(gate >= 0, std::string("a gate in ") + system);
        if (gate < 0) continue;
        const fl::SystemObject object = sector.things[static_cast<size_t>(gate)].object;
        voyage.space().undock(gate);
        voyage.space().ship().position = object.position + (voyage.space().ship().position - object.position) * 3.0f;
        voyage.space().select(gate);
        voyage.space().order(fl::Order::Dock);
        size_t most = 0;
        check(fly_until(voyage, 90,
                        [&] {
                            voyage.show(kWide);
                            const size_t now = voyage.effects().particles();
                            if (now > most) {
                                most = now;
                                picture(voyage, std::string("jump-gate-") + system);
                            }
                            return voyage.passage_left() > 0;
                        }),
              std::string("it jumps from ") + system);
        check(most > 20, "rings at the gate: " + std::to_string(most));
        const double left = voyage.passage_left();
        const fl::JumpEffect& effect = jumps.effects.at(object.jump_effect);
        check(std::abs(left - (effect.out_tunnel + effect.in_tunnel)) < 0.2, "in the tunnel " + std::to_string(left));
        const double before = voyage.space().time();
        for (int i = 0; i < 30; ++i) {
            voyage.advance(0.1);
            voyage.show(kWide);
        }
        picture(voyage, std::string("jump-tunnel-") + system);
        check(voyage.space().time() == before, "the flight waits in the tunnel");
        check(fly_until(voyage, 20, [&] { return voyage.passage_left() <= 0; }), "and comes out");
        voyage.advance(0.2);
        check(voyage.space().time() > before, "and flies on");
    }
}

// The original turns the parts TLR_Right and TLR_Left of a lane ring by spin_accel and spin_max (docs/original.md).
// The ring of the game data has neither, so nothing turns. A ring that had them would need that spin.
RE_TEST_DATA(data_the_lane_ring_has_nothing_to_spin) {
    const fl::Install install = fl::open_install(game_dir);
    int rings = 0;
    for (const auto& entry : fl::load_archetypes(install)) {
        if (entry.second.type != "TRADELANE_RING") continue;
        ++rings;
        const auto asset = fl::load_asset(install, entry.second);  // the parts live as long as this
        for (const fl::ModelPart& part : asset->model.parts)
            check(!fl::same_name(part.name, "TLR_Right") && !fl::same_name(part.name, "TLR_Left"),
                  entry.first + " has a part to spin: " + part.name);
    }
    check(rings > 0, "a lane ring");
}

// The tunnel effect carries rings (FxParticleAppearance) that sweep past the ship again and again.
RE_TEST_DATA(data_the_tunnel_of_a_jump_bursts_with_rings) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::JumpData jumps = fl::load_jump_data(install);
    fl::EffectLibrary library(install);
    fl::EffectAsset* asset = library.find(jumps.effects.begin()->second.tunnel_effect);
    check(asset != nullptr, "the tunnel effect");
    if (!asset) return;
    fl::ParticleSystem system(asset->file, *asset->effect, 1);
    size_t before = 0;
    int rings = 0;
    for (int i = 0; i < static_cast<int>(std::lround(8 / fl::kTick)); ++i) {
        system.update(fl::kTick, fl::Mat4{}, 1);
        const size_t now = system.count();
        rings += now >= before + 50;  // a ring of 60 comes at once, the steady flow is a few a tick
        before = now;
    }
    check(rings >= 4, "rings in 8 seconds: " + std::to_string(rings));
}

// Every ship that arrives shows the jump_in_effect on top of its own engines, the player's too.
RE_TEST_DATA(data_arriving_ships_flash) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    voyage.advance(0.1);
    fl::ShipSpec spec;
    spec.arch = "ge_fighter";
    fl::ShipState beside = voyage.space().ship();
    beside.position = beside.position + fl::transform_direction(beside.rotation, {15, 0, -60});
    fl::Battle battle;
    fl::Traffic traffic{&battle, -1, {}, false};
    traffic.player = battle.add(fl::ShipSpec{}, 0, voyage.space().ship());
    fl::Battle alone;
    alone.add(fl::ShipSpec{}, 0, voyage.space().ship());
    battle.add(spec, 0, beside);
    const auto library = std::make_shared<fl::EffectLibrary>(install);
    const auto after_a_jump = [&](bool jumped, fl::Battle& fight) {
        traffic.battle = &fight;
        fl::SpaceEffects effects(install, library);
        effects.tick(voyage.space(), traffic);
        if (jumped) effects.jumped();
        fl::Scene scene;
        for (int i = 0; i < 20; ++i) {
            effects.tick(voyage.space(), traffic);
            scene = voyage.show(kWide);
            effects.draw(scene, voyage.space(), false);
        }
        if (const char* folder = std::getenv("FREELANCER_PICTURES"))
            if (jumped)
                fl::write_bmp(
                    std::string(folder) + (&fight == &alone ? "/jump-arrival-alone.bmp" : "/jump-arrival.bmp"),
                    fl::render_software(scene, 1280, 720));
        return effects.particles();
    };
    constexpr bool kFlewOn = false, kJumped = true;
    const size_t own = after_a_jump(kFlewOn, alone), own_flash = after_a_jump(kJumped, alone);
    check(own_flash > own, "the player's flash: " + std::to_string(own_flash) + " against " + std::to_string(own));
    const size_t without = after_a_jump(kFlewOn, battle), with = after_a_jump(kJumped, battle);
    check(with > without && with - without > own_flash - own,
          "the flash of the company: " + std::to_string(with) + " against " + std::to_string(without));
}
