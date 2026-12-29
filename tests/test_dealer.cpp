// The equipment dealer and the ship dealer: the rules with a made-up shop, the screen with made-up names, then the
// dealers of the game's own bases and a bought gun in flight.
#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "core/text.h"
#include "data/combat_data.h"
#include "data/dealer.h"
#include "data/install.h"
#include "data/loot.h"
#include "data/save.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/dealer.h"
#include "game/flight_sound.h"
#include "game/outfit.h"
#include "game/voyage.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {
constexpr bool kEnglish = false, kGerman = true;

constexpr int kRightButton = 0x02;

// A made-up shop: two guns, two drives, repair kits, a launcher with missiles, a small ship and a big one.
fl::Catalog shop() {
    fl::Catalog catalog;
    const std::vector<fl::Gear> gear = {
        {"gun_a", "Test Blaster", "gun", "hp_gun_special_1", false, 100, 0, "", 0},
        {"gun_b", "Test Cannon", "gun", "hp_gun_special_2", false, 300, 0, "", 0},
        {"drive_a", "Old Drive", "engine", "", true, 200, 0, "", 0},
        {"drive_b", "New Drive", "engine", "", true, 500, 0, "", 0},
        {"kit", "Test Kit", "repairkit", "", false, 10, 1, "", 0},
        {"launcher", "Test Launcher", "gun", "hp_gun_special_1", false, 50, 0, "rocket", 5},
        {"rocket", "Test Rocket", "munition", "", false, 5, 0, "", 0},
    };
    for (const fl::Gear& piece : gear) catalog.gear[piece.nickname] = piece;
    catalog.hulls["small"] = {
        "small", "Test Dart",
        1000,    6,
        0,       3,
        0,       {{"hpweapon01", {"hp_gun_special_1"}}, {"hpweapon02", {"hp_gun_special_1", "hp_gun_special_2"}}}};
    catalog.hulls["big"] = {"big", "Test Hauler", 5000, 40, 2, 0, 0, {{"hpweapon01", {"hp_gun_special_1"}}}};
    catalog.packages["small_package"] = {"small_package", "small", {{"drive_a", ""}}, {}};
    catalog.packages["big_package"] = {"big_package", "big", {{"drive_b", ""}}, {{"kit", 2}}};
    return catalog;
}

const std::vector<fl::GearOffer> gear_offers = {{"gun_a", 100, 0, -1, true},   {"gun_b", 300, 2, -1, true},
                                                {"drive_b", 500, 0, -1, true}, {"kit", 10, 0, -1, true},
                                                {"launcher", 50, 0, -1, true}, {"rocket", 5, 0, -1, false}};
const std::vector<fl::ShipOffer> ship_offers = {{"small_package", 1200, 0, -1, true},
                                                {"big_package", 5800, 0, -1, true}};

fl::PlayerState pilot() {
    fl::PlayerState player;
    player.money = 2000;
    player.ship = "small";
    player.equipment = {{"drive_a", ""}};
    return player;
}

}  // namespace

RE_TEST(dealer_buying_needs_money_rank_room_and_limits) {
    const fl::Catalog catalog = shop();
    fl::PlayerState player = pilot();
    check(fl::buy_gear(player, catalog, gear_offers, {"gun_a", 1}) == fl::Refusal::None && player.money == 1900 &&
              player.cargo["gun_a"] == 1,
          "a gun goes into the hold");
    check(fl::buy_gear(player, catalog, gear_offers, {"gun_b", 1}) == fl::Refusal::Rank && player.money == 1900,
          "the level asks first");
    check(fl::buy_gear(player, catalog, gear_offers, {"rocket", 1}) == fl::Refusal::Unknown, "a base that only buys");
    check(fl::buy_gear(player, catalog, gear_offers, {"nothing", 1}) == fl::Refusal::Unknown, "what is not listed");
    player.rank = 2;
    check(fl::buy_gear(player, catalog, gear_offers, {"gun_b", 1}) == fl::Refusal::None, "with the rank it works");
    player.money = 50;
    check(fl::buy_gear(player, catalog, gear_offers, {"gun_a", 1}) == fl::Refusal::Money && player.cargo["gun_a"] == 1,
          "no money, nothing changes");
    player.money = 100000;
    check(fl::buy_gear(player, catalog, gear_offers, {"kit", 100}) == fl::Refusal::None && player.cargo["kit"] == 3,
          "the ship carries three kits");
    check(fl::buy_gear(player, catalog, gear_offers, {"kit", 1}) == fl::Refusal::Limit, "and no more");
    player.cargo["kit"] = 5;  // tractored in
    check(fl::buy_gear(player, catalog, gear_offers, {"kit", 1}) == fl::Refusal::Limit, "over the limit none either");
    player.cargo["kit"] = 3;
    check(fl::buy_gear(player, catalog, gear_offers, {"launcher", 2}) == fl::Refusal::None &&
              player.cargo["rocket"] == 10,
          "the missiles come with the launcher");
}

RE_TEST(dealer_hold_is_the_limit_for_what_has_volume) {
    const fl::Catalog catalog = shop();
    fl::PlayerState player = pilot();
    player.cargo["gold"] = 0;
    fl::Catalog heavy = shop();
    heavy.gear["gold"] = {"gold", "Test Gold", "commodity", "", false, 10, 2, "", 0};
    player.cargo["gold"] = 2;
    // Named: gcc 16 takes a temporary list here for a dangling pointer.
    const std::vector<fl::GearOffer> kits{{"kit", 10, 0, -1, true}};
    check(fl::buy_gear(player, heavy, kits, {"kit", 5}) == fl::Refusal::None && player.cargo["kit"] == 2,
          "of six units four are taken by the gold, two are left");
    check(fl::buy_gear(player, heavy, kits, {"kit", 1}) == fl::Refusal::Room, "then it is full");
}

RE_TEST(dealer_selling_gives_three_tenths_for_what_was_owned) {
    const fl::Catalog catalog = shop();
    fl::PlayerState player = pilot();
    player.cargo["gun_a"] = 2;
    player.cargo["gun_b"] = 1;
    check(fl::sell_gear(player, catalog, gear_offers, {"gun_a", 5}) == fl::Refusal::None && player.money == 2060 &&
              !player.cargo.count("gun_a"),
          "all there is, three tenths of the price of the list each");
    check(fl::sell_gear(player, catalog, gear_offers, {"gun_a", 1}) == fl::Refusal::Missing, "nothing left");
    check(fl::sell_gear(player, catalog, {}, {"gun_b", 1}) == fl::Refusal::None && player.money == 2150,
          "a base that does not list it takes it at the plain price");
    player.cargo["gun_a"] = 2;
    constexpr int kFresh = 1;
    check(
        fl::sell_gear(player, catalog, gear_offers, {"gun_a", 2, kFresh}) == fl::Refusal::None && player.money == 2280,
        "the one just bought at the full price, the other at three tenths");
}

RE_TEST(dealer_takes_back_what_was_just_bought) {
    const fl::Catalog catalog = shop();
    fl::Dealer::Stock stock;
    stock.gear = gear_offers;
    fl::PlayerState player = pilot();
    player.cargo["gun_a"] = 1;
    fl::Dealer dealer(catalog, stock, kEnglish);
    check(dealer.press(re::kVkAdd, player) && player.money == 1900, "a gun bought");
    check(dealer.press(re::kVkSubtract, player) && player.money == 2000,
          "given back in the same visit, at the full price");
    check(dealer.press(re::kVkSubtract, player) && player.money == 2030 && !player.cargo.count("gun_a"),
          "the old one is used");
}

RE_TEST(dealer_mounting_follows_the_type_of_the_hardpoint) {
    const fl::Catalog catalog = shop();
    fl::PlayerState player = pilot();
    player.cargo = {{"gun_a", 1}, {"gun_b", 1}, {"drive_b", 1}};
    check(fl::mount_gear(player, catalog, {"gun_b", 1}, "HpWeapon01") == fl::Refusal::Type, "gun b does not fit there");
    check(fl::mount_gear(player, catalog, {"gun_a", 1}, "HpNothing") == fl::Refusal::Hardpoint, "no such hardpoint");
    check(fl::mount_gear(player, catalog, {"kit", 1}, "HpWeapon01") == fl::Refusal::Missing, "not in the hold");
    check(fl::mount_gear(player, catalog, {"gun_a", 1}, "HpWeapon01") == fl::Refusal::None &&
              !player.cargo.count("gun_a"),
          "gun a on the first hardpoint");
    check(fl::mount_gear(player, catalog, {"gun_b", 1}, "HpWeapon02") == fl::Refusal::None, "gun b on the second");
    player.cargo["gun_a"] = 1;
    check(
        fl::mount_gear(player, catalog, {"gun_a", 1}, "hpweapon02") == fl::Refusal::None && player.cargo["gun_b"] == 1,
        "a piece in the way goes back to the hold");
    check(fl::mount_gear(player, catalog, {"drive_b", 1}, "") == fl::Refusal::None && player.cargo["drive_a"] == 1,
          "a new drive replaces the old one");
    check(std::count_if(player.equipment.begin(), player.equipment.end(),
                        [](const fl::Mounted& m) { return m.item.rfind("drive", 0) == 0; }) == 1,
          "one drive on board");
    check(fl::unmount_gear(player, "HpWeapon01") == fl::Refusal::None && player.cargo["gun_a"] == 1, "taken off again");
    check(fl::unmount_gear(player, "HpWeapon01") == fl::Refusal::Missing, "nothing there now");
    std::string place;
    check(fl::place_for(player, catalog, "gun_a", place) && place == "hpweapon01", "a free hardpoint comes first");
    check(!fl::place_for(player, catalog, "kit", place), "a kit goes nowhere");
}

RE_TEST(dealer_ship_takes_the_old_one_in_part_payment) {
    const fl::Catalog catalog = shop();
    fl::PlayerState player = pilot();
    check(fl::ship_worth(player, catalog) == 860, "0.8 of the hull and 0.3 of the drive");
    player.money = 5000;
    check(fl::buy_ship(player, catalog, ship_offers, "big_package") == fl::Refusal::None, "the big ship");
    check(player.money == 5000 - (5800 - 860) && player.ship == "big", "the old one is counted against it");
    check(player.equipment.size() == 1 && player.equipment[0].item == "drive_b" && player.cargo["kit"] == 2,
          "it comes as the package says");
    player.money = 100;
    check(fl::buy_ship(player, catalog, ship_offers, "small_package") == fl::Refusal::None && player.ship == "small",
          "selling down pays the difference");
    check(player.money > 100, "and gives money back");
    check(fl::buy_ship(player, catalog, ship_offers, "nothing") == fl::Refusal::Unknown, "an unknown ship");
    player.money = 1;
    check(fl::buy_ship(player, catalog, ship_offers, "big_package") == fl::Refusal::Money, "too little money");
}

// freelancer.exe 0x004b39b0: damage times hit points times 0.33, cut off, at least 1.
RE_TEST(dealer_repair_costs_by_the_damage) {
    fl::Catalog catalog = shop();
    catalog.hulls["small"].hit_points = 1000;
    fl::PlayerState player = pilot();
    check(fl::repair_price(player, catalog) == 0, "a whole ship costs nothing");
    player.hull = 0.9999f;
    check(fl::repair_price(player, catalog) == 1, "a scratch costs a credit");
    player.hull = 0.5f;
    check(fl::repair_price(player, catalog) == 165, "half of 1000 hit points at 0.33");
    check(fl::ship_worth(player, catalog) == 460, "damage takes from the hull's part of the trade-in");
    player.money = 164;
    check(fl::repair_hull(player, catalog) == fl::Refusal::Money && player.hull == 0.5f && player.money == 164,
          "no part of the hull is repaired for less");
    player.money = 200;
    check(fl::repair_hull(player, catalog) == fl::Refusal::None && player.hull == 1 && player.money == 35, "paid");
    player.hull = 0.5f;
    player.money = 10000;
    check(fl::buy_ship(player, catalog, ship_offers, "big_package") == fl::Refusal::None && player.hull == 1,
          "a new ship is whole");
}

// common.dll MAX_PLAYER_AMMO: 50 of one kind, bought, thrown in with a launcher or picked up.
RE_TEST(dealer_ammunition_ends_at_fifty) {
    const fl::Catalog catalog = shop();
    const std::vector<fl::GearOffer> offers = {{"rocket", 5, 0, -1, true}, {"launcher", 50, 0, -1, true}};
    fl::PlayerState player = pilot();
    check(fl::buy_gear(player, catalog, offers, {"rocket", 80}) == fl::Refusal::None && player.cargo["rocket"] == 50,
          "50 rockets");
    check(player.money == 2000 - 250, "and only those are paid");
    check(fl::buy_gear(player, catalog, offers, {"rocket", 1}) == fl::Refusal::Limit, "no more");
    player.cargo["rocket"] = 48;
    check(fl::buy_gear(player, catalog, offers, {"launcher", 1}) == fl::Refusal::None && player.cargo["rocket"] == 50,
          "a launcher's own rockets fill up to the limit");
    fl::LootTable table;
    table.kinds["rocket"] = fl::ItemKind::Ammunition;
    player.cargo["rocket"] = 45;
    check(fl::stow({player.cargo, 100}, table, "rocket", 20) == 5 && player.cargo["rocket"] == 50, "loot too");
}

// Damage and what was fired are still there after landing; the room's repair button makes the hull whole for money.
RE_TEST_DATA(data_damage_stays_at_a_base_until_paid) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState player = voyage.player();
    player.money = 10000;
    player.equipment.push_back({"ge_s_cm_01", "hpcm01"});  // the mission loadout has no dropper
    player.cargo["ge_s_cm_01_ammo"] = 20;
    voyage.set_player(player);
    fl::PlayerState file;
    voyage.on_save([&](const fl::PlayerState& state) { file = state; });
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 35; ++i) voyage.advance(0.1);
    voyage.skirmish().join(voyage.space());
    voyage.skirmish().battle().heal(voyage.skirmish().player(), -0.5f);
    voyage.press('C');
    for (int i = 0; i < 20; ++i) voyage.advance(0.1);
    const float hull = voyage.player().hull;
    check(hull > 0.4f && hull < 0.6f, "half the hull is left: " + std::to_string(hull));
    check(voyage.player().cargo.at("ge_s_cm_01_ammo") == 19, "a countermeasure is gone from the hold");
    voyage.land("Li01_01_Base");
    check(voyage.player().hull == hull && file.hull == hull, "a base does not repair, and the save keeps it");
    check(voyage.player().cargo.at("ge_s_cm_01_ammo") == 19, "nor does it fill up the countermeasures");

    voyage.enter_room("Equipment");
    check(voyage.visit() != nullptr, "on the base");
    const auto button = [&] {
        const std::vector<std::string> buttons = voyage.visit()->buttons();
        const auto found = std::find(buttons.begin(), buttons.end(), "!repair");
        return found == buttons.end() ? -1 : static_cast<int>(found - buttons.begin());
    };
    check(button() >= 0, "the equipment dealer's room repairs");
    if (button() < 0) return;
    const int price = fl::repair_price(voyage.player(), catalog);
    voyage.press('1' + button());
    check(price > 0 && voyage.player().money == 10000 - price, "paid " + std::to_string(price));
    check(voyage.player().hull == 1 && file.hull == 1 && button() < 0, "whole, saved, and no button left");
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 20; ++i) voyage.advance(0.1);
    voyage.skirmish().join(voyage.space());
    const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
    check(own && own->hull == own->spec.hull, "and so is the ship in space");
}

RE_TEST(dealer_ship_sells_the_kits_the_new_one_has_no_room_for) {
    const fl::Catalog catalog = shop();
    fl::PlayerState player = pilot();
    player.ship = "big";
    player.money = 0;
    player.cargo["kit"] = 5;
    check(fl::buy_ship(player, catalog, ship_offers, "small_package") == fl::Refusal::None && player.cargo["kit"] == 3,
          "the small ship carries three");
    check(player.money == 4000 + 60 - 1200 + 2 * 10, "two are sold at their full price");
}

RE_TEST(dealer_ship_must_hold_what_is_in_the_hold) {
    fl::Catalog catalog = shop();
    catalog.gear["ore"] = {"ore", "Test Ore", "commodity", "", false, 1, 1, "", 0};
    fl::PlayerState player = pilot();
    player.money = 100000;
    player.cargo["ore"] = 20;
    check(fl::buy_ship(player, catalog, ship_offers, "small_package") == fl::Refusal::Room && player.ship == "small",
          "twenty units do not fit a hold of six");
    player.cargo["ore"] = 2;
    check(fl::buy_ship(player, catalog, ship_offers, "big_package") == fl::Refusal::None && player.cargo["ore"] == 2,
          "the hold stays with the player");
}

RE_TEST(dealer_save_keeps_rank_and_equipment) {
    fl::PlayerState player = pilot();
    player.rank = 3;
    player.equipment.push_back({"gun_a", "hpweapon01"});
    const std::string text = fl::player_text(player);
    const fl::PlayerState back = fl::parse_player(fl::Bytes(text.begin(), text.end()));
    check(back.rank == 3 && back.equipment.size() == 2, "rank and two pieces");
    check(back.equipment[0].item == "drive_a" && back.equipment[0].hardpoint.empty() &&
              back.equipment[1].item == "gun_a" && back.equipment[1].hardpoint == "hpweapon01",
          "inside and on a hardpoint");
}

RE_TEST(dealer_screen_buys_mounts_and_sells_with_keys) {
    const fl::Catalog catalog = shop();
    fl::Dealer::Stock stock;
    stock.gear = gear_offers;
    fl::Dealer dealer(catalog, stock, kEnglish);
    fl::PlayerState player = pilot();
    check(dealer.press(re::kVkAdd, player) && player.cargo["gun_a"] == 1 && player.money == 1900,
          "plus buys the chosen");
    check(dealer.press(re::kVkPrior, player) && player.cargo["gun_a"] == 11 && player.money == 900, "page up buys ten");
    check(dealer.press(re::kVkSubtract, player) && player.cargo["gun_a"] == 10, "minus sells one");
    check(dealer.press(re::kVkTab, player), "tab changes the list");
    check(dealer.press(re::kVkDown, player) && dealer.press(re::kVkDown, player), "down moves along the ship");
    // Rows of the ship: the drive, the two hardpoints, the gun in the hold.
    check(dealer.press(re::kVkAdd, player) && dealer.message().empty(), "a row that is no piece does nothing");
    for (int i = 0; i < 8; ++i) dealer.press(re::kVkDown, player);
    check(!dealer.press('X', player), "other keys are left to the room");
    // Going down to the gun in the hold and mounting it.
    for (int i = 0; i < 4; ++i) {
        if (dealer.press(re::kVkAdd, player) && player.equipment.size() > 1) break;
        dealer.press(re::kVkDown, player);
    }
    check(player.equipment.size() == 2, "plus on a piece in the hold mounts it");
    check(!dealer.click({0.9f, 0.5f}, player), "a click beside the lists is left to the room");
}

RE_TEST(dealer_ship_screen_buys_the_chosen_ship) {
    const fl::Catalog catalog = shop();
    fl::Dealer::Stock stock;
    stock.kind = fl::Dealer::Kind::Ships;
    stock.ships = ship_offers;
    fl::Dealer dealer(catalog, stock, kGerman);
    fl::PlayerState player = pilot();
    player.money = 5040;
    check(dealer.press(re::kVkDown, player) && dealer.chosen() == 1, "down chooses the second ship");
    check(dealer.press(re::kVkAdd, player) && player.ship == "big" && player.money == 100, "plus buys it");
    check(dealer.press(re::kVkAdd, player) && !dealer.message().empty() && player.money == 100,
          "buying it again is a trade, and the money is too short");
}

// Our own screen with made-up names; with FREELANCER_PICTURES=<folder> the pictures are written there.
RE_TEST(dealer_screens_are_drawn) {
    const fl::Catalog catalog = shop();
    fl::TextCache cache([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::PlayerState player = pilot();
    player.equipment.push_back({"gun_a", "hpweapon01"});
    player.cargo = {{"gun_b", 1}, {"kit", 2}};
    fl::Dealer::Stock gear;
    gear.gear = gear_offers;
    fl::Dealer::Stock ships;
    ships.kind = fl::Dealer::Kind::Ships;
    ships.ships = ship_offers;
    const char* folder = std::getenv("FREELANCER_PICTURES");
    const struct {
        const char* name;
        const fl::Dealer::Stock* stock;
    } screens[] = {{"dealer-equipment", &gear}, {"dealer-ships", &ships}};
    fl::Scene empty;
    const fl::Painter nothing(empty, cache, 1280, 720);
    const fl::Image blank = fl::render_software(empty, 1280, 720);
    for (const auto& screen : screens) {
        const fl::Dealer dealer(catalog, *screen.stock, kEnglish);
        fl::Scene scene;
        fl::Painter painter(scene, cache, 1280, 720);
        dealer.draw(painter, player);
        const fl::Image picture = fl::render_software(scene, 1280, 720);
        check(picture.pixels != blank.pixels, std::string(screen.name) + " shows something");
        if (folder) fl::write_bmp(std::string(folder) + "/" + screen.name + ".bmp", picture);
    }
    check(cache.size() > 10, "with the names of the made-up goods");
}

namespace {

// What a base lists, and the catalog it is made from: the first real base, then all of them.
struct Shops {
    fl::Install install;
    fl::Texts texts;
    fl::Catalog catalog;
};

}  // namespace

RE_TEST_DATA(data_catalog_knows_ships_hardpoints_and_prices) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Catalog catalog = fl::load_catalog(install, fl::load_texts(install));
    const fl::Hull* start = catalog.hull("ge_fighter");
    check(start && start->hold > 0 && !start->slots.empty() && start->price > 0 && !start->name.empty(),
          "the starting ship has hold, hardpoints, a price and a name");
    const fl::Gear* gun = catalog.find("li_gun01_mark01");
    check(gun && gun->kind == "gun" && gun->price > 0 && !gun->fits.empty() && !gun->name.empty(), "a gun");
    const fl::Gear* engine = catalog.find("ge_gf1_engine_01");
    check(engine && engine->inside, "an engine mounts inside");
    if (!start || !gun) return;
    check(catalog.packages.size() > 20 && catalog.gear.size() > 500, "the packages and the pieces");
    int priced = 0, mountable = 0;
    for (const auto& entry : catalog.packages) {
        const fl::Package& package = entry.second;
        priced += catalog.hull(package.ship) != nullptr && catalog.package_price(package) > 0;
        mountable += !package.fittings.empty();
    }
    check(priced == static_cast<int>(catalog.packages.size()), "every package has a hull and a price");
    check(mountable == priced, "and comes with equipment");
    const std::vector<fl::Slot>& slots = start->slots;
    const auto first =
        std::find_if(slots.begin(), slots.end(), [](const fl::Slot& s) { return s.hardpoint == "hpweapon01"; });
    check(first != slots.end() &&
              std::find(first->accepts.begin(), first->accepts.end(), gun->fits) != first->accepts.end(),
          "the starting gun fits the first weapon hardpoint");
}

RE_TEST_DATA(data_every_base_lists_its_dealers_goods) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Catalog catalog = fl::load_catalog(install, fl::load_texts(install));
    int bases = 0, with_gear = 0, with_ships = 0, gear = 0, ships = 0, broken = 0;
    for (const auto& base : fl::load_bases(install)) {
        ++bases;
        const std::vector<fl::GearOffer> offers = fl::load_gear_offers(install, catalog, base.first);
        const std::vector<fl::ShipOffer> hulls = fl::load_ship_offers(install, catalog, base.first);
        with_gear += !offers.empty();
        with_ships += !hulls.empty();
        for (const fl::GearOffer& offer : offers) {
            gear += offer.sold;
            broken += offer.price <= 0 || catalog.find(offer.nickname) == nullptr;
        }
        for (const fl::ShipOffer& offer : hulls) {
            ships += offer.sold;
            broken += offer.price <= 0 || catalog.packages.count(offer.package) != 1;
        }
    }
    std::printf("     %d bases, %d sell equipment (%d offers), %d sell ships (%d offers)\n", bases, with_gear, gear,
                with_ships, ships);
    check(broken == 0, "every offer is priced and known");
    check(with_gear > 20 && with_ships > 5 && gear > 200 && ships > 20, "many bases have goods");
}

// A gun bought and mounted at a base of the first system shoots in flight, and the ship of the fight is the one fitted.
RE_TEST_DATA(data_a_bought_gun_shoots_in_flight) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    const std::vector<fl::GearOffer> offers = fl::load_gear_offers(install, catalog, "Li01_01_Base");
    const std::map<std::string, fl::GunArch> guns = fl::load_guns(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.enter_room("Equipment");
    check(voyage.dealer() && voyage.dealer()->kind() == fl::Dealer::Kind::Equipment, "the equipment dealer is a room");
    const int money = voyage.player().money;
    voyage.press(re::kVkAdd);
    check(voyage.player().money < money || !voyage.dealer()->message().empty(), "a key at the counter buys or says no");

    const fl::Hull* hull = catalog.hull(voyage.player().ship);
    const std::string old_gun = "li_gun01_mark01";
    const fl::Gear* old = catalog.find(old_gun);
    const fl::GearOffer* found = nullptr;
    for (const fl::GearOffer& offer : offers) {
        const fl::Gear* gear = catalog.find(offer.nickname);
        if (offer.sold && offer.rank <= fl::player_level(voyage.player()) && gear && gear->kind == "gun" &&
            gear->fits == old->fits && gear->nickname != old_gun && gear->price > 0 &&
            !guns.at(gear->nickname).needs_ammo)
            found = &offer;
    }
    check(hull && found, "Manhattan sells another gun for the first weapon hardpoint");
    if (!hull || !found) return;
    fl::PlayerState player = voyage.player();
    player.money = 1000000;
    check(fl::buy_gear(player, catalog, offers, {found->nickname, 1}) == fl::Refusal::None, "bought");
    check(fl::mount_gear(player, catalog, {found->nickname, 1}, "HpWeapon01") == fl::Refusal::None, "and mounted");
    check(player.cargo[old_gun] >= 1, "the old gun lies in the hold");
    voyage.set_player(player);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    voyage.press(kRightButton);
    for (int i = 0; i < 8; ++i) voyage.advance(0.1);
    const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
    check(own && own->spec.guns.size() == 2, "two guns in the fight");
    const fl::FlightState heard = fl::observe(voyage);
    check(std::find(heard.guns.fired.begin(), heard.guns.fired.end(), found->nickname) != heard.guns.fired.end(),
          "the bought gun is heard: " + found->nickname);
    check(own && std::any_of(own->spec.guns.begin(), own->spec.guns.end(),
                             [&](const fl::GunMount& mount) { return mount.weapon == found->nickname; }),
          "it is one of the guns of the ship");
}

// A ship bought at a base flies: its hold, its model and its thrust are those of the new hull.
RE_TEST_DATA(data_a_bought_ship_flies) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    fl::Voyage voyage(install, texts, kEnglish);
    const std::string base = "Li01_01_Base";
    const std::vector<fl::ShipOffer> offers = fl::load_ship_offers(install, catalog, base);
    const fl::ShipOffer* found = nullptr;
    for (const fl::ShipOffer& offer : offers) {
        const auto package = catalog.packages.find(offer.package);
        if (offer.sold && offer.rank <= 1 && package != catalog.packages.end() &&
            !fl::same_name(package->second.ship, "ge_fighter") && catalog.hull(package->second.ship)->hold > 0)
            found = &offer;
    }
    check(found != nullptr, "Manhattan sells a ship besides the starter");
    if (!found) return;
    fl::PlayerState player = voyage.player();
    player.money = 10000000;
    player.rank = 1;  // a new game has 0, the story raises it after its first mission
    check(fl::buy_ship(player, catalog, offers, found->package) == fl::Refusal::None, "bought");
    const fl::Package& package = catalog.packages.at(found->package);
    voyage.launch(base);
    voyage.set_player(player);
    check(fl::same_name(voyage.player().ship, package.ship), "the voyage has the ship");
    check(voyage.space().stats().hold == catalog.hull(package.ship)->hold, "and its hold");
    for (int i = 0; i < 50; ++i) voyage.advance(0.1);
    check(!voyage.show(16.0f / 9).draws.empty(), "its model is drawn");
    voyage.press(kRightButton);
    for (int i = 0; i < 5; ++i) voyage.advance(0.1);
    check(voyage.skirmish().battle().find(voyage.skirmish().player()) != nullptr, "and it is in the fight");
}
