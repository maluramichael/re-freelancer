// What combat needs from the INI files: the effects they name (DATA/FX) and the guns with their projectiles
// (DATA/EQUIPMENT/weapon_equip.ini). The files are those Freelancer.ini lists (docs/formate.md).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "data/install.h"

namespace fl {

// [VisEffect]: one effect of one .ale file and the texture libraries it draws with.
struct VisEffect {
    std::string alchemy;                // path of the .ale file, "" if it is missing
    std::uint32_t crc = 0;              // of the effect inside it (ale_id)
    std::vector<std::string> textures;  // paths
};

// [Effect]: what a gun or an engine names.
struct NamedEffect {
    std::string visual;  // a VisEffect, lower case; "" for none
    std::string beam;    // a beam of beam_effects.ini; "" for none
    std::string type;    // an EffectType, lower case
    std::string sound;   // snd_effect: a [Sound] nickname, lower case; "" for none
};

// [EffectType] of effect_types.ini. `pbubble` names two distances; the original goes from the far one to the near one
// with a level of detail that starts, and here stays, at the near one (docs/original.md).
struct EffectType {
    double run_time = 0;  // seconds, below 0: until it ends by itself
    float range = 0;      // metres, not drawn from further away
};

// [BeamSpear] and [BeamBolt] of beam_effects.ini: the streak a laser shot is drawn as. Lengths are metres, colours
// ARGB with full alpha. A spear is tip and tail, a bolt has a core of `core_length` between them.
struct BeamStyle {
    bool bolt = false;
    float tip_length = 0, core_length = 0, tail_length = 0;
    float head_width = 0, core_width = 0, sec_core_width = 0;
    std::uint32_t tip = 0, core = 0, outer = 0, tail = 0, sec_core = 0, sec_outer = 0;
    float head_brightness = 1, trail_brightness = 1;
    std::string head_texture, trail_texture;  // names in beam.txm; not used by our own drawing
    float flash_size = 0;
};

struct EffectCatalogue {
    std::map<std::string, VisEffect> visuals;    // by lower-case nickname
    std::map<std::string, NamedEffect> effects;  // by lower-case nickname
    std::map<std::string, EffectType> types;     // by lower-case nickname
    std::map<std::string, BeamStyle> beams;      // by lower-case nickname
    std::vector<std::string> shape_libraries;    // effect_shapes.ini: textures any effect may use

    // The particles behind an [Effect] name, or behind a [VisEffect] name no [Effect] has; nullptr if there are none.
    const VisEffect* visual(const std::string& effect) const;
    // Its type; nullptr if it has none.
    const EffectType* type(const std::string& effect) const;
    // The [Sound] nickname of an [Effect], "" if it has none.
    std::string sound(const std::string& effect) const;
    // The beam behind an [Effect] name; nullptr if it has none.
    const BeamStyle* beam(const std::string& effect) const;
};

// Throws std::runtime_error if a listed INI file cannot be read.
EffectCatalogue load_effect_catalogue(const Install& install);

// What a mount shoots. Missiles and torpedoes are [Gun]s whose [Munition] has a [Motor]; mines and countermeasures come
// from their own droppers.
enum class Weapon { Gun, Missile, Torpedo, Mine, Countermeasure };

// [Gun] with its [Munition] and, for a munition that bursts, its [Explosion]. Lengths are metres, times seconds.
struct GunArch {
    float muzzle_velocity = 0;
    double refire_delay = 0;  // between two shots
    float power_usage = 0;    // energy per shot
    double lifetime = 0;      // of the projectile
    float hull_damage = 0, energy_damage = 0;
    float blast_radius = 0;     // 0 for a projectile that only hits
    float motor_accel = 0;      // of a missile
    double motor_delay = 0;     // until the motor starts
    double motor_lifetime = 0;  // how long it burns
    bool seeks = false;         // follows its target
    bool needs_ammo = false;
    Weapon kind = Weapon::Gun;
    std::string ammo;  // nickname of the [Munition], [Mine] or [CounterMeasure] it uses, lower case
    // Missiles: how far and how wide the seeker sees, how fast the missile turns, and the proximity fuse.
    float seek_range = 0, seek_cone = 0, turn_rate = 0, fuse = 0;  // metres, radians (half the opening), rad/s
    // Mines: they drift to a ship within `mine_seek`, at most `mine_speed`, and spare their owner for `safe_time`.
    float mine_seek = 0, mine_speed = 0, mine_accel = 0, drag = 0;
    double safe_time = 0;
    // Countermeasures: the share of the missiles within `decoy_range` that follow one.
    float diversion = 0, decoy_range = 0;
    std::string weapon_type;        // what the shield modifiers name
    std::string flash_effect;       // at the muzzle, an [Effect] name
    std::string projectile_effect;  // flies with the shot
    std::string hit_effect;         // where it strikes

    // How far a shot gets before it is gone: straight ahead, from a ship at rest.
    float range() const;
};

// Every [Gun] by lower-case nickname.
std::map<std::string, GunArch> load_guns(const Install& install);
// Every [MineDropper] and [CounterMeasureDropper] by lower-case nickname.
std::map<std::string, GunArch> load_droppers(const Install& install);

}  // namespace fl
