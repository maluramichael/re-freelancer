// Which sound of the player's game belongs to what: the [Sound] entries of the files Freelancer.ini lists as "sounds",
// and the names that engines, weapons and solar archetypes give them (docs/formate.md, sound).
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "assets/wave.h"
#include "data/install.h"

namespace fl {

struct SoundDef {
    std::string file;       // below DATA, as written
    float attenuation = 0;  // decibel (assumed unit), 0 or below
    bool music = false;     // "type = music": follows the setting for music
    bool speech = false;    // "type = voice": somebody speaks
};

class SoundBank {
public:
    explicit SoundBank(const Install& install);
    // nullptr for an unknown nickname.
    const SoundDef* find(const std::string& nickname) const;
    // Decoded on first use; nullptr if there is no such sound or its file cannot be read.
    std::shared_ptr<const Clip> clip(const std::string& nickname);
    // The attenuation as a factor for the mixer, 1 for an unknown nickname.
    float gain(const std::string& nickname) const;

private:
    std::string data_dir_;
    std::map<std::string, SoundDef> sounds_;  // by nickname in lower case
    std::map<std::string, std::shared_ptr<const Clip>> clips_;
};

// The nicknames an engine gives its sounds, "" where it names none.
struct EngineSounds {
    std::string start, loop, rumble, kill;
    std::string cruise_start, cruise_loop, cruise_stop;
    float rumble_idle = 0, rumble_full = 0;  // decibel on top, at no throttle and at full throttle (assumed)
};

struct WeaponSounds {
    std::string fire;  // of its ammunition
    std::string dry;   // empty magazine, "" for most
};

float decibel(float db);  // as a factor

// The music of a star system, the nicknames of sounds; "" where it names none.
struct SystemMusic {
    std::string space, danger, battle;
};

SystemMusic read_system_music(const std::vector<IniSection>& system);  // [Music] of a system file
// Throws std::runtime_error for an unknown system.
SystemMusic load_system_music(const Install& install, const std::string& system);

// Of the engine in that loadout. Throws std::runtime_error for an unknown loadout.
EngineSounds load_engine_sounds(const Install& install, const std::string& loadout);
// Guns, mine and countermeasure droppers, by nickname in lower case.
std::map<std::string, WeaponSounds> load_weapon_sounds(const Install& install);
// What a docking ring or jump gate sounds like when it opens, by archetype in lower case.
std::map<std::string, std::string> load_open_sounds(const Install& install);

}  // namespace fl
