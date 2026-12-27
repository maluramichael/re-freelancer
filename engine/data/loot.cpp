#include "data/loot.h"

#include <algorithm>
#include <cmath>

#include "assets/ini.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"

namespace fl {
namespace {

template <class Use>
void for_sections(const Install& install, const char* key, Use use) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) use(section);
    }
}

float value_at(const IniEntry& entry, size_t i, float otherwise = 0) {
    return i < entry.values.size() ? number(entry.values[i]) : otherwise;
}

std::string nickname_of(const IniSection& section) {
    return lower(text_value(section, "nickname"));
}

bool lootable_item(const IniSection& section) {
    const IniEntry* entry = find_entry(section, "lootable");
    return entry && !entry->values.empty() &&
           (number(entry->values[0]) != 0 || same_name(entry->values[0].text, "true"));
}

bool kind_of(const std::string& section, ItemKind& kind) {
    if (same_name(section, "Commodity"))
        kind = ItemKind::Commodity;
    else if (same_name(section, "RepairKit"))
        kind = ItemKind::RepairKit;
    else if (same_name(section, "ShieldBattery"))
        kind = ItemKind::ShieldBattery;
    else if (same_name(section, "Munition") || same_name(section, "Mine") || same_name(section, "CounterMeasure"))
        kind = ItemKind::Ammunition;
    else if (same_name(section, "Gun") || same_name(section, "MineDropper") || same_name(section, "ShieldGenerator") ||
             same_name(section, "Thruster") || same_name(section, "Engine") || same_name(section, "Power") ||
             same_name(section, "CounterMeasureDropper") || same_name(section, "Scanner") ||
             same_name(section, "Tractor") || same_name(section, "CloakingDevice") || same_name(section, "Armor") ||
             same_name(section, "CargoPod"))
        kind = ItemKind::Equipment;
    else
        return false;
    return true;
}

void read_loot_props(const Install& install, LootTable& table) {
    const std::string path = resolve(install.data_dir, "MISSIONS/LootProps.ini");
    if (path.empty()) return;
    for (const IniSection& section : parse_ini(read_file(path))) {
        if (same_name(section.name, "mLootProps")) {
            const IniEntry* entry = find_entry(section, "drop_properties");
            if (!entry || entry->values.size() < 6) continue;
            table.rules[nickname_of(section)] = {value_at(*entry, 0), to_int(value_at(*entry, 4)),
                                                 to_int(value_at(*entry, 5))};
        }
        if (!same_name(section.name, "PhantomLoot")) continue;
        const IniEntry* range = find_entry(section, "toughness_range");
        const IniEntry* count = find_entry(section, "num_to_drop");
        if (!range || !count || range->values.size() < 2 || count->values.size() < 2) continue;
        PhantomRule rule;
        rule.item = nickname_of(section);
        rule.level_low = to_int(value_at(*range, 0));
        rule.level_high = to_int(value_at(*range, 1));
        const IniEntry* chance = find_entry(section, "percent_chance");
        rule.percent = chance ? value_at(*chance, 0) : 0;
        rule.fewest = to_int(value_at(*count, 0));
        rule.most = to_int(value_at(*count, 1));
        table.phantoms.push_back(rule);
    }
}

void read_equipment(const Install& install, LootTable& table) {
    for_sections(install, "equipment", [&](const IniSection& section) {
        const std::string nickname = nickname_of(section);
        if (nickname.empty()) return;
        if (same_name(section.name, "LootCrate")) {
            LootCrate crate;
            const std::string model = text_value(section, "da_archetype");
            const std::string material = text_value(section, "material_library");
            crate.model = model.empty() ? std::string() : resolve(install.data_dir, model);
            crate.material = material.empty() ? std::string() : resolve(install.data_dir, material);
            crate.lod_ranges = numbers(section, "LODranges");
            table.crates[nickname] = crate;
            return;
        }
        ItemKind kind = ItemKind::Equipment;
        if (!kind_of(section.name, kind)) return;
        table.kinds[nickname] = kind;
        if (const IniEntry* name = find_entry(section, "ids_name"))
            table.names[nickname] = static_cast<std::uint32_t>(to_int(value_at(*name, 0)));
        if (lootable_item(section)) table.lootable.insert(nickname);
        const std::string look = lower(text_value(section, "loot_appearance"));
        if (!look.empty()) table.look[nickname] = look;
        const IniEntry* volume = find_entry(section, "volume");
        if (volume) table.volumes[nickname] = value_at(*volume, 0);
    });
}

}  // namespace

ItemKind LootTable::kind(const std::string& item) const {
    const auto found = kinds.find(lower(item));
    return found == kinds.end() ? ItemKind::Equipment : found->second;
}

float LootTable::volume(const std::string& item) const {
    const auto found = volumes.find(lower(item));
    return found == volumes.end() ? 0.0f : found->second;
}

const LootCrate* LootTable::crate_of(const std::string& item) const {
    const auto appearance = look.find(lower(item));
    if (appearance == look.end()) return nullptr;
    const auto found = crates.find(appearance->second);
    return found == crates.end() ? nullptr : &found->second;
}

LootTable load_loot_table(const Install& install) {
    LootTable table;
    read_equipment(install, table);
    read_loot_props(install, table);
    return table;
}

std::map<std::string, int> load_pilot_levels(const Install& install) {
    std::map<std::string, int> levels;
    const std::string path = resolve(install.data_dir, "MISSIONS/npcships.ini");
    if (path.empty()) return levels;
    for (const IniSection& section : parse_ini(read_file(path))) {
        const std::string level = text_value(section, "level");
        if (!same_name(section.name, "NPCShipArch") || level.size() < 2) continue;
        levels.emplace(lower(text_value(section, "loadout")), std::atoi(level.c_str() + 1));
    }
    return levels;
}

float Dice::next() {
    state_ = state_ * 1664525u + 1013904223u;
    return static_cast<float>(state_ >> 8) / 16777216.0f;
}

int Dice::between(int a, int b) {
    const int low = std::min(a, b), high = std::max(a, b);
    const long long span = static_cast<long long>(high) - low + 1;
    const long long rolled = low + static_cast<long long>(next() * static_cast<float>(span));
    return static_cast<int>(std::min<long long>(high, rolled));
}

namespace {

void add(std::vector<Drop>& drops, const std::string& item, int count) {
    for (Drop& drop : drops)
        if (drop.item == item) {
            drop.count += count;
            return;
        }
    drops.push_back({item, count});
}

}  // namespace

std::vector<Drop> roll_drops(const LootTable& table, const std::vector<Carried>& carried, int level, Dice& dice) {
    std::vector<Drop> drops;
    for (const Carried& have : carried) {
        const bool lootable =
            table.kinds.count(have.item) && (table.kind(have.item) == ItemKind::Commodity ||
                                             table.lootable.count(have.item) || table.look.count(have.item));
        const auto rule = table.rules.find(have.item);
        if (!lootable || rule == table.rules.end() || rule->second.percent <= 0) continue;
        if (dice.next() * 100 >= rule->second.percent) continue;
        const int count = std::min(have.count, dice.between(rule->second.fewest, rule->second.most));
        if (count > 0) add(drops, have.item, count);
    }
    for (const PhantomRule& phantom : table.phantoms) {
        if (level < phantom.level_low || level > phantom.level_high) continue;
        if (dice.next() * 100 >= phantom.percent) continue;
        const int count = dice.between(phantom.fewest, phantom.most);
        if (count > 0) add(drops, phantom.item, count);
    }
    return drops;
}

float cargo_volume(const std::map<std::string, int>& cargo, const LootTable& table) {
    float total = 0;
    for (const auto& entry : cargo) total += table.volume(entry.first) * static_cast<float>(entry.second);
    return total;
}

int stow(Stowage stowage, const LootTable& table, const std::string& item, int count) {
    const std::string name = lower(item);
    const float volume = table.volume(name);
    int room = count;
    if (volume > 0)
        room = static_cast<int>(
            std::floor((static_cast<float>(stowage.hold) - cargo_volume(stowage.cargo, table)) / volume + 1e-4f));
    if (table.kind(name) == ItemKind::Ammunition) {
        const auto held = stowage.cargo.find(name);
        room = std::min(room, kMostAmmo - (held == stowage.cargo.end() ? 0 : held->second));
    }
    const int taken = std::max(0, std::min(count, room));
    if (taken > 0) stowage.cargo[name] += taken;
    return taken;
}

}  // namespace fl
