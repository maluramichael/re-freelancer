#include "data/flight_stats.h"

#include <set>
#include <stdexcept>
#include <vector>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

float value_of(const IniSection& section, const char* name, float fallback) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values[0]) : fallback;
}

Vec3 vector_of(const IniSection& section, const char* name, Vec3 fallback) {
    const IniEntry* entry = find_entry(section, name);
    if (!entry || entry->values.size() < 3) return fallback;
    return {number(entry->values[0]), number(entry->values[1]), number(entry->values[2])};
}

// The first section of that nickname in the files of one kind of [Data].
IniSection find_data(const Install& install, const char* key, const std::string& nickname) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path)))
            if (same_name(text_value(section, "nickname"), nickname)) return section;
    }
    throw std::runtime_error("unknown " + std::string(key) + ": " + nickname);
}

void apply_equipment(const IniSection& section, FlightStats& stats) {
    if (same_name(section.name, "Engine")) {
        stats.thrust = value_of(section, "max_force", stats.thrust);
        stats.drag += value_of(section, "linear_drag", 0);
        stats.reverse_share = value_of(section, "reverse_fraction", stats.reverse_share);
        stats.cruise_charge = value_of(section, "cruise_charge_time", stats.cruise_charge);
    }
    if (same_name(section.name, "Thruster")) stats.boost = value_of(section, "max_force", 0);
}

}  // namespace

std::set<std::string> loadout_equipment(const Install& install, const std::string& nickname) {
    const std::string path = resolve(install.data_dir, "ships/loadouts.ini");
    if (path.empty()) throw std::runtime_error("missing game file: ships/loadouts.ini");
    for (const IniSection& section : parse_ini(read_file(path))) {
        if (!same_name(text_value(section, "nickname"), nickname)) continue;
        std::set<std::string> equipment;
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "equip") && !entry.values.empty()) equipment.insert(lower(entry.values[0].text));
        return equipment;
    }
    throw std::runtime_error("unknown loadout: " + nickname);
}

FlightStats load_flight_stats(const Install& install, const std::string& ship, const std::string& loadout) {
    FlightStats stats;
    const IniSection arch = find_data(install, "ships", ship);
    stats.mass = value_of(arch, "mass", stats.mass);
    stats.drag = value_of(arch, "linear_drag", 1);
    stats.strafe = value_of(arch, "strafe_force", stats.strafe);
    stats.hold = static_cast<int>(value_of(arch, "hold_size", 0));
    stats.torque = vector_of(arch, "steering_torque", stats.torque);
    stats.angular_drag = vector_of(arch, "angular_drag", stats.angular_drag);
    stats.inertia = vector_of(arch, "rotation_inertia", stats.inertia);
    if (const IniEntry* camera = find_entry(arch, "camera_offset"))
        if (camera->values.size() >= 2) {
            stats.camera_up = number(camera->values[0]);
            stats.camera_back = number(camera->values[1]);
        }
    stats.boost = 0;  // only with a thruster in the loadout

    const std::set<std::string> equipment = loadout_equipment(install, loadout);
    for (const DataFile& file : install.data_files) {
        if (file.key != "equipment" || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path)))
            if (equipment.count(lower(text_value(section, "nickname")))) apply_equipment(section, stats);
    }
    return stats;
}

}  // namespace fl
