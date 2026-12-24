// Missiles, torpedoes, mines and countermeasures: the battle with made-up ships, then what the files give.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "core/text.h"
#include "data/combat_data.h"
#include "data/install.h"
#include "game/battle.h"
#include "re/test.h"

using re::test::check;

namespace {

fl::ShipSpec hull_only(float hull) {
    fl::ShipSpec spec;
    spec.hull = hull;
    spec.radius = 10;
    spec.power = {100, 10};
    return spec;
}

fl::GunMount mount_of(const std::string& name, fl::Weapon kind, const std::string& ammo) {
    fl::GunMount mount;
    mount.weapon = name;
    mount.gun.kind = kind;
    mount.gun.needs_ammo = kind != fl::Weapon::Gun;
    mount.gun.ammo = ammo;
    mount.gun.refire_delay = 1;
    return mount;
}

// A made-up missile: 100 m/s from the launcher, a motor that adds 50 m/s each second for two seconds, a seeker that
// sees 800 m within 20 degrees and turns 2 rad/s.
fl::GunMount missile() {
    fl::GunMount mount = mount_of("test_missile", fl::Weapon::Missile, "test_missile_ammo");
    fl::GunArch& gun = mount.gun;
    gun.muzzle_velocity = 100;
    gun.lifetime = 10;
    gun.motor_accel = 50;
    gun.motor_lifetime = 2;
    gun.seeks = true;
    gun.seek_range = 800;
    gun.seek_cone = 0.35f;
    gun.turn_rate = 2;
    gun.fuse = 4;
    gun.blast_radius = 30;
    gun.hull_damage = 60;
    gun.weapon_type = "w_missile";
    return mount;
}

fl::GunMount flare_dropper(float diversion) {
    fl::GunMount mount = mount_of("test_cm", fl::Weapon::Countermeasure, "test_cm_ammo");
    fl::GunArch& gun = mount.gun;
    gun.muzzle_velocity = 10;
    gun.lifetime = 3;
    gun.drag = 0.5f;
    gun.diversion = diversion;
    gun.decoy_range = 1000;
    return mount;
}

fl::GunMount mine_dropper() {
    fl::GunMount mount = mount_of("test_mine", fl::Weapon::Mine, "test_mine_ammo");
    fl::GunArch& gun = mount.gun;
    gun.muzzle_velocity = 20;
    gun.lifetime = 12;
    gun.drag = 0.4f;
    gun.fuse = 4;
    gun.mine_seek = 400;
    gun.mine_speed = 60;
    gun.mine_accel = 200;
    gun.safe_time = 4;
    gun.blast_radius = 30;
    gun.hull_damage = 70;
    return mount;
}

fl::ShipState at(fl::Vec3 position) {
    fl::ShipState state;
    state.position = position;
    return state;
}

void run(fl::Battle& battle, double seconds) {
    for (int i = 0; i < static_cast<int>(seconds / fl::kTick); ++i) battle.step();
}

// The player's ship and one enemy that nobody flies.
struct Duel {
    fl::Battle battle;
    int shooter = 0, target = 0;

    explicit Duel(const fl::ShipSpec& own, fl::Vec3 where = {0, 0, -400}, float hull = 200) {
        shooter = battle.add(own, 0, at({0, 0, 0}));
        target = battle.add(hull_only(hull), 1, at(where));
        battle.fly_outside(shooter);
        battle.fly_outside(target);
    }
    void press(bool fl::Trigger::* key) {
        fl::Trigger trigger;
        trigger.*key = true;
        battle.set_trigger(shooter, trigger);
        battle.step();
        battle.set_trigger(shooter, {});
    }
};

fl::ShipSpec launcher(const fl::GunMount& mount, int ammo) {
    fl::ShipSpec spec = hull_only(100);
    spec.guns.push_back(mount);
    spec.ammo[mount.gun.ammo] = ammo;
    return spec;
}

}  // namespace

RE_TEST(missile_flies_to_its_target_and_bursts) {
    // 400 m ahead and 60 m to the side: the seeker holds it, the missile has to turn.
    Duel duel(launcher(missile(), 2), {60, 0, -400});
    duel.press(&fl::Trigger::missile);
    check(duel.battle.shots().size() == 1 && duel.battle.shots()[0].target == duel.target, "locked on the enemy");
    check(duel.battle.find(duel.shooter)->ammo.at("test_missile_ammo") == 1, "one missile used");
    run(duel.battle, 6);
    const fl::Fighter* enemy = duel.battle.find(duel.target);
    check(enemy->hull == 140, "the burst takes its damage: " + std::to_string(enemy->hull));
    check(duel.battle.shots().empty(), "the missile is gone");
    check(duel.battle.find(duel.shooter)->hull == 100, "and the owner is not hurt");
}

RE_TEST(missile_without_a_target_flies_straight_and_a_second_waits_for_the_launcher) {
    // Behind the shooter nothing is in the cone.
    Duel duel(launcher(missile(), 3), {0, 0, 400});
    duel.press(&fl::Trigger::missile);
    check(duel.battle.shots().size() == 1 && duel.battle.shots()[0].target == 0, "no lock behind");
    run(duel.battle, 0.5);
    const fl::Shot& shot = duel.battle.shots()[0];
    check(std::fabs(shot.velocity.x) < 1e-3f && shot.velocity.z < -100,
          "it flies on along the nose and speeds up: " + std::to_string(shot.velocity.z));
    duel.press(&fl::Trigger::missile);
    check(duel.battle.shots().size() == 1,
          "the launcher needs a second: " + std::to_string(duel.battle.shots().size()));
    run(duel.battle, 2);
    duel.press(&fl::Trigger::missile);
    check(duel.battle.find(duel.shooter)->ammo.at("test_missile_ammo") == 1,
          "then the next one goes: " + std::to_string(duel.battle.find(duel.shooter)->ammo.at("test_missile_ammo")));
}

RE_TEST(missile_needs_ammunition_and_its_own_key) {
    Duel duel(launcher(missile(), 0));
    duel.press(&fl::Trigger::missile);
    const std::vector<fl::BattleEvent> events = duel.battle.take_events();
    check(duel.battle.shots().empty() && !events.empty() && events.back().type == fl::BattleEvent::Type::Empty,
          "an empty rack clicks");
    Duel full(launcher(missile(), 5));
    fl::Trigger fire;
    fire.fire = true;
    full.battle.set_trigger(full.shooter, fire);
    run(full.battle, 1);
    check(full.battle.shots().empty(), "the fire button does not launch it");
    full.press(&fl::Trigger::torpedo);
    check(full.battle.shots().empty(), "a missile is no torpedo");
}

RE_TEST(countermeasures_draw_a_missile_away) {
    for (const float diversion : {1.0f, 0.0f}) {
        const fl::ShipSpec own = hull_only(100);
        fl::Battle battle;
        const int shooter = battle.add(launcher(missile(), 1), 0, at({0, 0, 0}));
        fl::ShipSpec spec = hull_only(200);
        spec.guns.push_back(flare_dropper(diversion));
        spec.ammo["test_cm_ammo"] = 5;
        const int target = battle.add(spec, 1, at({0, 0, -400}));
        battle.fly_outside(shooter);
        battle.fly_outside(target);
        fl::Trigger launch;
        launch.missile = true;
        battle.set_trigger(shooter, launch);
        run(battle, 0.5);
        battle.set_trigger(shooter, {});
        fl::Trigger drop;
        drop.counter = true;
        battle.set_trigger(target, drop);
        battle.step();
        battle.set_trigger(target, {});
        bool flare = false;
        for (const fl::Shot& shot : battle.shots()) flare = flare || shot.kind == fl::Weapon::Countermeasure;
        check(flare, "a flare is out");
        run(battle, 6);
        const float hull = battle.find(target)->hull;
        check(diversion == 1.0f ? hull == 200 : hull < 200,
              "diversion " + std::to_string(diversion) + ": hull " + std::to_string(hull));
        check(battle.find(target)->ammo.at("test_cm_ammo") == 4, "one flare used");
    }
}

RE_TEST(mine_is_dropped_behind_seeks_and_spares_its_owner_for_a_while) {
    fl::ShipSpec own = hull_only(100);
    own.guns.push_back(mine_dropper());
    own.ammo["test_mine_ammo"] = 2;
    // The enemy sits 300 m behind: the mine drifts at it and bursts.
    Duel duel(own, {0, 0, 300});
    duel.press(&fl::Trigger::mine);
    check(duel.battle.shots().size() == 1 && duel.battle.shots()[0].velocity.z > 0, "dropped backwards");
    run(duel.battle, 11);
    check(duel.battle.find(duel.target)->hull == 130,
          "it bursts at the enemy: " + std::to_string(duel.battle.find(duel.target)->hull));
    check(duel.battle.find(duel.shooter)->hull == 100, "the owner is spared");
    check(duel.battle.shots().empty(), "and the mine is gone");
    // With nobody near, it burns out after its lifetime without a burst.
    fl::Battle lonely;
    const int id = lonely.add(own, 0, at({0, 0, 0}));
    lonely.fly_outside(id);
    fl::Trigger drop;
    drop.mine = true;
    lonely.set_trigger(id, drop);
    lonely.step();
    lonely.set_trigger(id, {});
    run(lonely, 13);
    check(lonely.shots().empty(), "a mine does not last for ever");
}

RE_TEST(computer_pilots_launch_and_drop_flares) {
    const fl::ShipSpec hunter = launcher(missile(), 4);
    fl::Battle battle;
    const int one = battle.add(hunter, 0, at({0, 0, 0}));
    fl::ShipSpec prey = hull_only(1000);
    prey.guns.push_back(flare_dropper(0));
    prey.ammo["test_cm_ammo"] = 10;
    const int two = battle.add(prey, 1, at({0, 0, -500}));
    battle.order(one, {fl::Task::Attack, two, {}});
    battle.order(two, {fl::Task::Attack, one, {}});
    bool launched = false;
    for (int i = 0; i < static_cast<int>(20 / fl::kTick); ++i) {
        battle.step();
        launched = launched || !battle.shots().empty();
    }
    check(launched || battle.find(one)->ammo.at("test_missile_ammo") < 4, "the hunter's pilot launches");
    check(battle.find(two)->ammo.at("test_cm_ammo") < 10, "the prey answers with flares");
}

RE_TEST_DATA(data_missiles_mines_and_countermeasures) {
    const fl::Install install = fl::open_install(game_dir);
    const auto guns = fl::load_guns(install);
    const auto droppers = fl::load_droppers(install);
    long long missiles = 0, torpedoes = 0, seeking = 0, fused = 0, mines = 0, flares = 0, droppers_ok = 0, wrong = 0,
              hungry = 0;
    for (const auto& entry : guns) {
        const fl::GunArch& gun = entry.second;
        missiles += gun.kind == fl::Weapon::Missile;
        torpedoes += gun.kind == fl::Weapon::Torpedo;
        if (gun.kind == fl::Weapon::Gun) {
            wrong += gun.needs_ammo;  // a gun without a motor needs no ammunition
            continue;
        }
        wrong += gun.ammo.empty();
        hungry += gun.needs_ammo;  // the turrets of stations and warships say requires_ammo = false
        seeking += gun.seeks && gun.seek_range > 0 && gun.seek_cone > 0 && gun.turn_rate > 0;
        fused += gun.fuse > 0 && gun.hull_damage > 0;
    }
    for (const auto& entry : droppers) {
        const fl::GunArch& gun = entry.second;
        mines += gun.kind == fl::Weapon::Mine;
        flares += gun.kind == fl::Weapon::Countermeasure;
        droppers_ok += gun.kind == fl::Weapon::Mine
                           ? gun.mine_seek > 0 && gun.mine_speed > 0 && gun.lifetime > 0 && gun.hull_damage > 0
                           : gun.diversion > 0 && gun.decoy_range > 0 && gun.lifetime > 0;
    }
    std::printf(
        "     %lld missiles, %lld torpedoes, %lld seeking, %lld fused; %lld mine droppers, %lld flare droppers\n",
        missiles, torpedoes, seeking, fused, mines, flares);
    check(missiles + torpedoes == 76, "76 guns with a motor");
    check(torpedoes == 4 && mines == 10 && flares == 3, "4 torpedo mounts, 10 mine droppers, 3 flare droppers");
    check(wrong == 0, "every launcher has its ammunition, no gun needs any: " + std::to_string(wrong) + " wrong");
    check(hungry == 19, "19 launchers take ammunition from the hold: " + std::to_string(hungry));
    check(droppers_ok == mines + flares, "every dropper finds its mine or countermeasure");
    check(seeking >= 70 && fused == missiles + torpedoes, "seekers and fuses read");
    re::test::progress("missile_guns", missiles + torpedoes, 76);
    re::test::progress("droppers", droppers_ok, mines + flares);
}

RE_TEST_DATA(data_loadouts_carry_their_ammunition) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    // A loadout of the original's campaign: a missile launcher, a flare dropper and what they fire.
    const fl::ShipSpec& spec = armory.spec("li_fighter", "msn02_king");
    int launchers = 0, droppers = 0;
    for (const fl::GunMount& mount : spec.guns) {
        launchers += mount.gun.kind == fl::Weapon::Missile;
        droppers += mount.gun.kind == fl::Weapon::Countermeasure;
    }
    check(launchers == 1 && droppers == 1, "a launcher and a flare dropper are fitted");
    check(spec.ammo.count("missile01_mark01_ammo") == 1 && spec.ammo.at("missile01_mark01_ammo") == 20, "20 missiles");
    check(spec.ammo.count("ge_s_cm_01_ammo") == 1 && spec.ammo.at("ge_s_cm_01_ammo") == 20, "20 flares");
    check(fl::main_gun(spec) != nullptr && fl::main_gun(spec)->kind == fl::Weapon::Gun, "the main gun is still a gun");
    // A real missile against a real ship in the made-up range.
    fl::Battle battle(armory.rules());
    const int shooter = battle.add(spec, 0, at({0, 0, 0}));
    const int target = battle.add(armory.spec("li_fighter", "msn02_king"), 1, at({0, 30, -700}));
    battle.fly_outside(shooter);
    battle.fly_outside(target);
    fl::Trigger launch;
    launch.missile = true;
    battle.set_trigger(shooter, launch);
    battle.step();
    battle.set_trigger(shooter, {});
    check(battle.shots().size() == 1 && battle.shots()[0].target == target, "the real missile locks on at 700 m");
    run(battle, 12);
    const fl::Fighter* hit = battle.find(target);
    check(hit->shield < hit->spec.shield.capacity || hit->hull < hit->spec.hull, "and strikes it");
}
