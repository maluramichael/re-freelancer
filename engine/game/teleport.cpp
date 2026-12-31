#include "game/teleport.h"

#include <algorithm>

#include "core/files.h"
#include "core/text.h"
#include "data/universe.h"

namespace fl {
namespace {

constexpr int kMoney = 10'000'000;
constexpr int kRounds = 50;  // the most of one kind of ammunition (common.dll 0x063ed1d4)

// The dearest piece a dealer can sell that `wanted` accepts, nullptr if there is none.
template <class Wanted>
const Gear* dearest(const Catalog& catalog, Wanted wanted) {
    const Gear* best = nullptr;
    for (const auto& entry : catalog.gear)
        if (entry.second.price > (best ? best->price : 0) && wanted(entry.second)) best = &entry.second;
    return best;
}

// The dearest package whose hull the catalog knows, nullptr if there is none.
const Package* dearest_package(const Catalog& catalog) {
    const Package* package = nullptr;
    for (const auto& entry : catalog.packages)
        if (catalog.hull(entry.second.ship) &&
            (!package || catalog.package_price(entry.second) > catalog.package_price(*package)))
            package = &entry.second;
    return package;
}

// A gun for every gun slot and one launcher with its missiles: the last slot that takes one. Where only pieces with
// ammunition fit (torpedoes, mines, countermeasures), one of those.
void arm(PlayerState& player, const Hull& hull, const Catalog& catalog) {
    bool launcher = false;
    for (auto slot = hull.slots.rbegin(); slot != hull.slots.rend(); ++slot) {
        const auto fits = [&](const Gear& gear) {
            return std::find(slot->accepts.begin(), slot->accepts.end(), gear.fits) != slot->accepts.end();
        };
        const Gear* plain = dearest(catalog, [&](const Gear& gear) { return fits(gear) && gear.free_ammo.empty(); });
        const Gear* loaded = dearest(catalog, [&](const Gear& gear) { return fits(gear) && !gear.free_ammo.empty(); });
        const bool missiles = loaded && plain && plain->kind == "gun" && loaded->kind == "gun" && !launcher;
        const Gear* piece = !plain || missiles ? loaded : plain;
        launcher = launcher || missiles;
        if (!piece) continue;
        player.equipment.push_back({piece->nickname, slot->hardpoint});
        if (!piece->free_ammo.empty()) player.cargo[piece->free_ammo] = kRounds;
    }
}

}  // namespace

std::vector<std::string> teleport_missions(const Install& install) {
    std::vector<std::string> missions;
    const std::string root = resolve(install.data_dir, "MISSIONS");
    if (root.empty()) return missions;
    for (const std::string& path : list_files(root)) {
        const std::string inside = path.substr(root.size() + 1);
        const size_t slash = inside.find('/');
        if (slash == std::string::npos) continue;
        const std::string folder = inside.substr(0, slash);
        if (lower(folder).front() == 'm' && same_name(inside.substr(slash + 1), folder + ".ini"))
            missions.push_back(folder);
    }
    return missions;
}

std::vector<std::string> teleport_bases(const Install& install, const std::string& system) {
    const std::map<std::string, Base> known = load_bases(install);
    std::vector<std::string> bases;
    for (const SystemObject& object : load_system(install, system).objects) {
        const auto base = known.find(lower(object.dock_with));
        if (base == known.end() || !same_name(base->second.system, system)) continue;
        if (std::find(bases.begin(), bases.end(), object.dock_with) == bases.end()) bases.push_back(object.dock_with);
    }
    return bases;
}

PlayerState full_kit(PlayerState player, const Catalog& catalog) {
    const Package* package = dearest_package(catalog);
    if (!package) return player;
    const Hull& hull = *catalog.hull(package->ship);
    player.ship = hull.ship;
    player.hull = 1;
    player.money = kMoney;
    if (!catalog.ranks.empty()) player.rank = catalog.ranks.back().second;
    player.equipment.clear();
    player.cargo.clear();
    // What the ship comes with stays where no dealer's piece goes: engine, power plant and the like.
    for (const Mounted& mounted : package->fittings)
        if (std::none_of(hull.slots.begin(), hull.slots.end(),
                         [&](const Slot& slot) { return slot.hardpoint == mounted.hardpoint; }))
            player.equipment.push_back(mounted);
    arm(player, hull, catalog);
    const auto stock = [&](const char* kind, int limit) {
        const Gear* piece = dearest(catalog, [&](const Gear& gear) { return gear.kind == kind; });
        if (piece && limit > 0) player.cargo[piece->nickname] = limit;
    };
    stock("repairkit", hull.repair_limit);
    stock("shieldbattery", hull.battery_limit);
    return player;
}

}  // namespace fl
