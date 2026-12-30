// Throwing cargo out: the bay without game data first, then a flight with the player's files.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/loot.h"
#include "data/ships.h"
#include "data/texts.h"
#include "game/battle.h"
#include "game/cargo_bay.h"
#include "game/flight_sound.h"
#include "game/hold_list.h"
#include "game/voyage.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {

constexpr bool kEnglish = false;

fl::Bay made_up() {
    fl::Bay bay;
    bay.motion = "sc_open baydoor";
    bay.opens = "door_open";
    bay.closes = "door_close";
    bay.length = 1;
    bay.mouth = {0, -2, 5};
    return bay;
}

// Seconds until a crate leaves, -1 if none does within `most`.
double until_crate(fl::CargoBay& bay, const fl::ShipState& ship, double most, fl::Crate& crate) {
    const double tick = fl::kTick;
    const int ticks = static_cast<int>(most / tick);
    for (int i = 1; i <= ticks; ++i) {
        crate = bay.step(ship);
        if (crate.count) return i * tick;
    }
    return -1;
}

double until_shut(fl::CargoBay& bay, const fl::ShipState& ship, double& told) {
    double t = 0;
    told = -1;
    while (t < 60 && (bay.open() || bay.door() > 0)) {
        bay.step(ship);
        t += fl::kTick;
        if (told < 0 && !bay.open()) told = t;
    }
    return t;
}

bool near_to(double a, double b) {
    return a > b - 0.05 && a < b + 0.05;
}

fl::Image keep(const fl::Scene& scene, const std::string& name) {
    const fl::Image image = fl::render_software(scene, 960, 540);
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/bay-" + name + ".bmp", image);
    return image;
}

size_t changed(const fl::Image& a, const fl::Image& b) {
    size_t count = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) count += a.pixels[i] != b.pixels[i];
    return count;
}

// The ship from below and behind, where the bay is.
fl::Scene from_below(const fl::Asset& ship, const fl::Bay& bay, double door) {
    fl::Vec3 middle;
    float radius = 0;
    fl::model_bounds(ship.model, middle, radius);
    fl::Scene scene;
    const fl::Vec3 eye = bay.mouth + (bay.way + fl::Vec3{0.5f, 0, 0.6f}) * (radius * 0.9f);
    scene.view = fl::look_at(eye, bay.mouth, {0, 0, -1});
    scene.projection = fl::perspective(0.9f, 16.0f / 9, 0.1f, 1000);
    scene.lightings = {fl::grey_lighting(fl::normalize(bay.way + fl::Vec3{0.4f, 0, 0.4f}), 0.4f)};
    scene.background = 0xFF203040u;
    fl::ModelPose pose;
    if (door > 0) pose.motions.push_back({&ship.model.motions.at(bay.motion), door});
    fl::add_model(scene, ship.model, ship.materials, {{}, pose});
    return scene;
}

int count_of(const std::map<std::string, int>& cargo, const std::string& item) {
    const auto found = cargo.find(item);
    return found == cargo.end() ? 0 : found->second;
}

bool among(const std::vector<std::string>& sounds, const std::string& name) {
    return std::find(sounds.begin(), sounds.end(), name) != sounds.end();
}

}  // namespace

RE_TEST(bay_opens_lets_a_crate_out_and_closes) {
    fl::CargoBay bay;
    bay.set(made_up());
    fl::ShipState ship;
    ship.position = {100, 0, 0};
    ship.velocity = {0, 0, -50};
    fl::Crate crate;
    check(until_crate(bay, ship, 1, crate) < 0 && !bay.open(), "nothing happens by itself");
    bay.throw_out("ore", 3);
    check(near_to(until_crate(bay, ship, 10, crate), 1), "the crate waits for the open door");
    check(crate.item == "ore" && crate.count == 3, "one crate with all of it");
    check(fl::length(crate.position - fl::Vec3{100, -2, 5}) < 0.01f, "out of the bay");
    const fl::Vec3 push = crate.velocity - ship.velocity;
    check(push.y <= -7.5f && push.y >= -12.5f && fl::length(push) < 12.6f, "pushed out at 7.5 to 12.5 m/s");
    check(bay.shield_off(), "the shield is off meanwhile");
    double told = 0;
    const double shut = until_shut(bay, ship, told);
    check(near_to(told, 4) && near_to(shut, 5), "four seconds clearance, then the door closes");
    check(!bay.shield_off(), "the shield is back");
    const std::vector<std::string> sounds = bay.take_sounds();
    check(sounds == std::vector<std::string>{"door_open", "cargo_jettison", "door_close"}, "each sound once, in order");
}

RE_TEST(bay_lets_crates_out_one_after_another) {
    fl::CargoBay bay;
    bay.set(made_up());
    fl::Crate crate;
    bay.throw_out("ore", 1);
    bay.throw_out("gold", 2);
    until_crate(bay, {}, 10, crate);
    check(near_to(until_crate(bay, {}, 10, crate), 4) && crate.item == "gold", "the next one four seconds later");
    bay.throw_out("tin", 4);
    std::map<std::string, int> cargo{{"tin", 1}};
    bay.give_back(cargo);
    bay.shut();
    check(cargo["tin"] == 5 && !bay.busy() && !bay.open(), "what has not left stays aboard");
}

RE_TEST(a_ship_without_a_bay_door_throws_out_at_once) {
    fl::CargoBay bay;
    bay.throw_out("ore", 1);
    const fl::Crate crate = bay.step({});
    check(crate.count == 1 && crate.velocity.y < -7, "downwards from the middle");
    check(!bay.shield_off(), "and keeps its shield");
}

RE_TEST(battle_a_lowered_shield_lets_shots_through) {
    fl::ShipSpec spec;
    spec.hull = 100;
    spec.radius = 10;
    spec.shield.capacity = 50;
    fl::ShipSpec armed = spec;
    fl::GunMount mount;
    mount.gun.muzzle_velocity = 500;
    mount.gun.lifetime = 2;
    mount.gun.refire_delay = 10;
    mount.gun.hull_damage = 10;
    armed.guns.push_back(mount);
    for (const bool lowered : {false, true}) {
        fl::Battle battle;
        fl::ShipState away;
        away.position = {0, 0, -200};
        const int victim = battle.add(spec, 1, away), shooter = battle.add(armed, 0, {});
        battle.fly_outside(victim);
        battle.fly_outside(shooter);
        battle.lower_shield(victim, lowered);
        fl::Trigger trigger;
        trigger.fire = true;
        trigger.aim = away.position;
        battle.set_trigger(shooter, trigger);
        for (int i = 0; i < 60; ++i) battle.step();
        const fl::Fighter& hit = *battle.find(victim);
        check(lowered ? hit.hull < 100 && hit.shield == 50 : hit.hull == 100 && hit.shield < 50,
              lowered ? "the hull takes it, the shield keeps its strength" : "the shield takes it");
    }
}

RE_TEST(hold_list_chooses_and_throws_out) {
    fl::HoldList list(kEnglish);
    const std::vector<fl::HoldList::Line> lines{{"ore", "Ore", 3, 1}, {"gold", "Gold", 25, 1}};
    fl::Drop out;
    check(
        !list.press('W', lines, out) && list.press(re::kVkOemMinus, lines, out) && out.item == "ore" && out.count == 1,
        "one of the first, flying keys pass");
    list.press(re::kVkDown, lines, out);
    list.press(re::kVkDelete, lines, out);
    check(out.item == "gold" && out.count == 25, "all of the second");
    out = {};
    list.click({0.30f, 0.23f}, lines, out);
    check(out.count == 0, "a click on the name only chooses");
    list.click({0.66f, 0.23f}, lines, out);
    check(out.item == "ore" && out.count == 3, "ten asked, three there");
    out = {};
    list.click({0.9f, 0.23f}, lines, out);
    check(out.count == 0, "beside the list");
    check(list.press(re::kVkOemMinus, {}, out) && out.count == 0, "an empty hold");
}

// Every ship with a bay has the place in its model, and every ware has a crate to be seen in.
RE_TEST_DATA(data_bays_have_a_place_and_wares_a_crate) {
    const fl::Install install = fl::open_install(game_dir);
    int doors = 0, below = 0;
    for (const char* name : {"li_elite", "li_freighter", "rh_freighter", "co_elite2", "br_elite", "ku_elite"}) {
        const fl::ShipArch arch = fl::find_ship(install, name);
        const fl::Bay bay = fl::bay_of(arch, fl::load_ship_asset(arch)->model);
        std::printf("     %s: %.2f s, mouth %.1f %.1f %.1f, way %.2f %.2f %.2f\n", name, bay.length, bay.mouth.x,
                    bay.mouth.y, bay.mouth.z, bay.way.x, bay.way.y, bay.way.z);
        doors += bay.length > 0;
        below += fl::length(bay.mouth) > 0.1f;
    }
    check(doors == 6 && below == 6, "doors that move and a place in the hull");
    const fl::LootTable table = fl::load_loot_table(install);
    int wares = 0, crates = 0;
    for (const auto& item : table.kinds)
        if (item.second == fl::ItemKind::Commodity) {
            ++wares;
            if (table.crate_of(item.first))
                ++crates;
            else
                std::printf("     no crate: %s\n", item.first.c_str());
        }
    std::printf("     %d of %d wares have a crate\n", crates, wares);
    check(wares > 30 && crates * 10 >= wares * 9, "wares have crates");
}

// The whole way: F7, throw out, the door opens, the crate drifts, the door closes, the tractor beam brings it back.
RE_TEST_DATA(data_voyage_throws_cargo_out_and_takes_it_in_again) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState player = voyage.player();
    player.ship = "li_elite";
    player.cargo = {{"commodity_gold", 12}, {"commodity_water", 3}};
    voyage.set_player(player);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 100; ++i) voyage.advance(0.1);
    fl::observe(voyage);

    voyage.press(re::kVkF7);
    check(voyage.window_open(), "F7 opens the list of the hold");
    fl::Scene listed = voyage.show(16.0f / 9);
    fl::TextCache words([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::Painter painter(listed, words, 960, 540);
    voyage.draw_hud(painter);
    keep(listed, "list");
    voyage.press(re::kVkDelete);
    voyage.press(re::kVkF7);
    check(!voyage.window_open(), "and closes it");
    check(count_of(voyage.player().cargo, "commodity_gold") == 0, "the gold is out of the hold");
    const double length = voyage.bay().bay().length;
    fl::Skirmish& fight = voyage.skirmish();
    std::vector<std::string> sounds;
    double widest = 0, thrown = -1, closed = -1;
    for (int i = 0; i < 400 && closed < 0; ++i) {
        const double at = i * 0.05;
        voyage.advance(0.05);
        for (const std::string& sound : fl::observe(voyage).bay) sounds.push_back(sound);
        widest = std::max(widest, voyage.bay().door());
        if (thrown < 0 && !fight.loot().crates().empty()) {
            thrown = at;
            check(fight.loot().crates()[0].count == 12, "twelve pieces in one crate");
            check(fight.battle().find(fight.player())->shield_lowered, "the shield is off");
        }
        if (thrown >= 0 && at >= thrown + 1 && at < thrown + 1.05) keep(voyage.show(16.0f / 9), "flight");
        if (thrown >= 0 && voyage.bay().door() == 0) closed = at;
    }
    std::printf("     door %.2f s, crate after %.2f s, closed after %.2f s\n", length, thrown, closed);
    check(widest == length && length > 0, "the door was wide open");
    check(thrown >= length - 0.1 && thrown < length + 0.2, "the crate left through the open door");
    check(closed - thrown > length + 3.8 && closed - thrown < length + 4.3, "closed after four seconds and its motion");
    check(!fight.battle().find(fight.player())->shield_lowered, "the shield is back");
    check(among(sounds, "cargo_doors_open") && among(sounds, "cargo_jettison") && among(sounds, "cargo_doors_close"),
          "it is heard");
    voyage.press('B');
    for (int i = 0; i < 300 && !fight.loot().crates().empty(); ++i) voyage.advance(0.1);
    check(count_of(voyage.player().cargo, "commodity_gold") == 12, "the tractor beam brings it back");
}

RE_TEST_DATA(data_what_has_not_left_the_bay_is_saved_and_stays) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState player = voyage.player(), saved;
    player.ship = "li_elite";
    player.cargo = {{"commodity_gold", 5}};
    voyage.set_player(player);
    voyage.on_save([&](const fl::PlayerState& state) { saved = state; });
    voyage.land("Li01_01_Base");
    check(voyage.jettison("commodity_gold", 5) == 0, "not on a base");
    voyage.launch("Li01_01_Base");
    check(voyage.jettison("commodity_gold", 9) == 5 && voyage.jettison("commodity_gold", 1) == 0, "what is there");
    voyage.save();
    check(count_of(saved.cargo, "commodity_gold") == 5, "a save has it all");
    voyage.land("Li01_01_Base");
    check(count_of(voyage.player().cargo, "commodity_gold") == 5, "landing keeps it aboard");
}

// A repair kit used, one thrown out, a missile fired, missiles thrown out: hold, fight and save agree every time.
RE_TEST_DATA(data_kits_and_ammunition_have_one_count) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState player = voyage.player(), saved;
    constexpr const char* kKit = "ge_s_repair_01";
    constexpr const char* kMissile = "missile01_mark01_ammo";
    player.ship = "li_fighter";
    player.equipment = fl::load_mounted(install, "msn02_king");  // a missile launcher among it
    player.cargo = {{kKit, 8}, {kMissile, 20}};
    voyage.set_player(player);
    voyage.on_save([&](const fl::PlayerState& state) { saved = state; });
    voyage.launch("Li01_01_Base");
    const auto fly = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 10); ++i) voyage.advance(0.1);
    };
    fly(5);
    voyage.skirmish().join(voyage.space());
    const auto fighter = [&] { return voyage.skirmish().fight()->find(voyage.skirmish().player()); };
    const auto held = [&](const char* item) { return count_of(voyage.player().cargo, item); };

    voyage.skirmish().battle().heal(voyage.skirmish().player(), -0.3f);
    voyage.press('G');
    const int kits = held(kKit);
    check(kits < 8 && kits > 0 && voyage.skirmish().kits().repairs == kits, "a used kit is gone from both");
    check(voyage.jettison(kKit, 1) == 1, "a repair kit can be thrown out");
    check(held(kKit) == kits - 1 && voyage.skirmish().kits().repairs == kits - 1, "and is gone from both");

    voyage.press('Q');
    fly(0.5);
    check(held(kMissile) == 19 && fighter()->ammo.at(kMissile) == 19,
          "a fired missile leaves the hold: " + std::to_string(held(kMissile)));
    check(voyage.jettison(kMissile, 9) == 9, "missiles can be thrown out");
    check(held(kMissile) == 10 && fighter()->ammo.at(kMissile) == 10, "and the fight has ten");

    fly(15);  // the crates are out
    check(voyage.skirmish().loot().crates().size() == 2, "both are crates in space");
    voyage.save();
    check(count_of(saved.cargo, kKit) == kits - 1 && count_of(saved.cargo, kMissile) == 10, "the save agrees");
    voyage.land("Li01_01_Base");
    check(held(kMissile) == 10 && fighter()->ammo.at(kMissile) == 10, "a base refills no missiles");
    check(held(kKit) == kits - 1 && voyage.skirmish().kits().repairs == kits - 1, "and no kits");

    fl::PlayerState full = saved;
    full.cargo[kMissile] = 20;
    voyage.set_player(full);
    voyage.launch("Li01_01_Base");
    fly(5);
    voyage.skirmish().join(voyage.space());
    voyage.press('Q');
    fly(0.5);
    voyage.set_player(full);  // a load of the same ship and hold: what was fired since is back
    voyage.skirmish().join(voyage.space());
    check(held(kMissile) == 20 && fighter()->ammo.at(kMissile) == 20, "a loaded save has its own count");
}

// The picture of the open bay.
RE_TEST_DATA(data_the_open_bay_is_seen) {
    const fl::Install install = fl::open_install(game_dir);
    for (const char* name : {"li_elite", "li_freighter"}) {
        const fl::ShipArch arch = fl::find_ship(install, name);
        const std::unique_ptr<fl::Asset> ship = fl::load_ship_asset(arch);
        const fl::Bay bay = fl::bay_of(arch, ship->model);
        const fl::Image closed = keep(from_below(*ship, bay, 0), std::string(name) + "-closed");
        const fl::Image open = keep(from_below(*ship, bay, bay.length), std::string(name) + "-open");
        check(changed(closed, open) > 500, std::string(name) + ": the open bay is seen");
    }
}
