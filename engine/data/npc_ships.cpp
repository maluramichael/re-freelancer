#include "data/npc_ships.h"

#include <cstdlib>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {

std::map<std::string, std::set<std::string>> load_ship_classes(const Install& install) {
    std::map<std::string, std::set<std::string>> classes;
    const std::string path = resolve(install.data_dir, "MISSIONS/shipclasses.ini");
    if (path.empty()) return classes;
    for (const IniSection& section : parse_ini(read_file(path))) {
        if (!same_name(section.name, "ShipClass")) continue;
        std::set<std::string>& members = classes[lower(text_value(section, "nickname"))];
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "member") && !entry.values.empty()) members.insert(lower(entry.values[0].text));
    }
    // A member that is a class itself brings its own: until nothing new comes, so a circle ends too.
    for (bool grown = true; grown;) {
        grown = false;
        for (auto& entry : classes) {
            const std::set<std::string> members = entry.second;
            for (const std::string& member : members) {
                const auto inner = classes.find(member);
                if (inner == classes.end()) continue;
                const size_t before = entry.second.size();
                entry.second.insert(inner->second.begin(), inner->second.end());
                grown = grown || entry.second.size() > before;
            }
        }
    }
    return classes;
}

std::map<std::string, NpcShip> load_npc_ships(const Install& install) {
    std::map<std::string, NpcShip> ships;
    const std::string path = resolve(install.data_dir, "MISSIONS/npcships.ini");
    if (path.empty()) return ships;
    for (const IniSection& section : parse_ini(read_file(path))) {
        if (!same_name(section.name, "NPCShipArch")) continue;
        NpcShip ship{lower(text_value(section, "ship_archetype")),
                     lower(text_value(section, "loadout")),
                     lower(text_value(section, "pilot")),
                     {},
                     {}};
        if (const IniEntry* kinds = find_entry(section, "npc_class"))
            for (const IniValue& value : kinds->values) {
                const std::string kind = lower(value.text);
                ship.kinds.insert(kind);
                if (kind.size() > 1 && kind[0] == 'd' && kind.find_first_not_of("0123456789", 1) == std::string::npos)
                    ship.ranks.insert(std::atoi(kind.c_str() + 1));
            }
        ships[lower(text_value(section, "nickname"))] = std::move(ship);
    }
    return ships;
}

}  // namespace fl
