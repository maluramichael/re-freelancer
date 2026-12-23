// Loot: what a wreck drops by the rules of the file, the crates drifting, the tractor beam and the hold. Made-up tables
// first, then what the player's files say.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/bmp.h"
#include "core/text.h"
#include "data/combat_data.h"
#include "data/install.h"
#include "data/loot.h"
#include "data/texts.h"
#include "game/loot.h"
#include "game/skirmish.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {
constexpr bool kEnglish = false;

fl::LootTable made_up() {
    fl::LootTable table;
    table.kinds = {
        {"gun", fl::ItemKind::Equipment}, {"ore", fl::ItemKind::Commodity}, {"junk", fl::ItemKind::Equipment}};
    table.lootable = {"gun"};
    table.volumes = {{"gun", 1.0f}, {"ore", 2.0f}};
    table.rules = {{"gun", {100.0f, 3, 2}}, {"ore", {100.0f, 5, 5}}, {"junk", {100.0f, 1, 1}}};
    table.phantoms = {{"ore", 3, 5, 100.0f, 1, 1}};
    return table;
}

int count_of(const std::vector<fl::Drop>& drops, const std::string& item) {
    for (const fl::Drop& drop : drops)
        if (drop.item == item) return drop.count;
    return 0;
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

RE_TEST(dice_repeat_and_stay_in_range) {
    fl::Dice a(7), b(7), c(8);
    bool same = true, differs = false, inside = true;
    for (int i = 0; i < 100; ++i) {
        const float x = a.next();
        same = same && x == b.next();
        differs = differs || x != c.next();
        inside = inside && x >= 0 && x < 1;
    }
    check(same && differs && inside, "the same seed gives the same numbers in [0, 1)");
    fl::Dice dice(3);
    int low = 9, high = 0;
    for (int i = 0; i < 200; ++i) {
        const int n = dice.between(4, 2);
        low = std::min(low, n);
        high = std::max(high, n);
    }
    check(low == 2 && high == 4, "between takes its ends in either order");
}

RE_TEST(wreck_drops_follow_the_rules) {
    const fl::LootTable table = made_up();
    fl::Dice dice(1);
    // Never more than carried, only what is lootable, phantoms by the level of the pilot.
    const std::vector<fl::Drop> drops =
        fl::roll_drops(table, {{"gun", 1}, {"ore", 3}, {"junk", 1}, {"none", 1}}, 4, dice);
    check(count_of(drops, "gun") == 1, "one gun carried, one gun dropped");
    check(count_of(drops, "ore") == 3 + 1, "3 ore carried (5 allowed) and one phantom at level 4");
    check(count_of(drops, "junk") == 0 && count_of(drops, "none") == 0, "not lootable and unknown things stay");
    dice = fl::Dice(1);
    check(count_of(fl::roll_drops(table, {}, 2, dice), "ore") == 0, "no phantom below its level range");
    dice = fl::Dice(1);
    check(count_of(fl::roll_drops(table, {}, 6, dice), "ore") == 0, "and none above it");
    // A rule of 0 percent never drops, one of 50 does about half of the time.
    fl::LootTable half = made_up();
    half.rules["gun"] = {50.0f, 1, 1};
    half.rules["ore"] = {0.0f, 1, 1};
    half.phantoms.clear();
    int guns = 0, ores = 0;
    for (std::uint32_t seed = 1; seed <= 400; ++seed) {
        fl::Dice roll(seed * 7919);
        const std::vector<fl::Drop> some = fl::roll_drops(half, {{"gun", 1}, {"ore", 1}}, 1, roll);
        guns += count_of(some, "gun");
        ores += count_of(some, "ore");
    }
    check(guns > 140 && guns < 260 && ores == 0, "percent chance is kept");
    // The same wreck with the same seed leaves the same things.
    fl::Dice one(5), two(5);
    const auto first = fl::roll_drops(half, {{"gun", 1}}, 1, one), second = fl::roll_drops(half, {{"gun", 1}}, 1, two);
    check(first.size() == second.size(), "repeatable");
}

RE_TEST(hold_takes_loot_as_far_as_it_has_room) {
    const fl::LootTable table = made_up();
    std::map<std::string, int> cargo;
    check(fl::stow({cargo, 5}, table, "ore", 4) == 2 && cargo["ore"] == 2, "two ore of volume 2 into 5 units");
    check(fl::stow({cargo, 5}, table, "ore", 1) == 0, "no room left");
    check(fl::stow({cargo, 5}, table, "GUN", 3) == 1 && cargo["gun"] == 1,
          "a gun of volume 1 takes one unit, any case");
    check(fl::cargo_volume(cargo, table) == 5, "the hold is full");
    check(fl::stow({cargo, 100}, table, "gun", 1) == 1 && cargo["gun"] == 2, "a larger hold takes more");
}

RE_TEST(tractor_pulls_the_nearest_crate_and_the_hold_decides) {
    const fl::LootTable table = made_up();
    fl::LootField field;
    field.spawn("ore", 1, {0, 0, -400}, {});
    field.spawn("gun", 1, {0, 0, -100}, {});
    field.spawn("gun", 1, {0, 0, -3000}, {});
    check(field.tractor(table, {{}, 1500, 10}, fl::Grab::Nearest) == 1, "one crate, the nearest");
    check(field.crates()[1].pulled && !field.crates()[0].pulled, "the gun at 100 m");
    fl::LootField second;
    second.spawn("ore", 1, {0, 0, -400}, {});
    second.spawn("gun", 1, {0, 0, -100}, {});
    second.spawn("gun", 1, {0, 0, -3000}, {});
    check(second.tractor(table, {{}, 1500, 1}, fl::Grab::All) == 1 && second.crates()[1].pulled &&
              !second.crates()[0].pulled,
          "all in reach, but only what fits: the ore of volume 2 stays");
    std::vector<fl::Pickup> got;
    for (int i = 0; i < 600 && got.empty(); ++i) got = second.step({}, 25, 1500);
    check(got.size() == 1 && got[0].item == "gun", "the crate arrives and is picked up");
    check(second.crates().size() == 2, "the others stay");
    // A crate beyond the reach is let go again.
    fl::LootField distant;
    distant.spawn("gun", 1, {0, 0, -1400}, {});
    distant.tractor(table, {{}, 1500, 10}, fl::Grab::All);
    distant.step({0, 0, 5000}, 25, 1500);
    check(!distant.crates()[0].pulled, "the beam loses a crate that is out of its reach");
    // Free crates come to rest.
    fl::LootField drift;
    drift.spawn("gun", 1, {}, {10, 0, 0});
    for (int i = 0; i < 3600; ++i) drift.step({0, 0, 9000}, 25, 100);
    check(!drift.crates().empty() && fl::length(drift.crates()[0].velocity) < 1, "drifting crates slow down");
}

RE_TEST_DATA(data_loot_files) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::LootTable table = fl::load_loot_table(install);
    check(table.rules.size() == 434, "434 [mLootProps] sections");
    check(table.phantoms.size() == 124, "124 [PhantomLoot] sections");
    int known = 0, crated = 0, lootable_ruled = 0, wrong = 0;
    for (const auto& rule : table.rules) {
        known += table.kinds.count(rule.first) > 0;
        crated += table.crate_of(rule.first) != nullptr;
        lootable_ruled += table.lootable.count(rule.first) > 0;
        wrong += rule.second.percent < 0 || rule.second.percent > 100 || rule.second.most < rule.second.fewest;
    }
    check(wrong == 0, "every rule has a chance of 0 to 100 and a count range");
    re::test::progress("loot_rules_with_item", known, static_cast<int>(table.rules.size()));
    re::test::progress("loot_rules_with_crate", crated, static_cast<int>(table.rules.size()));
    std::printf("     %d rules name a known item, %d have a crate, %d are lootable, %zu items are lootable\n", known,
                crated, lootable_ruled, table.lootable.size());
    check(known >= 430, "nearly every rule names an item of the equipment files");
    check(table.crates.size() == 29, "29 [LootCrate] sections");
    int models = 0;
    for (const auto& crate : table.crates) models += !crate.second.model.empty();
    check(models == 29, "all crates have a model file");
    wrong = 0;
    for (const fl::PhantomRule& phantom : table.phantoms)
        wrong += phantom.level_low > phantom.level_high || phantom.fewest > phantom.most ||
                 table.kinds.count(phantom.item) == 0;
    check(wrong == 0, "every phantom has levels, counts and an item");
    const std::map<std::string, int> levels = fl::load_pilot_levels(install);
    check(levels.size() > 100 && levels.at("fc_lr_pi_fighter_loadout01") == 1, "the pilots' levels, d1 to d25");
    const int top = std::max_element(levels.begin(), levels.end(), [](const auto& a, const auto& b) {
                        return a.second < b.second;
                    })->second;
    check(top <= 25, "no level above 25");
}

RE_TEST_DATA(data_tractor_and_wrecks_of_the_original) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    check(armory.spec("ge_fighter", "msn_playerloadout").tractor_range == 1500, "the player's tractor reaches 1500 m");
    const fl::ShipSpec& pirate = armory.spec("pi_fighter", "fc_lr_pi_fighter_loadout01");
    check(pirate.level == 1 && !pirate.fitted.empty(), "a pirate has a level and fitted equipment");
    // Over many dice, a pirate's wreck leaves something, and only what it carried or a phantom of its level.
    const fl::LootTable table = fl::load_loot_table(install);
    std::vector<fl::Carried> carried;
    carried.reserve(pirate.fitted.size() + pirate.cargo.size());
    for (const fl::Mounted& piece : pirate.fitted) carried.push_back({piece.item, 1});
    for (const auto& cargo : pirate.cargo) carried.push_back({cargo.first, cargo.second});
    int leaves = 0, strange = 0;
    for (std::uint32_t seed = 1; seed <= 300; ++seed) {
        fl::Dice dice(seed);
        const std::vector<fl::Drop> drops = fl::roll_drops(table, carried, pirate.level, dice);
        leaves += !drops.empty();
        for (const fl::Drop& drop : drops) {
            const bool phantom = std::any_of(table.phantoms.begin(), table.phantoms.end(),
                                             [&](const fl::PhantomRule& rule) { return rule.item == drop.item; });
            const bool had =
                std::any_of(carried.begin(), carried.end(), [&](const fl::Carried& c) { return c.item == drop.item; });
            strange += !phantom && !had;
        }
    }
    std::printf("     a pirate fighter leaves loot in %d of 300 wrecks\n", leaves);
    check(leaves > 30 && leaves < 270 && strange == 0, "now and then, and never what it did not have");
}

namespace {

// Twelve ships on two sides shoot each other down in front of the player; returns how many are dead after a while.
int make_wrecks(fl::Voyage& voyage) {
    fl::Skirmish& fight = voyage.skirmish();
    fight.join(voyage.space());
    fight.battle().protect(fight.player(), 1);
    std::vector<int> wrecks;
    for (int i = 0; i < 12; ++i) {
        fl::ShipState state = voyage.space().ship();
        const int column = i % 4, row = i / 4;
        state.position =
            state.position + fl::Vec3{static_cast<float>(column) * 60 - 90, static_cast<float>(row) * 60, 400};
        state.velocity = {};
        wrecks.push_back(fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", i % 2 ? 1 : 2, state));
        fight.battle().heal(wrecks.back(), -1);
        fight.battle().attack(wrecks.back(), 0);
    }
    fight.hunt(false);
    int dead = 0;
    for (int i = 0; i < 1200 && dead < 12; ++i) {
        voyage.advance(0.1);
        dead = 0;
        for (const int id : wrecks) {
            const fl::Fighter* ship = fight.battle().find(id);
            dead += !ship || !ship->alive;
        }
    }
    return dead;
}

}  // namespace

// In a flight: ships destroy each other, the wrecks leave crates, the tractor brings them into the hold.
RE_TEST_DATA(data_voyage_wrecks_leave_loot_that_the_tractor_collects) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    fl::Skirmish& fight = voyage.skirmish();
    const int dead = make_wrecks(voyage);
    const size_t crates = fight.loot().crates().size();
    std::printf("     %d wrecks left %zu crates\n", dead, crates);
    check(dead >= 6, "the ships shoot each other down");
    check(crates > 0, "wrecks leave crates");
    float volume = 0;
    int pieces = 0;
    for (const fl::Crate& crate : fight.loot().crates()) {
        volume += fight.loot_table().volume(crate.item) * static_cast<float>(crate.count);
        pieces += crate.count;
    }
    check(!voyage.show(16.0f / 9).draws.empty(), "the scene with crates can be built");
    int before = 0;
    for (const auto& entry : voyage.player().cargo) before += entry.second;
    // The wrecks drifted off while the ships fought; the player flies to them and stops.
    fl::Vec3 middle;
    for (const fl::Crate& crate : fight.loot().crates())
        middle = middle + crate.position * (1.0f / static_cast<float>(crates));
    voyage.space().ship().position = middle - fl::forward_of(voyage.space().ship()) * 150;
    voyage.space().ship().velocity = {};
    voyage.space().ship().throttle = 0;
    picture(voyage, "loot-crates");
    voyage.press('B');
    for (int i = 0; i < 5; ++i) voyage.advance(0.1);
    picture(voyage, "loot-tractor");
    for (int i = 0; i < 1200 && !fight.loot().crates().empty(); ++i) voyage.advance(0.1);
    int held = 0;
    for (const auto& entry : voyage.player().cargo) held += entry.second;
    held -= before;
    std::printf("     the hold took %d of %d pieces (volume %.0f)\n", held, pieces, volume);
    check(held > 0, "the tractor brought something into the hold");
    int left = 0;
    for (const fl::Crate& crate : fight.loot().crates()) {
        left += crate.count;
        const bool distant = fl::length(crate.position - voyage.space().ship().position) > 1500;
        check(distant || fight.loot_table().volume(crate.item) * static_cast<float>(crate.count) > 30,
              "only a crate out of reach or too big for the hold stays");
    }
    check(held + left == pieces, "everything else is in the hold, nothing is lost");
}
