#include "game/outfit.h"

#include <algorithm>

#include "core/text.h"
#include "data/loot.h"

namespace fl {
namespace {

const GearOffer* offer_of(const std::vector<GearOffer>& offers, const std::string& item) {
    for (const GearOffer& offer : offers)
        if (same_name(offer.nickname, item)) return &offer;
    return nullptr;
}

int held(const PlayerState& player, const std::string& item) {
    const auto found = player.cargo.find(item);
    return found == player.cargo.end() ? 0 : found->second;
}

void put_in_hold(PlayerState& player, const std::string& item, int count) {
    player.cargo[item] += count;
    if (player.cargo[item] <= 0) player.cargo.erase(item);
}

bool ammunition(const Gear& piece) {
    return piece.kind == "munition" || piece.kind == "mine" || piece.kind == "countermeasure";
}

// How many of a repair kit, shield battery or ammunition fit besides what is there; -1 if the piece has no such limit.
int kit_room(const PlayerState& player, const Hull& hull, const Gear& piece) {
    int limit = 0;
    if (piece.kind == "repairkit") limit = hull.repair_limit;
    if (piece.kind == "shieldbattery") limit = hull.battery_limit;
    if (ammunition(piece)) limit = kMostAmmo;
    return limit > 0 ? std::max(0, limit - held(player, piece.nickname)) : -1;  // loot can carry it over the limit
}

bool takes(const Hull& hull, const std::string& hardpoint, const Gear& piece) {
    for (const Slot& slot : hull.slots)
        if (slot.hardpoint == hardpoint)
            return std::find(slot.accepts.begin(), slot.accepts.end(), piece.fits) != slot.accepts.end();
    return false;
}

std::vector<Mounted>::iterator at(PlayerState& player, const std::string& hardpoint) {
    return std::find_if(player.equipment.begin(), player.equipment.end(),
                        [&](const Mounted& m) { return m.hardpoint == hardpoint; });
}

}  // namespace

int player_level(const PlayerState& player) {
    return player.rank;
}

std::string refusal_text(Refusal refusal, bool german) {
    struct Text {
        Refusal refusal;
        const char* english;
        const char* german;
    };
    static const Text texts[] = {
        {Refusal::Unknown, "Not for sale here", "Das gibt es hier nicht"},
        {Refusal::Money, "Not enough money", "Nicht genug Geld"},
        {Refusal::Rank, "Your rank is too low", "Dein Rang ist zu niedrig"},
        {Refusal::Room, "The hold is too small", "Der Laderaum ist zu klein"},
        {Refusal::Limit, "The ship carries no more of these", "Das Schiff nimmt davon nicht mehr mit"},
        {Refusal::Hardpoint, "No such hardpoint", "Diesen Aufhängepunkt gibt es nicht"},
        {Refusal::Type, "Does not fit this hardpoint", "Passt nicht an diesen Aufhängepunkt"},
        {Refusal::Missing, "Nothing to take", "Da ist nichts"},
    };
    for (const Text& text : texts)
        if (text.refusal == refusal) return german ? text.german : text.english;
    return "";
}

int repair_price(const PlayerState& player, const Catalog& catalog) {
    const Hull* hull = catalog.hull(player.ship);
    if (!hull || player.hull >= 1) return 0;
    constexpr float kRepair = 0.33f;
    const double price = (1.0 - player.hull) * hull->hit_points * kRepair;
    return std::max(1, static_cast<int>(price));
}

Refusal repair_hull(PlayerState& player, const Catalog& catalog) {
    const int price = repair_price(player, catalog);
    if (price > player.money) return Refusal::Money;
    player.money -= price;
    player.hull = 1;
    return Refusal::None;
}

Refusal buy_gear(PlayerState& player, const Catalog& catalog, const std::vector<GearOffer>& offers, const Deal& deal) {
    const GearOffer* offer = offer_of(offers, deal.nickname);
    const Gear* piece = catalog.find(deal.nickname);
    if (!offer || !piece || !offer->sold || deal.count <= 0) return Refusal::Unknown;
    if (offer->rank > player_level(player)) return Refusal::Rank;
    const Hull* hull = catalog.hull(player.ship);
    int taken = offer->price > 0 ? std::min(deal.count, player.money / offer->price) : deal.count;
    if (taken <= 0) return Refusal::Money;
    if (hull && piece->volume > 0) {
        const float free = static_cast<float>(hull->hold) - catalog.hold_volume(player.cargo);
        taken = std::min(taken, static_cast<int>(free / piece->volume));
        if (taken <= 0) return Refusal::Room;
    }
    const int room = hull ? kit_room(player, *hull, *piece) : -1;
    if (room >= 0) taken = std::min(taken, room);
    if (taken <= 0) return Refusal::Limit;
    player.money -= taken * offer->price;
    put_in_hold(player, piece->nickname, taken);
    if (!piece->free_ammo.empty()) {
        const int free_ammo = std::min(taken * piece->free_count, kMostAmmo - held(player, piece->free_ammo));
        if (free_ammo > 0) put_in_hold(player, piece->free_ammo, free_ammo);
    }
    return Refusal::None;
}

int used_price(const Gear& piece) {
    if (piece.stacks) return piece.price;
    constexpr float kUsed = 0.3f, kHalf = 0.49999f;  // freelancer.exe 0x005d6d3c, 0x005d1914
    return static_cast<int>(static_cast<double>(piece.price) * kUsed + kHalf);
}

Refusal sell_gear(PlayerState& player, const Catalog& catalog, const std::vector<GearOffer>& offers, const Deal& deal) {
    const Gear* piece = catalog.find(deal.nickname);
    const GearOffer* offer = offer_of(offers, deal.nickname);
    if (!piece || (!offer && piece->price <= 0)) return Refusal::Unknown;
    const int given = std::min(deal.count, held(player, lower(deal.nickname)));
    if (given <= 0) return Refusal::Missing;
    Gear here = *piece;
    if (offer) here.price = offer->price;
    const int unused = std::min(given, std::max(0, deal.fresh));
    player.money += unused * here.price + (given - unused) * used_price(here);
    put_in_hold(player, lower(deal.nickname), -given);
    return Refusal::None;
}

bool place_for(const PlayerState& player, const Catalog& catalog, const std::string& item, std::string& hardpoint) {
    const Gear* piece = catalog.find(item);
    const Hull* hull = catalog.hull(player.ship);
    if (!piece || !piece->mountable()) return false;
    if (piece->inside) {
        hardpoint.clear();
        return true;
    }
    if (!hull) return false;
    bool found = false;
    for (const Slot& slot : hull->slots) {
        if (!takes(*hull, slot.hardpoint, *piece)) continue;
        const bool free = std::none_of(player.equipment.begin(), player.equipment.end(),
                                       [&](const Mounted& m) { return m.hardpoint == slot.hardpoint; });
        if (!found || free) hardpoint = slot.hardpoint;
        found = true;
        if (free) break;
    }
    return found;
}

Refusal mount_gear(PlayerState& player, const Catalog& catalog, const Deal& item, const std::string& hardpoint) {
    const std::string name = lower(item.nickname);
    const Gear* piece = catalog.find(name);
    const Hull* hull = catalog.hull(player.ship);
    if (!piece || held(player, name) <= 0) return Refusal::Missing;
    const std::string point = lower(hardpoint);
    if (piece->inside) {
        if (!point.empty()) return Refusal::Type;
    } else {
        if (!hull ||
            std::none_of(hull->slots.begin(), hull->slots.end(), [&](const Slot& s) { return s.hardpoint == point; }))
            return Refusal::Hardpoint;
        if (!takes(*hull, point, *piece)) return Refusal::Type;
    }
    put_in_hold(player, name, -1);
    // The piece that was there goes to the hold: on a hardpoint the one that sits on it, inside the one of the kind.
    for (auto old = player.equipment.begin(); old != player.equipment.end();) {
        const Gear* mounted = catalog.find(old->item);
        const bool replaced =
            piece->inside ? old->hardpoint.empty() && mounted && mounted->kind == piece->kind : old->hardpoint == point;
        if (!replaced) {
            ++old;
            continue;
        }
        put_in_hold(player, old->item, 1);
        old = player.equipment.erase(old);
    }
    player.equipment.push_back({name, point});
    return Refusal::None;
}

Refusal unmount_gear(PlayerState& player, const std::string& hardpoint) {
    const std::string point = lower(hardpoint);
    const auto found = at(player, point);
    if (point.empty() || found == player.equipment.end()) return Refusal::Missing;
    put_in_hold(player, found->item, 1);
    player.equipment.erase(found);
    return Refusal::None;
}

int ship_worth(const PlayerState& player, const Catalog& catalog) {
    constexpr float kHull = 0.8f;  // freelancer.exe 0x005d6d38
    const Hull* hull = catalog.hull(player.ship);
    // Damage takes from the hull's part (freelancer.exe 0x004c6e90).
    int worth = hull ? static_cast<int>(static_cast<double>(hull->price) * player.hull * kHull) : 0;
    for (const Mounted& mounted : player.equipment)
        if (const Gear* piece = catalog.find(mounted.item)) worth += used_price(*piece);
    return worth;
}

int player_worth(const PlayerState& player, const Catalog& catalog) {
    constexpr float kHull = 0.8f, kEquipment = 0.3f;
    const Hull* hull = catalog.hull(player.ship);
    float worth = static_cast<float>(player.money) + (hull ? kHull * static_cast<float>(hull->price) : 0.0f);
    for (const Mounted& mounted : player.equipment)
        if (const Gear* piece = catalog.find(mounted.item)) worth += kEquipment * static_cast<float>(piece->price);
    for (const auto& carried : player.cargo)
        if (const Gear* piece = catalog.find(carried.first))
            worth += (piece->stacks ? 1.0f : kEquipment) * static_cast<float>(piece->price * carried.second);
    return static_cast<int>(worth);
}

int rank_for_worth(const Catalog& catalog, int worth) {
    int rank = 0;
    for (const std::pair<int, int>& step : catalog.ranks) {
        if (step.first > worth) break;
        rank = step.second;
    }
    return rank;
}

Refusal buy_ship(PlayerState& player, const Catalog& catalog, const std::vector<ShipOffer>& offers,
                 const std::string& package) {
    const auto offer =
        std::find_if(offers.begin(), offers.end(), [&](const ShipOffer& o) { return same_name(o.package, package); });
    const auto parts = catalog.packages.find(lower(package));
    if (offer == offers.end() || parts == catalog.packages.end() || !offer->sold) return Refusal::Unknown;
    const Hull* hull = catalog.hull(parts->second.ship);
    if (!hull) return Refusal::Unknown;
    if (offer->rank > player_level(player)) return Refusal::Rank;
    int net = offer->price - ship_worth(player, catalog);
    std::map<std::string, int> cargo = player.cargo;
    for (const auto& carried : parts->second.hold) cargo[carried.first] += carried.second;
    for (auto& carried : cargo) {
        const Gear* piece = catalog.find(carried.first);
        if (!piece) continue;
        const int limit = piece->kind == "repairkit"       ? hull->repair_limit
                          : piece->kind == "shieldbattery" ? hull->battery_limit
                                                           : 0;
        if (limit <= 0 || carried.second <= limit) continue;
        net -= (carried.second - limit) * piece->price;
        carried.second = limit;
    }
    if (net > player.money) return Refusal::Money;
    if (catalog.hold_volume(cargo) > static_cast<float>(hull->hold)) return Refusal::Room;
    player.money -= net;
    player.ship = hull->ship;
    player.hull = 1;
    player.equipment = parts->second.fittings;
    player.cargo = cargo;
    return Refusal::None;
}

}  // namespace fl
