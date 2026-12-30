#include "data/reputation.h"

#include <algorithm>

#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

constexpr float kHostile = -0.6f, kFriendly = 0.6f, kSlack = 1e-4f;  // for sums that land on a threshold

template <class Use>
void for_entries(const IniSection& section, const char* name, Use use) {
    for (const IniEntry& entry : section.entries)
        if (same_name(entry.name, name)) use(entry);
}

std::string word_at(const IniEntry& entry, size_t i) {
    return i < entry.values.size() ? lower(entry.values[i].text) : std::string();
}

float number_at(const IniEntry& entry, size_t i) {
    return i < entry.values.size() ? number(entry.values[i]) : 0.0f;
}

std::vector<IniSection> read_sections(const Install& install, const char* name) {
    const std::string path = resolve(install.data_dir, name);
    return path.empty() ? std::vector<IniSection>() : parse_ini(read_file(path));
}

}  // namespace

const Faction* FactionBook::find(const std::string& group) const {
    const auto found = groups.find(lower(group));
    return found == groups.end() ? nullptr : &found->second;
}

std::string FactionBook::group_of_loadout(const std::string& loadout) const {
    const auto found = loadout_group.find(lower(loadout));
    return found == loadout_group.end() ? std::string() : found->second;
}

FactionBook load_factions(const Install& install) {
    FactionBook book;
    for (const IniSection& section : read_sections(install, "MISSIONS/faction_prop.ini")) {
        const std::string group = lower(text_value(section, "affiliation"));
        if (group.empty() || !same_name(section.name, "FactionProps")) continue;
        Faction& faction = book.groups[group];
        faction.nickname = group;
        faction.lawful = same_name(text_value(section, "legality"), "lawful");
        for_entries(section, "npc_ship", [&](const IniEntry& entry) {
            faction.ships.push_back(word_at(entry, 0));
            book.ship_group[faction.ships.back()] = group;
        });
        for_entries(section, "formation",
                    [&](const IniEntry& entry) { faction.formations[word_at(entry, 0)] = word_at(entry, 1); });
    }
    for (const IniSection& section : read_sections(install, "MISSIONS/empathy.ini")) {
        const auto found = book.groups.find(lower(text_value(section, "group")));
        if (found == book.groups.end() || !same_name(section.name, "RepChangeEffects")) continue;
        for_entries(section, "event",
                    [&](const IniEntry& entry) { found->second.events[word_at(entry, 0)] = number_at(entry, 1); });
        for_entries(section, "empathy_rate",
                    [&](const IniEntry& entry) { found->second.empathy[word_at(entry, 0)] = number_at(entry, 1); });
    }
    for (const IniSection& section : read_sections(install, "initialworld.ini")) {
        const auto found = book.groups.find(lower(text_value(section, "nickname")));
        if (found == book.groups.end() || !same_name(section.name, "Group")) continue;
        for_entries(section, "rep",
                    [&](const IniEntry& entry) { found->second.toward[word_at(entry, 1)] = number_at(entry, 0); });
    }
    // A loadout flown by ships of several groups goes to the first in alphabetical order (assumed; 15 of 147 are like
    // that).
    for (const IniSection& section : read_sections(install, "MISSIONS/npcships.ini")) {
        if (!same_name(section.name, "NPCShipArch")) continue;
        const auto group = book.ship_group.find(lower(text_value(section, "nickname")));
        if (group == book.ship_group.end()) continue;
        std::string& known = book.loadout_group[lower(text_value(section, "loadout"))];
        if (known.empty() || group->second < known) known = group->second;
    }
    return book;
}

Attitude attitude_of(float standing) {
    if (standing <= kHostile + kSlack) return Attitude::Hostile;
    return standing >= kFriendly - kSlack ? Attitude::Friendly : Attitude::Neutral;
}

bool standing_of(const IniValue& value, float& out) {
    struct Level {
        const char* name;
        float value;
    };
    static const Level levels[] = {{"REP_FRIEND_MAXIMUM", 1.0f},   {"REP_FRIEND_THRESHOLD", 0.6f},
                                   {"REP_NEUTRAL_FRIENDLY", 0.2f}, {"REP_NEUTRAL", 0.0f},
                                   {"REP_NEUTRAL_HOSTILE", -0.2f}, {"REP_HOSTILE_THRESHOLD", -0.6f},
                                   {"REP_HOSTILE_MAXIMUM", -1.0f}};
    for (const Level& level : levels)
        if (same_name(value.text, level.name)) {
            out = level.value;
            return true;
        }
    out = number(value);
    return value.type != IniValue::Type::String || value.text.find_first_not_of("-.0123456789") == std::string::npos;
}

float Reputation::of(const std::string& group) const {
    const auto found = standing.find(lower(group));
    return found == standing.end() ? 0.0f : found->second;
}

Reputation start_reputation(const FactionBook& book, const std::string& home) {
    Reputation reputation;
    const Faction* faction = book.find(home);
    if (faction) reputation.standing = faction->toward;
    return reputation;
}

bool happen(const FactionBook& book, Reputation& reputation, const std::string& group, const std::string& event) {
    const Faction* faction = book.find(group);
    if (!faction) return false;
    const auto change = faction->events.find(lower(event));
    if (change == faction->events.end()) return false;
    const auto move = [&](const std::string& who, float by) {
        float& value = reputation.standing[who];
        value = std::max(-1.0f, std::min(1.0f, value + by));
    };
    move(faction->nickname, change->second);
    for (const auto& other : faction->empathy)
        if (other.second != 0 && other.first != faction->nickname) move(other.first, change->second * other.second);
    return true;
}

}  // namespace fl
