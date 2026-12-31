// Every effect obeys the [EffectType] of effect_types.ini: it is drawn only within the distance of its type and ends
// after its run time. Ships that cloak are heard within that distance too.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "core/text.h"
#include "data/arsenal.h"
#include "data/combat_data.h"
#include "data/install.h"
#include "data/ship_effects.h"
#include "data/sounds.h"
#include "data/texts.h"
#include "game/battle.h"
#include "game/battle_view.h"
#include "game/flight_sound.h"
#include "game/space.h"
#include "game/space_effects.h"
#include "game/voyage.h"
#include "re/test.h"

using re::test::check;

namespace {

constexpr bool kGerman = false;
constexpr bool kShielded = true, kInside = true;

size_t particles(const fl::Scene& scene) {
    size_t corners = 0;
    for (const fl::Draw& draw : scene.draws) corners += draw.backdrop ? draw.index_count : 0;
    return corners / 6;
}

// Looks at `target` from `distance` away.
fl::Scene seen_from(fl::Vec3 target, float distance) {
    fl::Scene scene;
    scene.view = fl::look_at(target + fl::normalize({1, 0.5f, -1}) * distance, target, {0, 1, 0});
    scene.projection = fl::perspective(0.8f, 16.0f / 9, 1, 30000);
    scene.background = 0xFF302010u;
    return scene;
}

// The first [Effect] of a type that has particles.
std::string effect_of(const fl::EffectCatalogue& catalogue, const std::string& type) {
    for (const auto& entry : catalogue.effects)
        if (entry.second.type == type && !entry.second.visual.empty() && catalogue.visual(entry.first) &&
            !catalogue.visual(entry.first)->alchemy.empty())
            return entry.first;
    return {};
}

struct Kind {
    const char* type;
    fl::BattleEvent::Type event;
    float range;  // metres, as the file says
    double run_time;
};

// A ship that stands still, and effects the battle view is told about.
struct Stage {
    fl::Battle battle;
    fl::BattleView view;
    int ship = 0;

    Stage(const fl::Install& install, fl::Armory& armory) : view(install) {
        ship = battle.add(armory.spec("ge_fighter", "msn_playerloadout"), 1, {});
        battle.fly_outside(ship);
    }
    void pass(double seconds) {
        for (long i = std::lround(seconds / fl::kTick); i > 0; --i) view.update(battle, {});
    }
    size_t drawn_from(float distance) {
        fl::Scene scene = seen_from({}, distance);
        view.draw(scene, battle, 0);
        return particles(scene);
    }
};

}  // namespace

// A muzzle flash, an impact and explosions: drawn within their distance and not beyond, gone after their run time.
RE_TEST_DATA(data_bursts_obey_their_effect_type) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    fl::Armory armory(install);
    const std::vector<Kind> kinds = {{"eft_muzzle_flash", fl::BattleEvent::Type::Fired, 50, 0.5},
                                     {"eft_weapon_impact", fl::BattleEvent::Type::Hit, 100, 0.5},
                                     {"eft_explosion_small", fl::BattleEvent::Type::Destroyed, 500, 15},
                                     {"eft_explosion_ship", fl::BattleEvent::Type::Destroyed, 1000, 15},
                                     {"eft_explosion_large", fl::BattleEvent::Type::Destroyed, 2000, 20}};
    for (const Kind& kind : kinds) {
        const std::string name = effect_of(catalogue, kind.type);
        check(!name.empty(), std::string(kind.type) + ": an effect with particles");
        const fl::EffectType* type = catalogue.type(name);
        check(type && type->range == kind.range && type->run_time == kind.run_time,
              std::string(kind.type) + ": the numbers of the file");
        if (name.empty()) continue;
        Stage stage(install, armory);
        stage.view.update(stage.battle, {{kind.event, stage.ship, 0, {}, "", name, !kShielded}});
        stage.pass(0.1);
        check(stage.drawn_from(kind.range * 0.95f) > 0, std::string(kind.type) + ": drawn within its distance");
        check(stage.drawn_from(kind.range * 1.05f) == 0, std::string(kind.type) + ": not drawn beyond it");
        stage.pass(kind.run_time);
        check(stage.view.effects_alive() == 0, std::string(kind.type) + ": over after its run time");
    }
}

// The effect of a flying shot follows its type too.
RE_TEST_DATA(data_shots_obey_their_effect_type) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::EffectCatalogue catalogue = fl::load_effect_catalogue(install);
    const auto guns = fl::load_guns(install);
    const fl::GunArch* chosen = nullptr;
    // Any gun whose shot has particles will do.
    for (const auto& entry : guns) {
        const auto found = catalogue.effects.find(fl::lower(entry.second.projectile_effect));
        if (chosen || entry.second.projectile_effect.empty() || found == catalogue.effects.end() ||
            found->second.type != "eft_weapon_proj" || found->second.visual.empty() || !found->second.beam.empty() ||
            entry.second.range() < 300 || entry.second.kind != fl::Weapon::Gun || entry.second.needs_ammo ||
            entry.second.hull_damage <= 0)
            continue;
        chosen = &entry.second;
    }
    check(chosen != nullptr, "a gun whose shot has particles");
    if (!chosen) return;
    const fl::EffectType* type = catalogue.type(chosen->projectile_effect);
    check(type && type->range == 1000, "a shot is drawn up to 1000 m, " + chosen->projectile_effect);
    fl::ShipSpec spec;
    spec.hull = 100;
    spec.power = {1000, 100};
    fl::GunMount mount;
    mount.weapon = "shot_gun";
    mount.gun = *chosen;
    spec.guns.push_back(mount);
    fl::Battle battle;
    const int id = battle.add(spec, 0, {});
    battle.fly_outside(id);
    battle.set_trigger(id, {true, {0, 0, -300}});
    fl::BattleView view(install);
    for (int i = 0; i < 6; ++i) {
        battle.step();
        view.update(battle, battle.take_events());
    }
    check(!battle.shots().empty(), "a shot flies");
    if (battle.shots().empty() || !type) return;
    const fl::Vec3 at = battle.shots().front().position;
    const auto from = [&](float distance) {
        fl::Scene scene = seen_from(at, distance);
        view.draw(scene, battle, id);
        return particles(scene);
    };
    check(from(type->range * 0.9f) > 0, "the shot is drawn within its distance");
    check(from(type->range * 1.1f) == 0, "and not beyond it");
}

// What a ship's engines keep: each flame and trail is drawn from as far as its own type says, 75 m to 500 m.
RE_TEST_DATA(data_engines_obey_their_effect_type) {
    const fl::Install install = fl::open_install(game_dir);
    const std::vector<fl::Mounted> equipment = fl::load_mounted(install, "msn_playerloadout");
    const fl::EffectFittings fittings(install);
    auto library = std::make_shared<fl::EffectLibrary>(install);
    float least = 100000, most = 0, behind = 0;
    for (const fl::EffectMount& mount : fittings.of("ge_fighter", equipment)) {
        const fl::EffectAsset* asset = library->find(mount.effect);
        if (!asset || asset->type.range <= 0) continue;
        least = std::min(least, asset->type.range);
        most = std::max(most, asset->type.range);
        behind = std::max(behind, mount.place.m[2][3]);
    }
    check(least < 100 && most >= 500,
          "flames and trails differ in range: " + std::to_string(least) + " to " + std::to_string(most));
    fl::Space space(install, fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout"));
    space.enter("Li01");
    space.ship().throttle = 1;
    fl::SpaceEffects effects(install, library);
    effects.set_player("ge_fighter", equipment);
    for (int i = 0; i < 240; ++i) effects.tick(space, {});
    // From behind, so that the mounts lie between the eye and the ship.
    const auto from = [&](float distance) {
        const fl::ShipState& ship = space.ship();
        const fl::Vec3 eye = ship.position + fl::transform_direction(ship.rotation, {0, 0, distance});
        fl::Scene scene;
        scene.view = fl::look_at(eye, ship.position, fl::transform_direction(ship.rotation, {0, 1, 0}));
        scene.projection = fl::perspective(0.8f, 16.0f / 9, 1, 30000);
        scene.culling = fl::Culling::None;  // sample the effect's range even when the eye is inside its trail
        effects.draw(scene, space, !kInside);
        return particles(scene);
    };
    const size_t close = from(2), middle = from(least + behind + 5), distant = from(most + behind + 5);
    check(close > 0, "everything is drawn from close by: " + std::to_string(close));
    check(middle > 0 && middle < close, "the flame goes first: " + std::to_string(middle));
    check(distant == 0, "nothing beyond the furthest: " + std::to_string(distant));
}

// A cloaking ship is heard within the distance of its effect and not from further away.
RE_TEST_DATA(data_cloaking_is_heard_within_range) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    fl::Skirmish& fight = voyage.skirmish();
    fl::observe(voyage);
    constexpr bool kCloaked = true;
    const fl::SoundBank bank(install);
    // A fighter's cloak carries 1000 m.
    for (const float away : {1500.0f, 700.0f}) {
        fl::ShipState state = voyage.space().ship();
        state.position = state.position + fl::forward_of(state) * away;
        state.velocity = {};
        const int ship = fight.add("rh_elite", "msn06_nomad_rheinland_gunboat_escort", fl::kEnemySide, state);
        fight.battle().set_cloaked(ship, !kCloaked);
        voyage.advance(0.1);
        const fl::FlightState heard = fl::observe(voyage);
        if (away > 1000) {
            check(heard.guns.cloaks.empty(), "not heard from 1500 m");
        } else {
            check(heard.guns.cloaks.size() == 1, "heard from 700 m");
            check(!heard.guns.cloaks.empty() && bank.find(heard.guns.cloaks[0]) != nullptr, "a sound of the game");
        }
    }
    // And the flight plays it.
    fl::Mixer mixer;
    fl::FlightSound sound(install, mixer);
    fl::FlightState state;
    state.system = "li01";
    state.drifting = true;
    sound.update(state, 1.0f);
    const size_t before = mixer.voices();
    state.guns.cloaks = {"cloak_rh_fighter"};
    sound.update(state, 1.0f);
    check(mixer.voices() == before + 1, "the sound plays once");
}

// How long a large fight takes to draw. The same test runs before and after a change; it asserts nothing.
RE_TEST_DATA(data_frame_time_of_a_large_battle) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    fl::Battle battle(armory.rules());
    fl::BattleView view(install);
    const fl::ShipSpec& fighter = armory.spec("ge_fighter", "msn_playerloadout");
    const fl::ShipSpec& pirate = armory.spec("pi_fighter", "fc_lr_pi_fighter_loadout01");
    constexpr int kShips = 24;
    for (int i = 0; i < kShips; ++i) {
        const int row = i / 6;
        fl::ShipState state;
        state.position = {static_cast<float>(i % 6) * 700 - 1750, static_cast<float>(row) * 500 - 750,
                          static_cast<float>(i % 4) * 900};
        const int id = battle.add(i % 2 ? pirate : fighter, i % 2, state);
        battle.attack(id, 0);
    }
    for (int i = 0; i < 1500; ++i) {  // 25 s of it
        battle.step();
        view.update(battle, battle.take_events());
    }
    size_t shown = 0;
    const auto start = std::chrono::steady_clock::now();
    constexpr int kFrames = 120;
    for (int frame = 0; frame < kFrames; ++frame) {
        fl::Scene scene = seen_from({0, 0, 400}, 150.0f + static_cast<float>(frame % 3));
        view.draw(scene, battle, 0);
        shown += particles(scene);
    }
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::printf("     %zu effects alive, %zu particles drawn per frame, %.2f ms per frame\n", view.effects_alive(),
                shown / kFrames, ms / kFrames);
    check(ms >= 0, "timed");
}
