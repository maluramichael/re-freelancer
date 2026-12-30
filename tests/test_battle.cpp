// The fight: shots, shields, hull and energy with made-up ships, the computer pilots, then the player's data.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "assets/solid.h"
#include "core/bmp.h"
#include "core/text.h"
#include "data/combat_data.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/battle.h"
#include "game/flight_sound.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {

constexpr int kRightButton = 0x02;
constexpr bool kGerman = false;

// A voyage takes at most a tenth of a second at once.
void pass(fl::Voyage& voyage, double seconds) {
    for (int i = 0; i < static_cast<int>(std::lround(seconds * 10)); ++i) voyage.advance(0.1);
}

// A made-up fighter: one gun, 100 hull, 50 shield.
fl::ShipSpec duelist() {
    fl::ShipSpec spec;
    spec.hull = 100;
    spec.radius = 10;
    spec.shield.capacity = 50;
    spec.shield.regeneration = 5;
    spec.shield.offline_threshold = 0.2f;
    spec.shield.rebuild_delay = 4;
    spec.shield.type = "s_test";
    spec.power = {100, 10};
    fl::GunMount mount;
    mount.weapon = "test_gun";
    mount.gun.muzzle_velocity = 600;
    mount.gun.refire_delay = 0.25;
    mount.gun.power_usage = 2;
    mount.gun.lifetime = 1;
    mount.gun.hull_damage = 20;
    mount.gun.weapon_type = "w_test";
    spec.guns.push_back(mount);
    return spec;
}

fl::ShipState at(fl::Vec3 position) {
    fl::ShipState state;
    state.position = position;
    return state;
}

int count(const std::vector<fl::BattleEvent>& events, fl::BattleEvent::Type type) {
    return static_cast<int>(
        std::count_if(events.begin(), events.end(), [type](const fl::BattleEvent& e) { return e.type == type; }));
}

// Steps for `seconds` and keeps all events.
std::vector<fl::BattleEvent> run(fl::Battle& battle, double seconds) {
    std::vector<fl::BattleEvent> all;
    for (int i = 0; i < static_cast<int>(seconds / fl::kTick); ++i) {
        battle.step();
        const std::vector<fl::BattleEvent> events = battle.take_events();
        all.insert(all.end(), events.begin(), events.end());
    }
    return all;
}

// A shooter the test holds and a target that sits 300 m ahead of it.
struct Range {
    fl::Battle battle;
    int shooter = 0, target = 0;

    Range() {
        shooter = battle.add(duelist(), 0, at({0, 0, 0}));
        target = battle.add(duelist(), 1, at({0, 0, -300}));
        battle.fly_outside(shooter);
        battle.fly_outside(target);
    }
    void pull(fl::Vec3 aim) { battle.set_trigger(shooter, {true, aim}); }
};

// The share of the pixels the fight changes in the picture of this moment, and what its marks add to the HUD.
double seen(fl::Voyage& voyage) {
    const fl::Scene full = voyage.show(16.0f / 9);
    fl::Scene own;
    own.view = full.view;
    voyage.skirmish().draw(own, voyage.space().sector());
    fl::Scene bare = voyage.show(16.0f / 9);
    bare.draws.resize(bare.draws.size() - own.draws.size());
    const fl::Image without = fl::render_software(bare, 640, 360);
    const fl::Image with = fl::render_software(voyage.show(16.0f / 9), 640, 360);
    size_t changed = 0;
    for (size_t i = 0; i < with.pixels.size(); ++i) changed += with.pixels[i] != without.pixels[i];
    return static_cast<double>(changed) / static_cast<double>(with.pixels.size());
}

size_t hud_parts(const fl::Voyage& voyage) {
    fl::Scene scene;
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0xFFFFFFFFu}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    return scene.overlay.size();
}

// With FREELANCER_PICTURES=<folder> the picture of this moment is written there, without the HUD's texts.
void picture(fl::Voyage& voyage, const std::string& name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::Scene scene = voyage.show(16.0f / 9);
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0u}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    fl::write_bmp(std::string(folder) + "/" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

}  // namespace

RE_TEST(battle_shield_takes_the_hits_before_the_hull) {
    Range range;
    range.pull({0, 0, -300});
    const std::vector<fl::BattleEvent> first = run(range.battle, 0.6);
    const fl::Fighter* target = range.battle.find(range.target);
    check(count(first, fl::BattleEvent::Type::Fired) == 3, "a shot every quarter second");
    check(count(first, fl::BattleEvent::Type::Hit) >= 1 && first.back().position.z > -320, "the shots arrive");
    check(target->hull == 100 && target->shield < 50, "the shield takes them");
    // Half the hull damage goes to a shield: five hits of 20 bring 50 down.
    run(range.battle, 1.6);
    check(target->shield == 0 && target->shield_down > 0, "the shield collapses");
    const std::vector<fl::BattleEvent> rest = run(range.battle, 3);
    check(count(rest, fl::BattleEvent::Type::Destroyed) == 1 && !target->alive && target->hull == 0,
          "then the hull goes");
    check(range.battle.nearest_enemy(range.shooter) == 0, "a wreck is no enemy");
}

RE_TEST(battle_forgets_a_removed_ship) {
    constexpr bool kHostile = true;
    fl::Battle battle;
    const int stays = battle.add(fl::ShipSpec{}, 0, fl::ShipState{});
    for (int i = 0; i < 1000; ++i) {
        const int passing = battle.add(fl::ShipSpec{}, 0, fl::ShipState{});
        battle.set_hostile(stays, passing, kHostile);
        battle.set_hostile(passing, stays, kHostile);
        battle.remove(passing);
    }
    check(battle.known_pairs() == 0, "nothing knows a removed ship");
}

RE_TEST(battle_a_cloaked_ship_is_nobodys_enemy) {
    Range range;
    range.pull({0, 0, -300});
    constexpr bool kCloaked = true;
    range.battle.set_cloaked(range.target, kCloaked);
    range.battle.step();
    check(range.battle.find(range.target)->cloak == 0, "without a device nothing happens");

    fl::ShipSpec spec = duelist();
    spec.cloak = {true, 2, 4, "appear", "vanish"};
    range.battle.remove(range.target);
    range.target = range.battle.add(spec, 1, at({0, 0, -300}));
    range.battle.fly_outside(range.target);
    check(range.battle.find(range.target)->cloaked(), "with the device it starts cloaked");
    const std::vector<fl::BattleEvent> hidden = run(range.battle, 1);
    const fl::Fighter* target = range.battle.find(range.target);
    check(count(hidden, fl::BattleEvent::Type::Hit) == 0 && target->shield == 50, "shots go through");
    check(range.battle.nearest_enemy(range.shooter) == 0 && range.battle.nearest_enemy(range.target) == 0,
          "neither sees the other");
    range.battle.set_cloaked(range.target, !kCloaked);
    range.battle.set_cloaked(range.target, !kCloaked);
    const std::vector<fl::BattleEvent> seen_again = run(range.battle, 1);
    check(count(seen_again, fl::BattleEvent::Type::Appearing) == 1 && seen_again.front().effect == "appear",
          "it appears once, with its effect");
    check(std::fabs(range.battle.find(range.target)->cloak - 0.5f) < 0.02f, "half of it after half the time");
    check(range.battle.nearest_enemy(range.shooter) == range.target, "seen while it still fades");
    check(count(seen_again, fl::BattleEvent::Type::Hit) > 0, "and hit");
}

RE_TEST(battle_a_ship_vanishes_over_the_time_of_its_device) {
    Range range;
    fl::ShipSpec spec = duelist();
    spec.cloak = {true, 2, 4, "appear", "vanish"};
    const int ship = range.battle.add(spec, 1, at({0, 0, -200}));
    range.battle.fly_outside(ship);
    constexpr bool kCloaked = true;
    range.battle.set_cloaked(ship, !kCloaked);
    run(range.battle, 2.1);
    check(range.battle.find(ship)->cloak == 0, "all there");
    range.battle.set_cloaked(ship, kCloaked);
    const std::vector<fl::BattleEvent> events = run(range.battle, 2);
    check(count(events, fl::BattleEvent::Type::Vanishing) == 1 && events.front().effect == "vanish", "its effect");
    check(range.battle.hostile(range.shooter, ship), "an enemy until it is gone");
    range.battle.set_cloaked(ship, !kCloaked);
    const float turned = range.battle.find(ship)->cloak;
    range.battle.step();
    const float next = range.battle.find(ship)->cloak;
    check(turned > 0.45f && next < turned && next > turned - 0.02f, "turned round half way without a jump");
    range.battle.set_cloaked(ship, kCloaked);
    run(range.battle, 2.2);
    check(range.battle.find(ship)->cloaked() && !range.battle.hostile(range.shooter, ship), "gone");
}

RE_TEST(battle_shield_comes_back_and_weapons_differ) {
    Range range;
    range.pull({0, 0, -300});
    run(range.battle, 2);
    range.battle.set_trigger(range.shooter, {});
    const fl::Fighter* target = range.battle.find(range.target);
    check(target->shield == 0, "down");
    run(range.battle, 5);
    check(target->shield >= 10 && target->shield < 25, "back with a share, then filling");

    fl::DamageRules rules;
    rules.shield_mods["w_test"]["s_test"] = 0.5f;
    fl::Battle soft(rules);
    const int shooter = soft.add(duelist(), 0, at({0, 0, 0}));
    const int other = soft.add(duelist(), 1, at({0, 0, -100}));
    soft.fly_outside(shooter);
    soft.fly_outside(other);
    soft.set_trigger(shooter, {true, {0, 0, -100}});
    run(soft, 0.2);
    check(std::fabs(soft.find(other)->shield - 45) < 0.5f, "the modifier of weapon against shield");
}

// One press fills up, as in the original: as many as are needed, none for less than a twentieth of one.
RE_TEST(battle_repair_kits_and_shield_batteries) {
    fl::ShipSpec spec = duelist();
    spec.repairs = 3;
    spec.batteries = 1;
    spec.repair_hull = 30;
    spec.battery_shield = 30;
    fl::Battle battle;
    const int own = battle.add(spec, 0, at({0, 0, 0}));
    const auto hull = [&] { return battle.find(own)->hull; };
    check(!battle.use_repair_kits(own) && !battle.use_batteries(own), "a whole ship keeps its kits");
    battle.heal(own, -0.5f);
    check(battle.use_repair_kits(own) && hull() == 100 && battle.find(own)->repairs == 1, "two kits for half the hull");
    battle.heal(own, -0.01f);
    check(!battle.use_repair_kits(own) && battle.find(own)->repairs == 1, "none for a scratch");
    battle.heal(own, -0.79f);
    check(battle.use_repair_kits(own) && std::fabs(hull() - 50) < 0.01f, "the last one is not enough");
    check(!battle.use_repair_kits(own), "and is then gone");
    battle.restore(own);
    check(battle.find(own)->repairs == 0 && battle.find(own)->batteries == 1, "made whole, the used ones stay used");
}

RE_TEST(battle_guns_need_energy_and_aim_within_their_cone) {
    Range range;
    // The aim is behind the ship: the shot leaves at the edge of the cone, not backwards.
    range.pull({500, 0, 500});
    range.battle.step();
    check(range.battle.shots().size() == 1, "fired");
    const fl::Vec3 way = fl::normalize(range.battle.shots()[0].velocity);
    check(std::fabs(-way.z - std::cos(0.7f)) < 0.01f, "held within the cone");
    const std::vector<fl::BattleEvent> events = run(range.battle, 40);
    const fl::Fighter* shooter = range.battle.find(range.shooter);
    // 8 energy a second are drawn and 10 come back, so a full tank lasts.
    check(count(events, fl::BattleEvent::Type::Empty) == 0 && shooter->energy > 0, "enough energy for one gun");

    fl::ShipSpec hungry = duelist();
    hungry.guns[0].gun.power_usage = 40;
    fl::Battle battle;
    const int id = battle.add(hungry, 0, at({0, 0, 0}));
    battle.fly_outside(id);
    battle.set_trigger(id, {true, {0, 0, -100}});
    const std::vector<fl::BattleEvent> empty = run(battle, 3);
    check(count(empty, fl::BattleEvent::Type::Fired) < 6 && count(empty, fl::BattleEvent::Type::Empty) > 3,
          "an empty tank clicks");
}

RE_TEST(battle_lead_meets_a_target_that_crosses) {
    const fl::ShipState shooter;
    fl::ShipState target = at({0, 0, -400});
    target.velocity = {150, 0, 0};
    const fl::Vec3 aim = fl::lead_point(shooter, target, 600);
    const float meet = fl::length(aim) / 600;
    check(fl::length(target.position + target.velocity * meet - aim) < 1, "shot and target meet there");
    check(aim.x > 50, "ahead of the target");
    target.velocity = {0, 0, -900};
    check(fl::length(fl::lead_point(shooter, target, 600) - target.position) < 1, "no catching it: aim at it");
}

RE_TEST(pilots_go_to_a_point_and_keep_formation) {
    fl::Battle battle;
    const int leader = battle.add(duelist(), 1, at({0, 0, 0}));
    const int wing = battle.add(duelist(), 1, at({200, 100, 400}));
    const fl::Vec3 goal{600, 200, -1500};
    battle.go_to(leader, goal);
    battle.follow(wing, leader, {40, 0, 40});
    run(battle, 12);
    const fl::Fighter* one = battle.find(leader);
    const fl::Fighter* two = battle.find(wing);
    const fl::Vec3 place = one->ship.position + fl::transform_direction(one->ship.rotation, {40, 0, 40});
    std::printf("     wingman %.0f m from its place, leader at %.0f m/s\n", fl::length(place - two->ship.position),
                fl::length(one->ship.velocity));
    check(fl::length(place - two->ship.position) < 60, "the wingman holds its place");
    run(battle, 40);
    check(fl::length(goal - one->ship.position) < 200 && fl::length(one->ship.velocity) < 5, "arrived and stopped");
    check(one->orders.task == fl::Task::Idle, "the order is done");
}

RE_TEST(pilots_fight_to_the_end_the_same_every_time) {
    float ends[2] = {0, 0};
    double lasted[2] = {0, 0};
    for (int round = 0; round < 2; ++round) {
        fl::Battle battle;
        const int hunter = battle.add(duelist(), 0, at({0, 0, 0}));
        fl::ShipSpec weak = duelist();
        weak.guns[0].gun.hull_damage = 2;
        weak.shield.capacity = 0;
        const int prey = battle.add(weak, 1, at({300, 100, -900}));
        battle.attack(hunter, prey);
        battle.attack(prey, 0);
        while (battle.find(prey)->alive && battle.time() < 120) battle.step();
        lasted[round] = battle.time();
        ends[round] = battle.find(hunter)->hull + battle.find(hunter)->ship.position.x;
        check(!battle.find(prey)->alive && battle.find(hunter)->alive, "the better gun wins");
        battle.step();
        check(battle.find(hunter)->orders.task == fl::Task::Idle, "nothing left to attack");
    }
    std::printf("     the duel lasted %.1f s\n", lasted[0]);
    check(ends[0] == ends[1] && lasted[0] == lasted[1], "a fight runs the same every time");
}

// A [GunBlock] decides how often a computer pilot hits: its burst, its shot interval and its accuracy cone.
RE_TEST(battle_pilots_shoot_by_their_gunnery) {
    enum class Against { Player, Ship };
    const auto hits = [](const fl::Gunnery& gunnery, int& fired, Against against = Against::Player) {
        fl::ShipSpec sturdy = duelist();
        sturdy.hull = 1000000;
        fl::Battle battle;
        const int shooter = battle.add(sturdy, 0, at({0, 0, 0}));
        const int target = battle.add(sturdy, 1, at({0, 0, -400}));
        battle.fly_outside(target);
        if (against == Against::Player) battle.set_player(target);
        battle.set_gunnery(shooter, gunnery);
        battle.attack(shooter, target);
        const std::vector<fl::BattleEvent> events = run(battle, 8);
        fired = count(events, fl::BattleEvent::Type::Fired);
        return count(events, fl::BattleEvent::Type::Hit);
    };
    int fired = 0, fired_wide = 0, fired_slow = 0;
    const int exact = hits({8, 0, 0, 0}, fired);
    const int wide = hits({8, 0, 0, 20}, fired_wide);
    const int slow = hits({8, 0, 1, 0}, fired_slow);
    check(exact > 20 && wide * 3 < exact, "a wide cone misses most shots");
    check(fired_slow <= 9 && fired > 2 * fired_slow && slow > 0, "a shot interval slows the gun down");
    int fired_npc = 0;
    check(hits({8, 0, 0, 20}, fired_npc, Against::Ship) > wide, "a ship that is not the player is shot at as before");
}

// PlayerEnemyClamp of the missions: how many go for the player while there is somebody else to go for.
RE_TEST(battle_clamps_how_many_go_for_the_player) {
    fl::ShipSpec sturdy = duelist();
    sturdy.hull = 1000000;
    fl::Battle battle;
    const int player = battle.add(sturdy, 0, at({0, 0, 0}));
    battle.fly_outside(player);
    battle.set_player(player);
    const int hunters[] = {battle.add(sturdy, 1, at({-60, 0, 400})), battle.add(sturdy, 1, at({0, 0, 400})),
                           battle.add(sturdy, 1, at({60, 0, 400})), battle.add(sturdy, 1, at({120, 0, 400}))};
    const auto after_player = [&] {
        int count = 0;
        for (const int id : hunters) count += battle.find(id)->orders.other == player;
        return count;
    };
    for (const int id : hunters) battle.attack(id, player);
    std::set<int> fired;
    for (const fl::BattleEvent& event : run(battle, 6))
        if (event.type == fl::BattleEvent::Type::Fired) fired.insert(event.ship);
    check(after_player() == 4 && fired.size() == 4, "all of them fire when there is nobody else");
    const int friendly = battle.add(sturdy, 0, at({0, 0, 900}));
    battle.fly_outside(friendly);
    run(battle, 1.5);
    check(after_player() == fl::kUsualAttackers, "two stay when there is a friend, the others go for that one");
    battle.clamp_attackers(player, 0);
    run(battle, 1.5);
    check(after_player() == 0, "with 0 nobody goes for the player");
}

RE_TEST_DATA(data_ships_of_a_fight) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    const fl::ShipSpec& own = armory.spec("ge_fighter", "msn_playerloadout");
    check(own.hull == 1100 && own.shield.capacity == 600 && own.power.capacity == 1000, "values of the starting ship");
    check(own.guns.size() == 2 && own.guns[0].gun.muzzle_velocity == 750, "two guns");
    check(fl::length(own.guns[0].muzzle - own.guns[1].muzzle) > 0.5f, "mounted at two places of the model");
    check(own.radius > 3 && own.radius < 40 && !own.explosion_effect.empty() && !own.shield.type.empty(),
          "size, explosion and shield type");
    check(std::fabs(armory.rules().gun_cone - 0.698f) < 0.01f && armory.rules().shield_mods.size() > 10,
          "the rules of the files");
    const fl::ShipSpec& pirate = armory.spec("pi_fighter", "fc_lr_pi_fighter_loadout01");
    check(pirate.hull > 0 && pirate.shield.capacity > 0 && !pirate.guns.empty(), "a ship of a computer pilot");

    // Two of them against one another with the numbers of the files.
    fl::Battle battle(armory.rules());
    const int hunter = battle.add(own, 0, at({0, 0, 0}));
    const int prey = battle.add(pirate, 1, at({200, 0, -900}));
    battle.attack(hunter, prey);
    battle.attack(prey, hunter);
    int hits_taken = 0, hits_given = 0;
    while (battle.find(prey)->alive && battle.find(hunter)->alive && battle.time() < 120) {
        battle.step();
        for (const fl::BattleEvent& event : battle.take_events()) {
            if (event.type != fl::BattleEvent::Type::Hit) continue;
            hits_taken += event.ship == hunter;
            hits_given += event.ship == prey;
        }
    }
    std::printf("     starting ship against pirate: %.0f s, %d hits against %d, hull %.0f against %.0f\n",
                battle.time(), hits_given, hits_taken, battle.find(hunter)->hull, battle.find(prey)->hull);
    check(hits_given > 10 && hits_taken > 10, "both computer pilots find their mark");
}

// In a running flight: the right button fires, the shots are heard and seen, and the autopilot shoots the enemy down.
RE_TEST_DATA(data_voyage_fights) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    pass(voyage, 8);
    const size_t quiet = voyage.show(16.0f / 9).draws.size();
    voyage.press(kRightButton);
    pass(voyage, 0.4);
    fl::Skirmish& fight = voyage.skirmish();
    check(!fight.battle().shots().empty() && fight.effects_alive() > 0, "shots fly and have effects");
    check(voyage.show(16.0f / 9).draws.size() > quiet, "and are drawn");
    check(seen(voyage) > 0.0005, "they change the picture");
    picture(voyage, "firing");
    const fl::FlightState heard = fl::observe(voyage);
    check(heard.guns.fired.size() == 1 && heard.guns.fired[0] == "li_gun01_mark01", "the gun is heard");
    voyage.release(kRightButton);
    pass(voyage, 2);
    check(fight.battle().shots().empty(), "letting go ends it");

    fl::ShipState ahead = voyage.space().ship();
    ahead.position = ahead.position + fl::forward_of(ahead) * 700;
    ahead.velocity = {};
    ahead.throttle = 0;
    const int enemy = fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", fl::kEnemySide, ahead);
    fight.battle().attack(enemy, fight.player());
    fight.hunt(true);
    fight.select_enemy();
    check(fight.fighting() && fight.target() == enemy, "the enemy is chosen");
    const size_t armed = voyage.show(16.0f / 9).draws.size();
    check(armed > quiet, "its model is drawn");
    const size_t marked = hud_parts(voyage);
    fight.take_events();
    double seconds = 0;
    while (fight.battle().find(enemy)->alive && seconds < 240 && voyage.docked().empty()) {
        voyage.advance(0.1);
        seconds += 0.1;
        if (std::lround(seconds * 10) % 20 == 0) picture(voyage, "duel-" + std::to_string(std::lround(seconds)));
    }
    const std::vector<fl::BattleEvent> events = fight.take_events();
    const fl::Fighter* own = fight.battle().find(fight.player());
    std::printf("     autopilot: %.0f s, %d shots, %d hits, own hull %.0f, shield %.0f\n", seconds,
                count(events, fl::BattleEvent::Type::Fired), count(events, fl::BattleEvent::Type::Hit), own->hull,
                own->shield);
    check(!fight.battle().find(enemy)->alive, "the enemy is shot down");
    check(count(events, fl::BattleEvent::Type::Destroyed) == 1, "the enemy is reported once, the own ship survives");
    check(!fight.fighting(), "the autopilot is done");
    picture(voyage, "destroyed");
    check(hud_parts(voyage) < marked, "no mark on a wreck");
    re::test::progress("autopilot_duel_won", fight.battle().find(enemy)->alive ? 0 : 1, 1);
}

// The weapon platform of a story mission: a hostile one hits the player, a friendly one does not.
RE_TEST_DATA(data_platform_hits_the_player_only_if_hostile) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const auto hits = [&](int side) {
        fl::Voyage voyage(install, texts, kGerman);
        voyage.launch("Li01_01_Base");
        pass(voyage, 8);
        fl::Skirmish& fight = voyage.skirmish();
        fl::ShipState place;
        place.position = voyage.space().ship().position + fl::Vec3{100, -50, 600};
        const int platform = fight.add_solar("wplatform", "weapon_platform_m11", side, place);
        fight.set_pilot(platform, "MSN08_Weapon_Platform");
        check(platform && !fight.battle().find(platform)->spec.guns.empty(), "the platform has turrets");
        fight.join(voyage.space());
        fight.take_events();
        pass(voyage, 12);
        int taken = 0;
        for (const fl::BattleEvent& event : fight.take_events())
            taken += event.type == fl::BattleEvent::Type::Hit && event.ship == fight.player() && event.by == platform;
        const std::string name = side == fl::kEnemySide ? "platform-hostile" : "platform-friendly";
        picture(voyage, name);
        std::printf("     %s: %d hits in 12 s\n", name.c_str(), taken);
        return taken;
    };
    check(hits(fl::kEnemySide) > 3, "a hostile platform hits the player");
    check(hits(fl::kPlayerSide) == 0, "a friendly one holds its fire");
}

// A weapon platform of the game: its missile turrets launch without ammunition and wait the pilot's interval, and the
// armour of its loadout multiplies the hull.
RE_TEST_DATA(data_platform_launches_missiles_and_wears_its_armour) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    fl::ShipSpec bare, armed;
    check(armory.solar_spec("wplatform", "", bare) && armory.solar_spec("wplatform", "weapon_platform_li_01", armed),
          "the platform and its loadout");
    check(std::fabs(armed.hull / bare.hull - 2.1924f) < 0.001f, "armor_scale_5 multiplies the hull");
    std::set<std::string> launchers;
    for (const fl::GunMount& mount : armed.guns)
        if (mount.gun.kind == fl::Weapon::Missile) launchers.insert(mount.weapon);
    check(!launchers.empty(), "it has missile turrets");

    const fl::Gunnery gunnery = armory.gunnery("pilot_solar_easy");
    check(gunnery.missile_interval == 15 && gunnery.missile_variance == 0.25f, "the [MissileBlock] of the pilot");
    int missiles = 0, hits = 0;
    for (const float height : {300.0f, -300.0f}) {  // the turrets on top and those below
        fl::Battle battle(armory.rules());
        const int platform = battle.add(armed, 0, at({0, 0, 0}));
        battle.fly_outside(platform);
        battle.set_gunnery(platform, gunnery);
        fl::ShipSpec sturdy = duelist();
        sturdy.hull = 1e6f;
        const int ship = battle.add(sturdy, 1, at({200, height, -500}));
        battle.fly_outside(ship);
        for (const fl::BattleEvent& event : run(battle, 8)) {
            missiles += event.type == fl::BattleEvent::Type::Fired && launchers.count(event.weapon) != 0;
            hits += event.type == fl::BattleEvent::Type::Hit && event.ship == ship;
        }
    }
    int turrets = 0;
    for (const fl::GunMount& mount : armed.guns) turrets += mount.gun.kind == fl::Weapon::Missile;
    std::printf("     %d missile turrets, %d launches, %d hits\n", turrets, missiles, hits);
    check(missiles > 0 && missiles <= 2 * turrets, "each launches, and not again before its interval");
    check(hits > 0, "and something arrives");
}

// Four against a ship that does not move its guns: it is destroyed and stands on its last base again, the others gone.
RE_TEST_DATA(data_voyage_ship_destroyed) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.press(0x0D);
    pass(voyage, 5);
    check(voyage.docked().empty(), "in space");
    fl::Skirmish& fight = voyage.skirmish();
    std::vector<int> enemies;
    for (int i = 0; i < 4; ++i) {
        fl::ShipState state = voyage.space().ship();
        state.position = state.position + fl::Vec3{static_cast<float>(i) * 80 - 120, 200, 500};
        enemies.push_back(fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", fl::kEnemySide, state));
        fight.battle().attack(enemies.back(), 0);
    }
    for (int i = 0; i < 3000 && voyage.docked().empty(); ++i) voyage.advance(0.1);
    check(fl::same_name(voyage.docked(), "Li01_01_Base"), "back on the base");
    const fl::Fighter* own = fight.battle().find(fight.player());
    check(own && own->alive && own->hull == own->spec.hull, "with a whole ship");
    check(!fight.battle().find(enemies.front()) && fight.battle().shots().empty(), "and the attackers left behind");
    const std::vector<fl::BattleEvent> events = fight.take_events();
    check(std::any_of(events.begin(), events.end(),
                      [&fight](const fl::BattleEvent& event) {
                          return event.type == fl::BattleEvent::Type::Destroyed && event.ship == fight.player();
                      }),
          "the loss is reported");
}

RE_TEST(battle_turrets_engage_warships_and_fighters_leave_the_transport) {
    fl::Battle battle;
    fl::ShipSpec cruiser = duelist(), transport = duelist();
    cruiser.type = "cruiser";
    transport.type = "transport";
    fl::ShipSpec fighter = duelist();
    fighter.type = "fighter";
    const int ship = battle.add(cruiser, 0, at({0, 0, 0}));
    const int small = battle.add(fighter, 1, at({300, 0, 0}));
    battle.fly_outside(small);
    check(count(run(battle, 3), fl::BattleEvent::Type::Fired) == 0, "turrets let a fighter be");
    const int big = battle.add(cruiser, 1, at({0, 300, 0}));
    battle.fly_outside(big);
    check(count(run(battle, 3), fl::BattleEvent::Type::Fired) > 0, "and fire at a warship, to any side");

    const int hunter = battle.add(fighter, 2, at({0, 0, 1000}));
    const int freight = battle.add(transport, 3, at({0, 0, 900}));
    battle.fly_outside(hunter);
    battle.fly_outside(freight);
    battle.remove(ship);
    battle.remove(big);
    check(battle.pick_enemy(hunter) == freight, "without preferences the nearest");
    battle.set_preferences(hunter, {{"fighter", 5000.0f}, {"transport", 5000.0f}});
    check(battle.pick_enemy(hunter) == small, "a transport waits while there is a fighter");
}

// A platform with a turret on top and one below, each turning a quarter to both sides.
RE_TEST(battle_a_platform_fires_its_turrets_at_enemies_in_range) {
    const auto shots = [](fl::Vec3 place, int side, const fl::Gunnery& gunnery = {}) {
        fl::ShipSpec platform = duelist();
        platform.type = "solar";
        platform.guns[0].turn_low = -1.5f;
        platform.guns[0].turn_high = 1.5f;
        platform.guns[0].gun.power_usage = 0;
        platform.guns.push_back(platform.guns[0]);
        platform.guns[1].weapon = "lower_gun";
        platform.guns[1].seat = fl::rotation_z(3.14159265f);
        fl::Battle battle;
        const int solar = battle.add(platform, 0, at({0, 0, 0}));
        battle.fly_outside(solar);
        battle.set_gunnery(solar, gunnery);
        const int ship = battle.add(duelist(), side, at(place));
        battle.fly_outside(ship);
        battle.set_player(ship);
        std::map<std::string, int> fired;
        for (const fl::BattleEvent& event : run(battle, 6)) {
            if (event.type == fl::BattleEvent::Type::Fired) ++fired[event.weapon];
            if (event.type == fl::BattleEvent::Type::Hit) ++fired["hits"];
        }
        return fired;
    };
    auto above = shots({0, 100, -300}, 1);
    check(above["test_gun"] > 5 && above["lower_gun"] == 0, "the turret that sees the enemy fires");
    check(above["hits"] > 3, "and hits");
    check(shots({0, -100, -300}, 1)["lower_gun"] > 5, "the lower one looks down");
    check(shots({0, 100, 300}, 1).empty(), "nobody behind the turrets");
    check(shots({0, 100, -300}, 0).empty() && shots({0, 100, -300}, fl::kNeutral).empty(), "no friend, no neutral");
    check(shots({0, 100, -650}, 1).empty(), "none out of range");
    fl::Gunnery bold;
    bold.reach = 1.2f;
    check(!shots({0, 100, -650}, 1, bold).empty(), "unless the pilot tries");

    fl::Gunnery bursts;
    bursts.turret_burst = 1;
    bursts.turret_pause = 2;
    check(shots({0, 100, -5000}, 1, bursts).empty(), "far away stays far away");
    const int held = shots({0, 5, -300}, 1, bursts)["test_gun"], steady = shots({0, 5, -300}, 1)["test_gun"];
    check(held > 0 && held < steady, "bursts have pauses");
    fl::Gunnery wild;
    wild.cone = 40;
    check(shots({0, 100, -300}, 1, wild)["hits"] < above["hits"], "a bad gunner misses");
}

RE_TEST(battle_protected_hull_keeps_its_floor) {
    Range range;
    range.battle.protect(range.target, 0.5f);
    range.pull({0, 0, -300});
    run(range.battle, 8);
    const fl::Fighter* target = range.battle.find(range.target);
    check(target->alive && std::fabs(target->hull - 50) < 0.01f, "the hull stops at its floor");
}

RE_TEST(battle_a_spared_ship_keeps_its_hull) {
    Range range;
    const bool watching = true, back = false;
    range.battle.spare(range.target, watching);
    range.pull({0, 0, -300});
    run(range.battle, 8);
    check(std::fabs(range.battle.find(range.target)->hull - 100) < 0.01f, "nothing gets through");
    range.battle.spare(range.target, back);
    run(range.battle, 8);
    check(range.battle.find(range.target)->hull < 100, "hit again once the camera is back");
}

// A long ship has room beside it: a shot that passes the hull inside the ball around it does no harm.
RE_TEST(battle_shots_hit_the_hull_of_a_big_ship) {
    const auto hull_after = [](float beside) {
        fl::Battle battle;
        fl::ShipSpec big = duelist();
        big.guns.clear();
        big.shield = {};
        big.radius = 300;
        fl::Solid solid;
        solid.planes = {{{1, 0, 0}, 20},  {{-1, 0, 0}, 20}, {{0, 1, 0}, 20},
                        {{0, -1, 0}, 20}, {{0, 0, 1}, 300}, {{0, 0, -1}, 300}};
        solid.radius = 302;
        big.solids = std::make_shared<const std::vector<fl::Solid>>(1, solid);
        const int target = battle.add(big, 2, at({0, 0, 0}));
        const int shooter = battle.add(duelist(), 1, at({beside, 0, 500}));
        battle.fly_outside(target);
        battle.fly_outside(shooter);
        fl::Trigger trigger;
        trigger.fire = true;
        trigger.aim = {beside, 0, -500};
        battle.set_trigger(shooter, trigger);
        run(battle, 2);
        return battle.find(target)->hull;
    };
    check(hull_after(0) < 100, "the hull ahead is hit");
    check(hull_after(100) == 100, "the empty space beside it is not");
}
