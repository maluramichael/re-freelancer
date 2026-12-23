#include "data/dealer.h"

#include <algorithm>
#include <cstdint>
#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

// Calls `use` for every section of every file Freelancer.ini lists under `key`.
template <class Use>
void listed_sections(const Install& install, const char* key, Use use) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) use(section);
    }
}

float value_of(const IniSection& section, const char* name, float fallback) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values[0]) : fallback;
}

std::string nickname_of(const IniSection& section) {
    return lower(text_value(section, "nickname"));
}

Gear read_gear(const IniSection& section, const Texts& texts) {
    Gear gear;
    gear.nickname = nickname_of(section);
    gear.kind = lower(section.name);
    gear.name = texts.name(static_cast<std::uint32_t>(value_of(section, "ids_name", 0)));
    gear.volume = value_of(section, "volume", gear.kind == "commodity" ? 1.0f : 0.0f);
    if (gear.kind == "gun") gear.fits = lower(text_value(section, "hp_gun_type"));
    if (gear.kind == "shieldgenerator") gear.fits = lower(text_value(section, "hp_type"));
    if (gear.kind == "thruster") gear.fits = "hp_thruster";
    if (gear.kind == "minedropper") gear.fits = "hp_mine_dropper";
    if (gear.kind == "countermeasuredropper") gear.fits = "hp_countermeasure_dropper";
    gear.inside = gear.kind == "engine" || gear.kind == "power" || gear.kind == "scanner" || gear.kind == "tractor";
    return gear;
}

// The parts of the goods files that wait until all of them are read.
struct HullGood {
    std::string ship, name;
    int price = 0;
};
struct Goods {
    std::map<std::string, HullGood> hulls;  // by nickname of the good
    std::map<std::string, std::string> package_hull;
};

void read_equipment(const IniSection& section, const std::string& nickname, int price, Catalog& catalog) {
    std::string item = lower(text_value(section, "equipment"));
    if (item.empty()) item = nickname;
    const auto gear = catalog.gear.find(item);
    if (gear == catalog.gear.end()) return;
    gear->second.price = price;
    gear->second.stacks = same_name(text_value(section, "combinable"), "true");
    const IniEntry* ammo = find_entry(section, "free_ammo");
    if (ammo && ammo->values.size() >= 2) {
        gear->second.free_ammo = lower(ammo->values[0].text);
        gear->second.free_count = static_cast<int>(number(ammo->values[1]));
    }
}

// "addon = item, hardpoint, count": a mountable piece goes on its hardpoint ("internal": anywhere), the rest into the
// hold.
void read_package(const IniSection& section, const std::string& nickname, Catalog& catalog, Goods& goods) {
    Package package;
    package.nickname = nickname;
    for (const IniEntry& entry : section.entries) {
        if (!same_name(entry.name, "addon") || entry.values.size() < 2) continue;
        const std::string item = lower(entry.values[0].text);
        const std::string at = lower(entry.values[1].text);
        const int count = entry.values.size() > 2 ? static_cast<int>(number(entry.values[2])) : 1;
        const auto gear = catalog.gear.find(item);
        if (gear != catalog.gear.end() && gear->second.mountable())
            package.fittings.push_back({item, at == "internal" ? std::string() : at});
        else
            package.hold[item] += count;
    }
    goods.package_hull[nickname] = lower(text_value(section, "hull"));
    catalog.packages[nickname] = std::move(package);
}

void read_good(const IniSection& section, const Texts& texts, Catalog& catalog, Goods& goods) {
    const std::string kind = lower(text_value(section, "category"));
    const std::string nickname = nickname_of(section);
    const int price = static_cast<int>(value_of(section, "price", 0));
    if (kind == "equipment" || kind == "commodity") {
        read_equipment(section, nickname, price, catalog);
    } else if (kind == "shiphull") {
        const std::string name = texts.name(static_cast<std::uint32_t>(value_of(section, "ids_name", 0)));
        goods.hulls[nickname] = {lower(text_value(section, "ship")), name, price};
    } else if (kind == "ship") {
        read_package(section, nickname, catalog, goods);
    }
}

// "hp_type = type, hardpoint, hardpoint ...": the ship's hardpoints and what each takes.
void read_slots(const IniSection& section, Hull& hull) {
    for (const IniEntry& entry : section.entries) {
        if (!same_name(entry.name, "hp_type") || entry.values.size() < 2) continue;
        for (size_t i = 1; i < entry.values.size(); ++i) {
            const std::string point = lower(entry.values[i].text);
            auto slot =
                std::find_if(hull.slots.begin(), hull.slots.end(), [&](const Slot& s) { return s.hardpoint == point; });
            if (slot == hull.slots.end()) {
                hull.slots.push_back({point, {}});
                slot = hull.slots.end() - 1;
            }
            slot->accepts.push_back(lower(entry.values[0].text));
        }
    }
}

// The price at a base: the factor of its market line, cut off, not rounded (common.dll 0x06265900).
int priced(int price, const IniEntry& entry) {
    const float factor = entry.values.size() > 6 ? number(entry.values[6]) : 1.0f;
    return static_cast<int>(static_cast<double>(price) * factor);
}

// The MarketGood lines of the base in every market file, with what each good is.
template <class Use>
void for_market_goods(const Install& install, const std::string& base, Use use) {
    listed_sections(install, "markets", [&](const IniSection& section) {
        if (!same_name(section.name, "BaseGood") || !same_name(text_value(section, "base"), base)) return;
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "MarketGood") && entry.values.size() >= 7) use(entry);
    });
}

}  // namespace

const Gear* Catalog::find(const std::string& nickname) const {
    const auto found = gear.find(lower(nickname));
    return found == gear.end() ? nullptr : &found->second;
}

const Hull* Catalog::hull(const std::string& ship) const {
    const auto found = hulls.find(lower(ship));
    return found == hulls.end() ? nullptr : &found->second;
}

int Catalog::package_price(const Package& package) const {
    const Hull* bare = hull(package.ship);
    int price = bare ? bare->price : 0;
    for (const Mounted& mounted : package.fittings)
        if (const Gear* piece = find(mounted.item)) price += piece->price;
    for (const auto& carried : package.hold)
        if (const Gear* piece = find(carried.first)) price += piece->price * carried.second;
    return price;
}

float Catalog::hold_volume(const std::map<std::string, int>& hold) const {
    float volume = 0;
    for (const auto& carried : hold)
        if (const Gear* piece = find(carried.first)) volume += piece->volume * static_cast<float>(carried.second);
    return volume;
}

Catalog load_catalog(const Install& install, const Texts& texts) {
    Catalog catalog;
    listed_sections(install, "equipment", [&](const IniSection& section) {
        if (nickname_of(section).empty()) return;
        Gear gear = read_gear(section, texts);
        catalog.gear.emplace(gear.nickname, std::move(gear));
    });
    Goods goods;
    listed_sections(install, "goods", [&](const IniSection& section) { read_good(section, texts, catalog, goods); });
    listed_sections(install, "ships", [&](const IniSection& section) {
        if (!same_name(section.name, "Ship")) return;
        Hull hull;
        hull.ship = nickname_of(section);
        hull.hold = static_cast<int>(value_of(section, "hold_size", 0));
        hull.ship_class = static_cast<int>(value_of(section, "ship_class", 0));
        hull.repair_limit = static_cast<int>(value_of(section, "nanobot_limit", 0));
        hull.battery_limit = static_cast<int>(value_of(section, "shield_battery_limit", 0));
        read_slots(section, hull);
        catalog.hulls[hull.ship] = std::move(hull);
    });
    for (const auto& good : goods.hulls) {
        const auto hull = catalog.hulls.find(good.second.ship);
        if (hull == catalog.hulls.end()) continue;
        hull->second.name = good.second.name;
        hull->second.price = good.second.price;
    }
    for (auto& package : catalog.packages) {
        const auto good = goods.hulls.find(goods.package_hull[package.first]);
        package.second.ship = good == goods.hulls.end() ? std::string() : good->second.ship;
    }
    // content.dll 0x06f49c50: [PlayerToughnessScale], one line of worth and rank per step.
    const std::string scale = resolve(install.data_dir, "MISSIONS/PTough.ini");
    if (!scale.empty())
        for (const IniSection& section : parse_ini(read_file(scale)))
            for (const IniEntry& entry : section.entries)
                if (same_name(entry.name, "ptough_graph_pt") && entry.values.size() > 1)
                    catalog.ranks.emplace_back(static_cast<int>(number(entry.values[0])),
                                               static_cast<int>(number(entry.values[1])));
    return catalog;
}

std::vector<GearOffer> load_gear_offers(const Install& install, const Catalog& catalog, const std::string& base) {
    std::vector<GearOffer> offers;
    for_market_goods(install, base, [&](const IniEntry& entry) {
        const Gear* piece = catalog.find(entry.values[0].text);
        if (!piece || piece->price <= 0 || piece->kind == "commodity") return;  // the trader has those
        offers.push_back({piece->nickname, priced(piece->price, entry), static_cast<int>(number(entry.values[1])),
                          number(entry.values[2]), number(entry.values[5]) == 0});
    });
    return offers;
}

std::vector<ShipOffer> load_ship_offers(const Install& install, const Catalog& catalog, const std::string& base) {
    std::vector<ShipOffer> offers;
    for_market_goods(install, base, [&](const IniEntry& entry) {
        const auto package = catalog.packages.find(lower(entry.values[0].text));
        if (package == catalog.packages.end()) return;
        offers.push_back({package->first, priced(catalog.package_price(package->second), entry),
                          static_cast<int>(number(entry.values[1])), number(entry.values[2]),
                          number(entry.values[5]) == 0});
    });
    return offers;
}

std::vector<Mounted> load_mounted(const Install& install, const std::string& loadout) {
    std::vector<Mounted> mounted;
    bool found = false;
    listed_sections(install, "loadouts", [&](const IniSection& section) {
        if (nickname_of(section) != lower(loadout)) return;
        found = true;
        mounted.clear();
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "equip") || entry.values.empty()) continue;
            mounted.push_back(
                {lower(entry.values[0].text), entry.values.size() > 1 ? lower(entry.values[1].text) : ""});
        }
    });
    if (!found) throw std::runtime_error("unknown loadout: " + loadout);
    return mounted;
}

}  // namespace fl
