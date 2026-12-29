#include "story_market.h"

#include <algorithm>
#include <cstdio>

#include "core/text.h"
#include "data/universe.h"
#include "game/dealer.h"
#include "game/outfit.h"
#include "game/trade.h"
#include "re/vk.h"

namespace fltest {
namespace {

constexpr double kLongestTrip = 2500;  // seconds
constexpr int kMostTrips = 12;

int held(const Autopilot& pilot, const std::string& item) {
    const auto found = pilot.voyage.player().cargo.find(item);
    return found == pilot.voyage.player().cargo.end() ? 0 : found->second;
}

bool walk_to(Autopilot& pilot, const std::string& place) {
    pilot.room = [place](const Autopilot&) { return place; };
    const double start = pilot.time;
    while (pilot.time - start < 60) {
        const bool there = pilot.voyage.visit() && fl::same_name(pilot.voyage.visit()->place(), place);
        if (there && !pilot.voyage.film()) return true;  // a film would take the keys for the list
        pilot.step();
    }
    std::printf("no way to %s on %s\n", place.c_str(), pilot.voyage.docked().c_str());
    return false;
}

// Goes through the list in use with a key until the line of `item` is chosen.
bool choose(Autopilot& pilot, const std::string& item, int key) {
    const auto now = [&] {
        fl::Voyage& voyage = pilot.voyage;
        return voyage.trade()    ? voyage.trade()->item(voyage.player())
               : voyage.dealer() ? voyage.dealer()->item(voyage.player())
                                 : std::string();
    };
    for (int i = 0; i < 200; ++i) {
        if (fl::same_name(now(), item)) return true;
        pilot.voyage.press(key);
        pilot.voyage.release(key);
    }
    std::printf("%s is not on the list of %s\n", item.c_str(), pilot.voyage.docked().c_str());
    return false;
}

void tap(Autopilot& pilot, int key) {
    pilot.voyage.press(key);
    pilot.voyage.release(key);
}

// Buys one piece of the first list and mounts it from the hold: the hold stands at the end of the second list.
bool buy_and_mount(Autopilot& pilot, const std::string& item) {
    const int before = held(pilot, item);
    if (!choose(pilot, item, re::kVkDown)) return false;
    tap(pilot, re::kVkOemPlus);
    if (held(pilot, item) == before) return false;
    tap(pilot, re::kVkTab);
    // From the first line up: the same guns on the hardpoints stand before the hold.
    while (pilot.voyage.dealer()->chosen() > 0) tap(pilot, re::kVkUp);
    const bool found = choose(pilot, item, re::kVkUp);
    if (found) tap(pilot, re::kVkOemPlus);
    const bool mounted = held(pilot, item) == before;
    tap(pilot, re::kVkTab);
    return mounted;
}

bool carries(const Autopilot& pilot, const std::string& item) {
    if (item.empty()) return true;
    const auto& equipment = pilot.voyage.player().equipment;
    return std::any_of(equipment.begin(), equipment.end(),
                       [&](const fl::Mounted& m) { return fl::same_name(m.item, item); });
}

int free_gun_places(const Autopilot& pilot, const fl::Catalog& catalog) {
    const fl::PlayerState& player = pilot.voyage.player();
    const fl::Hull* hull = catalog.hull(player.ship);
    int free = 0;
    for (const fl::Slot& slot : hull ? hull->slots : std::vector<fl::Slot>())
        if (slot.hardpoint.find("hpweapon") == 0 &&
            std::none_of(player.equipment.begin(), player.equipment.end(),
                         [&](const fl::Mounted& m) { return m.hardpoint == slot.hardpoint; }))
            ++free;
    return free;
}

bool travel(Autopilot& pilot, const fl::Install& install, const std::string& base) {
    const std::string system = base.substr(0, 4);
    const auto dock = [&install, base](const std::string& here) {
        for (const fl::SystemObject& object : fl::load_system(install, here).objects)
            if (fl::same_name(object.dock_with, base)) return object.nickname;
        return std::string();
    };
    pilot.room = [](const Autopilot&) { return std::string(); };
    pilot.flight = [&install, dock, system](Autopilot& self) {
        const std::string here = self.voyage.space().sector().system;
        static std::string place, asked;  // read once: it goes through the files of the system
        if (fl::same_name(here, system)) {
            if (asked != here + system) place = dock(here), asked = here + system;
            self.order_to(place, re::kVkF3);
        } else {
            self.order_to(gate_towards(install, here, system), re::kVkF3);
        }
    };
    const double start = pilot.time;
    while (pilot.time - start < kLongestTrip && !fl::same_name(pilot.voyage.docked(), base)) pilot.step();
    const bool there = fl::same_name(pilot.voyage.docked(), base);
    std::printf("trip to %s: %.0f s%s\n", base.c_str(), pilot.time - start, there ? "" : ", not arrived");
    return there;
}

bool trade_once(Autopilot& pilot, const fl::Install& install, const TradeRoute& route) {
    if (!travel(pilot, install, route.from) || !walk_to(pilot, "Trader") || !choose(pilot, route.ware, re::kVkDown))
        return false;
    for (int before = -1; held(pilot, route.ware) != before;) {
        before = held(pilot, route.ware);
        tap(pilot, re::kVkPrior);
    }
    if (!travel(pilot, install, route.to) || !walk_to(pilot, "Trader") || !choose(pilot, route.ware, re::kVkDown))
        return false;
    const int units = held(pilot, route.ware);
    while (held(pilot, route.ware) > 0) tap(pilot, re::kVkNext);
    std::printf("sold %d of %s, %d credits\n", units, route.ware, pilot.voyage.player().money);
    return units > 0;
}

bool buy_package(Autopilot& pilot, const std::string& package) {
    const std::string before = pilot.voyage.player().ship;
    if (!walk_to(pilot, "ShipDealer") || !choose(pilot, package, re::kVkDown)) return false;
    tap(pilot, re::kVkOemPlus);
    const bool bought = pilot.voyage.player().ship != before;
    std::printf("%s: %s, %d credits\n", package.c_str(), bought ? "bought" : pilot.voyage.dealer()->message().c_str(),
                pilot.voyage.player().money);
    return bought;
}

// As many as the ship carries, or as the money allows.
void fill_up(Autopilot& pilot, const std::string& item) {
    if (!choose(pilot, item, re::kVkDown)) return;
    for (int before = -1; held(pilot, item) != before;) {
        before = held(pilot, item);
        tap(pilot, re::kVkPrior);
    }
    std::printf("%d of %s\n", held(pilot, item), item.c_str());
}

int missing_worth(const Autopilot& pilot, const fl::Catalog& catalog, const fl::Outfit& outfit) {
    const auto price = [&](const char* item) {
        const fl::Gear* gear = catalog.find(item);
        return gear ? gear->price : 0;
    };
    return free_gun_places(pilot, catalog) * price(outfit.gun) +
           (carries(pilot, outfit.thruster) ? 0 : price(outfit.thruster));
}

bool fit_out(Autopilot& pilot, const fl::Catalog& catalog, const fl::Outfit& outfit) {
    if (!walk_to(pilot, "Equipment")) return false;
    while (free_gun_places(pilot, catalog) > 0 && buy_and_mount(pilot, outfit.gun)) continue;
    if (!carries(pilot, outfit.thruster)) buy_and_mount(pilot, outfit.thruster);
    fill_up(pilot, "ge_s_repair_01");
    fill_up(pilot, "ge_s_battery_01");
    std::printf("%d places for guns are empty, %s, %d credits\n", free_gun_places(pilot, catalog),
                carries(pilot, outfit.thruster) ? "nothing else is missing" : "the thruster is missing",
                pilot.voyage.player().money);
    return missing_worth(pilot, catalog, outfit) == 0;
}

}  // namespace

void restock(Autopilot& pilot) {
    if (pilot.thrifty) {
        constexpr int kFew = 4;
        if (!choose(pilot, "ge_s_repair_01", re::kVkDown)) return;
        for (int i = held(pilot, "ge_s_repair_01"); i < kFew; ++i) tap(pilot, re::kVkOemPlus);
        return;
    }
    fill_up(pilot, "ge_s_repair_01");
    fill_up(pilot, "ge_s_battery_01");
}

bool change_ship(Autopilot& pilot, const fl::Catalog& catalog, const fl::Outfit& outfit) {
    if (!buy_package(pilot, outfit.package)) return false;
    fit_out(pilot, catalog, outfit);
    return true;
}

bool earn(Autopilot& pilot, const fl::Install& install, const fl::Catalog& catalog, const Errand& errand) {
    const fl::Outfit& outfit = errand.outfit;
    const fl::Package& package = catalog.packages.at(outfit.package);
    const double start = pilot.time;
    int trips = 0;
    while (true) {
        const fl::PlayerState& player = pilot.voyage.player();
        const bool owns = fl::same_name(player.ship, package.ship);
        // The ship first: it has more than twice the hold. The guns when there is money for all of them.
        const int price = owns ? missing_worth(pilot, catalog, outfit)
                               : catalog.package_price(package) - fl::ship_worth(player, catalog);
        if (owns && price == 0) break;
        if (player.money < price) {
            if (++trips > kMostTrips || !trade_once(pilot, install, errand.route)) return false;
            continue;
        }
        if (!travel(pilot, install, errand.shop)) return false;
        if (!owns && !buy_package(pilot, outfit.package)) return false;
        if (owns && !fit_out(pilot, catalog, outfit)) return false;
    }
    std::printf("== errand done in %.0f s, %d trips, %d credits left\n", pilot.time - start, trips,
                pilot.voyage.player().money);
    return true;
}

}  // namespace fltest
