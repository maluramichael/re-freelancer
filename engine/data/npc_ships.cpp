#include "data/npc_ships.h"

#include <cstdlib>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {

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
