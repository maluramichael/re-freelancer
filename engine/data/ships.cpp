#include "data/ships.h"

#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

std::string require_file(const Install& install, const std::string& name) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) throw std::runtime_error("missing game file: " + name);
    return path;
}

ShipArch read_ship(const Install& install, const IniSection& section, const std::string& nickname) {
    ShipArch ship;
    ship.nickname = nickname;
    ship.model = require_file(install, text_value(section, "DA_archetype"));
    ship.lod_ranges = numbers(section, "LODranges");
    const std::string cockpit = text_value(section, "cockpit");
    if (!cockpit.empty()) ship.cockpit = resolve(install.data_dir, cockpit);
    for (const IniEntry& entry : section.entries)
        if (same_name(entry.name, "material_library") && !entry.values.empty())
            ship.materials.push_back(require_file(install, entry.values[0].text));
    return ship;
}

}  // namespace

std::unique_ptr<Asset> load_ship_asset(const ShipArch& ship) {
    const Utf utf = Utf::parse(read_file(ship.model));
    auto asset = std::make_unique<Asset>();
    asset->model = load_model(utf);
    set_lod_ranges(asset->model, {{"", ship.lod_ranges}});
    asset->materials.add(utf);
    for (const std::string& path : ship.materials) asset->materials.add(Utf::parse(read_file(path)));
    return asset;
}

ShipArch find_ship(const Install& install, const std::string& nickname) {
    for (const DataFile& file : install.data_files) {
        if (file.key != "ships" || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path)))
            if (same_name(section.name, "Ship") && same_name(text_value(section, "nickname"), nickname))
                return read_ship(install, section, nickname);
    }
    throw std::runtime_error("unknown ship: " + nickname);
}

}  // namespace fl
