// The hold in flight: what the tractor beam may bring in, the list of what is there, and throwing it out.

#include "core/text.h"
#include "game/voyage.h"

namespace fl {

// The room the tractor beam may fill: what the hold has left.
void Voyage::collect_loot() {
    skirmish_.set_room(static_cast<float>(hold()) - cargo_volume(player_.cargo, skirmish_.loot_table()));
}

int Voyage::hold() {
    if (hold_ >= 0) return hold_;
    hold_ = 0;
    try {
        hold_ = load_flight_stats(install_, player_.ship, "msn_playerloadout").hold;
    } catch (const std::exception& error) {
        std::printf("hold: %s\n", error.what());
    }
    return hold_;
}

bool Voyage::click_hud(Point share) {
    if (!docked_.empty() || window_open() || letterbox_ > 0 || looks_away()) return false;
    return skirmish_.click(share, space_);
}

const Catalog& Voyage::catalog() {
    if (!catalog_) catalog_ = std::make_unique<Catalog>(load_catalog(install_, texts_));
    return *catalog_;
}

// Kits and batteries leave the hold as they are used (server.dll 0x06ce7210 takes them off the stack).
void Voyage::fight_key(int code, bool shift) {
    const Skirmish::Kits before = skirmish_.kits();
    skirmish_.press(code, shift);
    const Skirmish::Kits after = skirmish_.kits();
    player_.hull = skirmish_.hull();
    use_up(ItemKind::RepairKit, before.repairs - after.repairs);
    use_up(ItemKind::ShieldBattery, before.batteries - after.batteries);
}

void Voyage::use_up(ItemKind kind, int count) {
    if (count <= 0) return;
    for (auto held = player_.cargo.begin(); count > 0 && held != player_.cargo.end();) {
        if (skirmish_.loot_table().kind(held->first) != kind) {
            ++held;
            continue;
        }
        const int used = std::min(count, held->second);
        count -= used;
        held->second -= used;
        held = held->second ? std::next(held) : player_.cargo.erase(held);
    }
    skirmish_.stock(player_.cargo);  // else a ship that enters the fight again (a jump) would bring them back
}

// What is fired leaves the hold (common.dll 0x0629a0a0 takes it off the stack): ammunition has no second count.
void Voyage::tick_fight(const Trigger& trigger) {
    const auto aboard = [this] {
        const Battle* fight = skirmish_.fight();
        const Fighter* own = fight ? fight->find(skirmish_.player()) : nullptr;
        return own ? own->ammo : std::map<std::string, int>();
    };
    const auto before = aboard();
    skirmish_.tick(space_, trigger);
    player_.hull = skirmish_.hull();
    const auto after = aboard();
    bool fired = false;
    for (const auto& [item, had] : before) {
        const auto left = after.find(item);
        const auto held = player_.cargo.find(item);
        if (left == after.end() || left->second >= had || held == player_.cargo.end()) continue;
        fired = true;
        held->second -= had - left->second;
        if (held->second <= 0) player_.cargo.erase(held);
    }
    if (!fired) return;
    skirmish_.stock(player_.cargo);  // else a repair would bring it back
    list_hold();
}

void Voyage::list_hold() {
    hold_lines_.clear();
    if (!hold_list_.open()) return;
    hold();
    for (const auto& entry : player_.cargo) {
        if (entry.second <= 0) continue;
        const Gear* gear = catalog().find(entry.first);
        hold_lines_.push_back({entry.first, gear && !gear->name.empty() ? gear->name : entry.first, entry.second,
                               skirmish_.loot_table().volume(entry.first)});
    }
}

void Voyage::toggle_hold_list() {
    try {
        hold_list_.show(!hold_list_.open());
        list_hold();
        if (hold_list_.open()) map_.close();
    } catch (const std::exception& error) {
        hold_list_.show(false);
        std::printf("hold: %s\n", error.what());
    }
}

int Voyage::jettison(const std::string& item, int count) {
    const std::string name = lower(item);
    const auto held = player_.cargo.find(name);
    if (!docked_.empty() || space_.current_order() == Order::Lane || held == player_.cargo.end()) return 0;
    const int thrown = std::min(count, held->second);
    if (thrown <= 0) return 0;
    held->second -= thrown;
    if (!held->second) player_.cargo.erase(held);
    bay_.throw_out(name, thrown);
    skirmish_.stock(player_.cargo);  // the fight has what the hold has
    list_hold();
    return thrown;
}

void Voyage::shut_bay() {
    bay_.give_back(player_.cargo);
    bay_.shut();
    skirmish_.lower_shield(false);
    skirmish_.stock(player_.cargo);
    list_hold();
}

void Voyage::tick_bay() {
    if (bay_.busy() && space_.current_order() == Order::Lane) shut_bay();
    const Crate crate = bay_.step(space_.ship());
    if (crate.count) {
        skirmish_.join(space_);  // crates drift only where there is a fight, even one without enemies
        skirmish_.loot().spawn(crate.item, crate.count, crate.position, crate.velocity);
    }
    skirmish_.lower_shield(bay_.shield_off());
}

}  // namespace fl
