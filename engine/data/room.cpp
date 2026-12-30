#include "data/room.h"

#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

std::vector<IniSection> read_data(const Install& install, const std::string& relative) {
    const std::string path = resolve(install.data_dir, relative);
    if (path.empty()) missing_file(relative);
    return parse_ini(read_file(path));
}

// The base file of a base, as DATA/UNIVERSE/universe.ini names it.
std::string base_file(const Install& install, const std::string& base) {
    for (const DataFile& file : install.data_files) {
        if (file.key != "universe") continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) {
            if (same_name(section.name, "Base") && same_name(text_value(section, "nickname"), base))
                return text_value(section, "file");
        }
    }
    throw std::runtime_error("unknown base: " + base);
}

// "music = <name>, oneshot"
bool plays_once(const IniSection& section, const char* key) {
    const IniEntry* entry = find_entry(section, key);
    return entry && entry->values.size() > 1 && same_name(entry->values[1].text, "oneshot");
}

// "scene = all, ambient, Scripts\...thn[, TRAFFIC_PRIORITY]": the traffic scenes are not played.
void take_scene(Room& room, const IniEntry& entry) {
    if (entry.values.size() < 3 || !same_name(entry.values[1].text, "ambient")) return;
    const bool traffic = entry.values.size() > 3 && same_name(entry.values[3].text, "TRAFFIC_PRIORITY");
    (traffic ? room.traffic : room.ambient).push_back(entry.values[2].text);
}

void take_section(Room& room, const IniSection& section) {
    if (same_name(section.name, "Room_Info")) {
        room.set_script = text_value(section, "set_script");
        room.entrance = text_value(section, "goodscart_script");
        room.animation = lower(text_value(section, "animation"));
        for (const IniEntry& entry : section.entries) {
            if (same_name(entry.name, "scene")) take_scene(room, entry);
        }
    } else if (same_name(section.name, "Room_Sound")) {
        room.music = text_value(section, "music");
        room.ambience = text_value(section, "ambient");
        room.music_once = plays_once(section, "music");
        room.ambience_once = plays_once(section, "ambient");
    } else if (same_name(section.name, "Camera")) {
        room.camera = text_value(section, "name");
    } else if (same_name(section.name, "PlayerShipPlacement")) {
        room.ship_place = lower(text_value(section, "name"));
        room.landing = text_value(section, "landing_script");
        room.launching = text_value(section, "launching_script");
    } else if (same_name(section.name, "Hotspot")) {
        room.hotspots.push_back({text_value(section, "name"), text_value(section, "behavior"),
                                 text_value(section, "room_switch"), text_value(section, "set_virtual_room")});
    }
}

}  // namespace

const Room* BaseRooms::room(const std::string& nickname) const {
    for (const Room& candidate : rooms) {
        if (same_name(candidate.nickname, nickname)) return &candidate;
    }
    return nullptr;
}

BaseRooms load_base_rooms(const Install& install, const std::string& base) {
    BaseRooms out;
    for (const IniSection& section : read_data(install, base_file(install, base))) {
        if (same_name(section.name, "BaseInfo")) out.start = text_value(section, "start_room");
        if (!same_name(section.name, "Room")) continue;
        Room room;
        room.nickname = text_value(section, "nickname");
        for (const IniSection& inner : read_data(install, text_value(section, "file"))) take_section(room, inner);
        out.rooms.push_back(std::move(room));
    }
    return out;
}

std::map<std::string, Archetype> load_templates(const Install& install) {
    std::map<std::string, Archetype> out;
    for (const char* file : {"Ships/rtc_shiparch.ini", "Equipment/prop_equip.ini"}) {
        for (const IniSection& section : read_data(install, file)) {
            Archetype archetype;
            archetype.model = text_value(section, "DA_archetype");
            for (const IniEntry& entry : section.entries)
                if (same_name(entry.name, "material_library") && !entry.values.empty())
                    archetype.materials.push_back(entry.values[0].text);
            if (!archetype.model.empty()) out.emplace(lower(text_value(section, "nickname")), std::move(archetype));
        }
    }
    out.erase(kPlayerShip);
    // PetalDB.ini has the last word
    for (const IniSection& section : read_data(install, "PetalDB.ini")) {
        for (const IniEntry& entry : section.entries) {
            if (entry.values.size() < 2) continue;
            Archetype archetype;
            archetype.model = entry.values[1].text;
            out[lower(entry.values[0].text)] = std::move(archetype);
        }
    }
    return out;
}

}  // namespace fl
