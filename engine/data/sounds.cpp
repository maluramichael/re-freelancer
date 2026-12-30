#include "data/sounds.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <set>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "data/flight_stats.h"
#include "data/universe.h"

namespace fl {
namespace {

// Every section of the files of one kind of [Data].
void each_section(const Install& install, const char* key, const std::function<void(const IniSection&)>& take) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) take(section);
    }
}

float value_at(const IniEntry& entry, size_t index) {
    return index < entry.values.size() ? number(entry.values[index]) : 0.0f;
}

void take_engine(const IniSection& section, EngineSounds& sounds) {
    sounds.start = text_value(section, "character_start_sound");
    sounds.loop = text_value(section, "character_loop_sound");
    sounds.rumble = text_value(section, "rumble_sound");
    sounds.kill = text_value(section, "engine_kill_sound");
    sounds.cruise_start = text_value(section, "cruise_start_sound");
    sounds.cruise_loop = text_value(section, "cruise_loop_sound");
    sounds.cruise_stop = text_value(section, "cruise_stop_sound");
    if (const IniEntry* range = find_entry(section, "rumble_atten_range")) {
        sounds.rumble_idle = value_at(*range, 0);
        sounds.rumble_full = value_at(*range, 1);
    }
}

}  // namespace

float decibel(float db) {
    return std::pow(10.0f, db / 20.0f);
}

SystemMusic read_system_music(const std::vector<IniSection>& system) {
    for (const IniSection& section : system)
        if (same_name(section.name, "Music"))
            return {text_value(section, "space"), text_value(section, "danger"), text_value(section, "battle")};
    return {};
}

SystemMusic load_system_music(const Install& install, const std::string& system) {
    return read_system_music(read_system(install, system));
}

SoundBank::SoundBank(const Install& install) : data_dir_(install.data_dir) {
    each_section(install, "sounds", [this](const IniSection& section) {
        const std::string nickname = lower(text_value(section, "nickname"));
        const std::string file = text_value(section, "file");
        if (nickname.empty() || file.empty()) return;
        const IniEntry* attenuation = find_entry(section, "attenuation");
        sounds_.emplace(nickname, SoundDef{file, attenuation ? value_at(*attenuation, 0) : 0.0f,
                                           same_name(text_value(section, "type"), "music"),
                                           same_name(text_value(section, "type"), "voice")});
    });
}

const SoundDef* SoundBank::find(const std::string& nickname) const {
    const auto found = sounds_.find(lower(nickname));
    return found == sounds_.end() ? nullptr : &found->second;
}

std::shared_ptr<const Clip> SoundBank::clip(const std::string& nickname) {
    const std::string key = lower(nickname);
    const auto known = clips_.find(key);
    if (known != clips_.end()) return known->second;
    std::shared_ptr<const Clip>& clip = clips_[key];
    const SoundDef* sound = find(key);
    const std::string path = sound ? resolve(data_dir_, sound->file) : std::string();
    if (path.empty()) return clip;
    try {
        const Bytes bytes = read_file(path);
        clip = std::make_shared<const Clip>(decode_wave({bytes.data(), bytes.size()}));
    } catch (const std::exception& error) {
        std::printf("%s: %s\n", sound->file.c_str(), error.what());
    }
    return clip;
}

float SoundBank::gain(const std::string& nickname) const {
    const SoundDef* sound = find(nickname);
    return sound ? decibel(sound->attenuation) : 1.0f;
}

EngineSounds load_engine_sounds(const Install& install, const std::string& loadout) {
    const std::set<std::string> equipment = loadout_equipment(install, loadout);
    EngineSounds sounds;
    each_section(install, "equipment", [&](const IniSection& section) {
        if (same_name(section.name, "Engine") && equipment.count(lower(text_value(section, "nickname"))))
            take_engine(section, sounds);
    });
    return sounds;
}

// A weapon names its ammunition (projectile_archetype), and the ammunition names the sound of the shot.
std::map<std::string, WeaponSounds> load_weapon_sounds(const Install& install) {
    std::map<std::string, std::string> shots;                              // by ammunition
    std::map<std::string, std::pair<std::string, std::string>> launchers;  // ammunition and dry sound
    each_section(install, "equipment", [&](const IniSection& section) {
        const std::string nickname = lower(text_value(section, "nickname"));
        const std::string shot = text_value(section, "one_shot_sound");
        const std::string ammunition = lower(text_value(section, "projectile_archetype"));
        if (!shot.empty()) shots[nickname] = shot;
        if (!ammunition.empty()) launchers[nickname] = {ammunition, text_value(section, "dry_fire_sound")};
    });
    std::map<std::string, WeaponSounds> weapons;
    for (const auto& launcher : launchers) {
        const auto shot = shots.find(launcher.second.first);
        if (shot != shots.end()) weapons[launcher.first] = {shot->second, launcher.second.second};
    }
    return weapons;
}

std::map<std::string, std::string> load_open_sounds(const Install& install) {
    std::map<std::string, std::string> sounds;
    each_section(install, "solar", [&](const IniSection& section) {
        const std::string sound = text_value(section, "open_sound");
        if (!sound.empty()) sounds[lower(text_value(section, "nickname"))] = sound;
    });
    return sounds;
}

}  // namespace fl
