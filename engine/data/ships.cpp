#include "data/ships.h"

#include <cctype>
#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"

namespace fl {
namespace {

bool same(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

std::string value_of(const IniSection& section, const char* name) {
    for (const IniEntry& entry : section.entries)
        if (same(entry.name, name) && !entry.values.empty()) return entry.values[0].text;
    return "";
}

std::string require_file(const Install& install, const std::string& name) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) throw std::runtime_error("missing game file: " + name);
    return path;
}

ShipArch read_ship(const Install& install, const IniSection& section, const std::string& nickname) {
    ShipArch ship;
    ship.nickname = nickname;
    ship.model = require_file(install, value_of(section, "DA_archetype"));
    for (const IniEntry& entry : section.entries)
        if (same(entry.name, "material_library") && !entry.values.empty())
            ship.materials.push_back(require_file(install, entry.values[0].text));
    return ship;
}

}  // namespace

ShipArch find_ship(const Install& install, const std::string& nickname) {
    for (const DataFile& file : install.data_files) {
        if (file.key != "ships" || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path)))
            if (same(section.name, "Ship") && same(value_of(section, "nickname"), nickname))
                return read_ship(install, section, nickname);
    }
    throw std::runtime_error("unknown ship: " + nickname);
}

}  // namespace fl
