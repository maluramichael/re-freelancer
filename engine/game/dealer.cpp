#include "game/dealer.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

constexpr int kPageUp = 0x21, kPageDown = 0x22, kUp = 0x26, kDown = 0x28, kTab = 0x09, kPlus = 0xBB, kMinus = 0xBD,
              kPadPlus = 0x6B, kPadMinus = 0x6D;
constexpr float kTop = 0.12f, kRow = 0.045f;
constexpr int kShown = 14;  // rows of a list at once

// Where a list is, in shares of the picture, and the buttons at the end of its rows.
struct Layout {
    float left, wide;
    float name, value, count;  // columns inside the list
    float buttons;             // where the first button starts, from the left of the list
    float button;              // the width of a button
    int amounts[4];            // what each button trades; 0: none
};

constexpr Layout kOffers{0.03f, 0.47f, 0.01f, 0.22f, 0.31f, 0.34f, 0.032f, {-10, -1, 1, 10}};
constexpr Layout kFitted{0.53f, 0.44f, 0.01f, 0.25f, 0.31f, 0.345f, 0.045f, {-1, 1, 0, 0}};
constexpr Layout kShipList{0.03f, 0.56f, 0.01f, 0.28f, 0.40f, 0.49f, 0.06f, {1, 0, 0, 0}};

const Layout& layout_of(int list, bool equipment) {
    return !equipment ? kShipList : list == 0 ? kOffers : kFitted;
}

int first_row(int chosen, int count) {
    return std::max(0, std::min(chosen - kShown / 2, count - kShown));
}

std::string money(int amount) {
    return std::to_string(amount) + " $";
}

int held(const PlayerState& player, const std::string& item) {
    const auto found = player.cargo.find(item);
    return found == player.cargo.end() ? 0 : found->second;
}

}  // namespace

std::string Dealer::name_of(const std::string& item) const {
    const Gear* piece = catalog_.find(item);
    return piece && !piece->name.empty() ? piece->name : item;
}

std::vector<Dealer::Line> Dealer::offer_lines(const PlayerState& player) const {
    std::vector<Line> shown;
    for (const GearOffer& offer : stock_.gear) {
        const auto held = player.cargo.find(offer.nickname);
        const int count = held == player.cargo.end() ? 0 : held->second;
        const bool buyable = offer.sold && offer.rank <= player_level(player);
        if (!buyable && count <= 0) continue;
        shown.push_back({Source::Offer, offer.nickname, "", name_of(offer.nickname), money(offer.price),
                         std::to_string(count), !buyable});
    }
    return shown;
}

std::vector<Dealer::Line> Dealer::ship_offer_lines(const PlayerState& player) const {
    std::vector<Line> shown;
    const int worth = ship_worth(player, catalog_);
    for (const ShipOffer& offer : stock_.ships) {
        const auto package = catalog_.packages.find(offer.package);
        if (!offer.sold || offer.rank > player_level(player) || package == catalog_.packages.end()) continue;
        const Hull* hull = catalog_.hull(package->second.ship);
        shown.push_back({Source::Offer, offer.package, "", hull && !hull->name.empty() ? hull->name : offer.package,
                         money(offer.price), money(offer.price - worth), offer.price - worth > player.money});
    }
    return shown;
}

// The inside of the ship, the hardpoints that take something, then what lies in the hold.
std::vector<Dealer::Line> Dealer::ship_lines(const PlayerState& player) const {
    std::vector<Line> shown;
    const Hull* hull = catalog_.hull(player.ship);
    for (const Mounted& mounted : player.equipment) {
        const Gear* piece = catalog_.find(mounted.item);
        if (piece && piece->inside) shown.push_back({Source::Inside, mounted.item, "", name_of(mounted.item), "", ""});
    }
    for (const Slot& slot : hull ? hull->slots : std::vector<Slot>()) {
        const auto fitted = std::find_if(player.equipment.begin(), player.equipment.end(),
                                         [&](const Mounted& m) { return m.hardpoint == slot.hardpoint; });
        const bool empty = fitted == player.equipment.end();
        shown.push_back({Source::Slot, empty ? "" : fitted->item, slot.hardpoint, slot.hardpoint,
                         empty ? "-" : name_of(fitted->item), "", empty});
    }
    for (const auto& carried : player.cargo) {
        const Gear* piece = catalog_.find(carried.first);
        if (!piece || piece->kind == "commodity") continue;
        shown.push_back({Source::Hold, carried.first, "", name_of(carried.first), "", std::to_string(carried.second),
                         !piece->mountable()});
    }
    return shown;
}

std::vector<Dealer::Line> Dealer::lines(int list, const PlayerState& player) const {
    if (stock_.kind == Kind::Ships) return ship_offer_lines(player);
    return list == 0 ? offer_lines(player) : ship_lines(player);
}

Refusal Dealer::buy(PlayerState& player, const std::string& item, int count) {
    const int before = held(player, item);
    const Refusal result = buy_gear(player, catalog_, stock_.gear, {item, count});
    fresh_[item] += held(player, item) - before;
    return result;
}

Refusal Dealer::sell(PlayerState& player, const std::string& item, int count) {
    const int before = held(player, item);
    int& fresh = fresh_[item];
    const Refusal result = sell_gear(player, catalog_, stock_.gear, {item, count, fresh});
    fresh = std::max(0, fresh - (before - held(player, item)));
    return result;
}

void Dealer::act(PlayerState& player, const Line& line, int amount) {
    Refusal result = Refusal::None;
    if (stock_.kind == Kind::Ships) {
        if (amount > 0) result = buy_ship(player, catalog_, stock_.ships, line.item);
    } else if (line.source == Source::Offer) {
        result = amount > 0 ? buy(player, line.item, amount) : sell(player, line.item, -amount);
    } else if (line.source == Source::Slot && amount < 0) {
        result = unmount_gear(player, line.hardpoint);
    } else if (line.source == Source::Hold && amount > 0) {
        std::string hardpoint;
        result = place_for(player, catalog_, line.item, hardpoint)
                     ? mount_gear(player, catalog_, {line.item, 1}, hardpoint)
                     : Refusal::Type;
    } else if (line.source == Source::Hold) {
        result = sell(player, line.item, -amount);
    }
    message_ = refusal_text(result, german_);
}

std::string Dealer::item(const PlayerState& player) const {
    const std::vector<Line> shown = lines(active_, player);
    const auto row = static_cast<size_t>(chosen_[active_]);
    return row < shown.size() ? shown[row].item : "";
}

bool Dealer::press(int code, PlayerState& player) {
    const bool equipment = stock_.kind == Kind::Equipment;
    if (code == kTab && equipment) {
        active_ = 1 - active_;
        return true;
    }
    const std::vector<Line> shown = lines(active_, player);
    const int count = static_cast<int>(shown.size());
    if (!count) return false;
    chosen_[active_] = std::min(chosen_[active_], count - 1);
    if (code == kUp || code == kDown) {
        chosen_[active_] = (chosen_[active_] + (code == kUp ? count - 1 : 1)) % count;
        return true;
    }
    int amount = 0;
    if (code == kPlus || code == kPadPlus) amount = 1;
    if (code == kMinus || code == kPadMinus) amount = -1;
    if (code == kPageUp) amount = 10;
    if (code == kPageDown) amount = -10;
    if (!amount) return false;
    act(player, shown[static_cast<size_t>(chosen_[active_])], amount);
    return true;
}

bool Dealer::click(Point share, PlayerState& player) {
    const bool equipment = stock_.kind == Kind::Equipment;
    for (int list = 0; list < (equipment ? 2 : 1); ++list) {
        const Layout& place = layout_of(list, equipment);
        if (share.x < place.left || share.x >= place.left + place.wide || share.y < kTop + kRow) continue;
        const std::vector<Line> shown = lines(list, player);
        const int count = static_cast<int>(shown.size());
        const int row = first_row(chosen_[list], count) + static_cast<int>((share.y - kTop - kRow) / kRow);
        if (row >= count || row >= first_row(chosen_[list], count) + kShown) return false;
        active_ = list;
        chosen_[list] = row;
        const float column = place.button > 0 ? (share.x - place.left - place.buttons) / place.button : -1;
        const int amount = column >= 0 && column < 4 ? place.amounts[static_cast<int>(column)] : 0;
        if (amount) act(player, shown[static_cast<size_t>(row)], amount);
        return true;
    }
    return false;
}

const char* Dealer::title_of(int list) const {
    if (stock_.kind != Kind::Equipment) return german_ ? "Schiffe" : "Ships";
    if (list == 0) return german_ ? "Angebot" : "Offer";
    return german_ ? "Dein Schiff" : "Your ship";
}

void Dealer::draw_list(Painter& painter, int list, const PlayerState& player) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const Layout& place = layout_of(list, stock_.kind == Kind::Equipment);
    const std::vector<Line> shown = lines(list, player);
    const int count = static_cast<int>(shown.size());
    const int size = static_cast<int>(0.028f * h);
    const int chosen = std::min(chosen_[list], std::max(0, count - 1));
    const int first = first_row(chosen, count), last = std::min(count, first + kShown);
    const bool active = list == active_;
    painter.fill(
        {place.left * w, kTop * h, place.wide * w, static_cast<float>(std::max(1, last - first) + 1) * kRow * h},
        active ? 0xD0182438u : 0xB0101828u);
    const auto text = [&](float x, int row, const std::string& words, std::uint32_t color) {
        painter.text({(place.left + x) * w, (kTop + static_cast<float>(row) * kRow + 0.008f) * h}, words, size, color);
    };
    text(place.name, 0, title_of(list), 0xFF7088A0u);
    for (int i = first; i < last; ++i) {
        const Line& line = shown[static_cast<size_t>(i)];
        const int row = i - first + 1;
        const bool here = active && i == chosen;
        const std::uint32_t color = here ? 0xFFFFFFFFu : line.dim ? 0xFF808890u : 0xFF90B8E0u;
        if (i == chosen)
            painter.fill({place.left * w, (kTop + static_cast<float>(row) * kRow) * h, place.wide * w, kRow * h},
                         here ? 0x60406890u : 0x30406890u);
        text(place.name, row, line.name, color);
        text(place.value, row, line.value, color);
        text(place.count, row, line.count, color);
        for (int button = 0; button < 4 && place.amounts[button]; ++button) {
            const int amount = place.amounts[button];
            text(place.buttons + static_cast<float>(button) * place.button + 0.006f, row,
                 (amount > 0 ? "+" : "") + std::to_string(amount), color);
        }
    }
}

void Dealer::draw_details(Painter& painter, const PlayerState& player) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const std::vector<Line> shown = lines(0, player);
    if (shown.empty()) return;
    const Line& line = shown[static_cast<size_t>(std::min(chosen_[0], static_cast<int>(shown.size()) - 1))];
    const auto package = catalog_.packages.find(line.item);
    if (package == catalog_.packages.end()) return;
    const Hull* hull = catalog_.hull(package->second.ship);
    const int size = static_cast<int>(0.028f * h);
    std::vector<std::string> words = {line.name};
    if (hull) {
        words.push_back(std::string(german_ ? "Klasse " : "Class ") + std::to_string(hull->ship_class));
        words.push_back(std::string(german_ ? "Laderaum " : "Hold ") + std::to_string(hull->hold));
        words.push_back(std::string(german_ ? "Aufhängepunkte " : "Hardpoints ") + std::to_string(hull->slots.size()));
    }
    words.push_back(std::string(german_ ? "Eintausch " : "Trade-in ") + money(ship_worth(player, catalog_)));
    for (const Mounted& part : package->second.fittings)
        if (const Gear* piece = catalog_.find(part.item))
            if (piece->mountable() && words.size() < static_cast<size_t>(kShown)) words.push_back(name_of(part.item));
    painter.fill({0.62f * w, kTop * h, 0.35f * w, static_cast<float>(words.size() + 1) * kRow * h}, 0xD0101828u);
    for (size_t i = 0; i < words.size(); ++i)
        painter.text({0.63f * w, (kTop + static_cast<float>(i + 1) * kRow * 0.5f + 0.01f) * h}, words[i], size,
                     i == 0 ? 0xFFFFFFFFu : 0xFF90B8E0u);
}

void Dealer::draw(Painter& painter, const PlayerState& player) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.028f * h);
    const Hull* hull = catalog_.hull(player.ship);
    const std::string ship = hull && !hull->name.empty() ? hull->name : player.ship;
    painter.fill({0.03f * w, 0.06f * h, 0.94f * w, kRow * h}, 0xD0101828u);
    painter.text({0.04f * w, 0.066f * h},
                 ship + "    " + (german_ ? "Laderaum " : "Hold ") +
                     std::to_string(static_cast<int>(catalog_.hold_volume(player.cargo))) + "/" +
                     std::to_string(hull ? hull->hold : 0) + "    " + money(player.money),
                 size, 0xFFFFFFFFu);
    const bool equipment = stock_.kind == Kind::Equipment;
    draw_list(painter, 0, player);
    if (equipment)
        draw_list(painter, 1, player);
    else
        draw_details(painter, player);
    if (!message_.empty()) painter.text({0.04f * w, 0.8f * h}, message_, size, 0xFFFFC060u);
    const char* hint =
        equipment ? (german_ ? "Tab: Liste   Auf/Ab: wählen   +: kaufen oder einbauen   -: verkaufen oder ausbauen"
                             : "Tab: list   Up/Down: choose   +: buy or mount   -: sell or take off")
                  : (german_ ? "Auf/Ab: wählen   +: kaufen, das alte Schiff wird angerechnet"
                             : "Up/Down: choose   +: buy, the old ship is taken in part payment");
    painter.text({0.04f * w, 0.84f * h}, hint, static_cast<int>(0.022f * h), 0xFF707880u);
}

}  // namespace fl
