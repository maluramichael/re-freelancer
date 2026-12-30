#include "data/moving.h"

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

// Calls `use` for every section of every file Freelancer.ini lists under `key`.
template <class Use>
void for_sections(const Install& install, const char* key, Use use) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) use(section);
    }
}

bool shoots(const IniSection& section) {
    return same_name(section.name, "Gun") || same_name(section.name, "MineDropper") ||
           same_name(section.name, "CounterMeasureDropper");
}

// The classes the original derives from its CAttachedEquip (common.dll 0x062930d0), without the cargo pods of
// transports.
bool hangs_outside(const IniSection& section) {
    return shoots(section) || same_name(section.name, "Thruster") || same_name(section.name, "ShieldGenerator");
}

EquipmentLook equipment_look(const Install& install, const IniSection& section) {
    EquipmentLook look;
    look.aims = shoots(section);
    look.lod_ranges[""] = numbers(section, "LODranges");
    for (const IniEntry& entry : section.entries) {
        if (entry.values.empty()) continue;
        const std::string& text = entry.values[0].text;
        if (same_name(entry.name, "DA_archetype")) look.model = resolve(install.data_dir, text);
        if (same_name(entry.name, "material_library")) look.materials.push_back(resolve(install.data_dir, text));
        if (same_name(entry.name, "HP_child")) look.connects = lower(text);
        if (same_name(entry.name, "use_animation")) look.fires = lower(text);
        if (same_name(entry.name, "turn_rate")) look.turn_rate = number(entry.values[0]) * 3.14159265f / 180;
    }
    return look;
}

}  // namespace

std::map<std::string, std::string> load_lasting_motions(const Install& install) {
    std::map<std::string, std::string> motions;
    for_sections(install, "equipment", [&](const IniSection& section) {
        const std::string motion = lower(text_value(section, "use_animation"));
        if (same_name(section.name, "InternalFX") && !motion.empty())
            motions[lower(text_value(section, "nickname"))] = motion;
    });
    return motions;
}

std::map<std::string, std::vector<std::string>> load_loadout_motions(const Install& install) {
    const std::map<std::string, std::string> motions = load_lasting_motions(install);
    std::map<std::string, std::vector<std::string>> loadouts;
    for_sections(install, "loadouts", [&](const IniSection& section) {
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "equip") || entry.values.empty()) continue;
            const auto motion = motions.find(lower(entry.values[0].text));
            if (motion != motions.end()) loadouts[lower(text_value(section, "nickname"))].push_back(motion->second);
        }
    });
    return loadouts;
}

std::map<std::string, EquipmentLook> load_equipment_looks(const Install& install) {
    std::map<std::string, EquipmentLook> looks;
    EquipmentLook* last = nullptr;  // the [lod] sections after a piece name single parts of it
    for_sections(install, "equipment", [&](const IniSection& section) {
        if (same_name(section.name, "lod")) {
            if (last) last->lod_ranges[lower(text_value(section, "obj"))] = numbers(section, "LODranges");
            return;
        }
        last = nullptr;
        if (hangs_outside(section))
            last = &(looks[lower(text_value(section, "nickname"))] = equipment_look(install, section));
    });
    return looks;
}

}  // namespace fl
