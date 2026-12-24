#include "data/arsenal.h"

#include <algorithm>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

constexpr float kDegrees = 3.14159265f / 180;

// Calls `use` for every section of every file Freelancer.ini lists under `key`.
template <class Use>
void for_sections(const Install& install, const char* key, Use use) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) use(section);
    }
}

std::string path_value(const Install& install, const IniEntry& entry) {
    return entry.values.empty() ? std::string() : resolve(install.data_dir, entry.values.front().text);
}

VisEffect read_visual(const Install& install, const IniSection& section) {
    VisEffect visual;
    for (const IniEntry& entry : section.entries) {
        if (same_name(entry.name, "alchemy")) visual.alchemy = path_value(install, entry);
        if (same_name(entry.name, "effect_crc") && !entry.values.empty())
            visual.crc = static_cast<std::uint32_t>(entry.values.front().integer);
        if (!same_name(entry.name, "textures")) continue;
        const std::string path = path_value(install, entry);
        if (!path.empty()) visual.textures.push_back(path);
    }
    return visual;
}

float value_of(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values.front()) : 0;
}

bool is_true(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    if (!entry || entry->values.empty()) return false;
    return number(entry->values.front()) != 0 || same_name(entry->values.front().text, "true");
}

std::uint32_t color_of(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    if (!entry || entry->values.size() < 3) return 0xFF000000u;
    const auto channel = [&](size_t i) {
        return static_cast<std::uint32_t>(std::max(0.0f, std::min(255.0f, number(entry->values[i]))));
    };
    return 0xFF000000u | channel(0) << 16 | channel(1) << 8 | channel(2);
}

BeamStyle read_beam(const IniSection& section) {
    BeamStyle beam;
    beam.bolt = same_name(section.name, "BeamBolt");
    beam.tip_length = value_of(section, "tip_length");
    beam.core_length = value_of(section, "core_length");
    beam.tail_length = value_of(section, "tail_length");
    beam.head_width = value_of(section, "head_width");
    beam.core_width = value_of(section, "core_width");
    beam.sec_core_width = value_of(section, "sec_core_width");
    beam.tip = color_of(section, "tip_color");
    beam.core = color_of(section, "core_color");
    beam.outer = color_of(section, "outter_color");  // sic: the file spells it so
    beam.tail = color_of(section, "tail_color");
    beam.sec_core = color_of(section, "sec_core_color");
    beam.sec_outer = color_of(section, "sec_outter_color");
    beam.head_brightness = value_of(section, "head_brightness");
    beam.trail_brightness = value_of(section, "trail_brightness");
    beam.head_texture = text_value(section, "head_texture");
    beam.trail_texture = text_value(section, "trail_texture");
    beam.flash_size = value_of(section, "flash_size");
    return beam;
}

// The sections a gun is made of, by lower-case nickname.
struct Parts {
    std::map<std::string, IniSection> guns, droppers, munitions, explosions, motors;
};

Parts read_parts(const Install& install) {
    Parts parts;
    for_sections(install, "equipment", [&](const IniSection& section) {
        const std::string kind = lower(section.name);
        std::map<std::string, IniSection>* into = nullptr;
        if (kind == "gun") into = &parts.guns;
        if (kind == "minedropper" || kind == "countermeasuredropper") into = &parts.droppers;
        if (kind == "munition" || kind == "mine" || kind == "countermeasure") into = &parts.munitions;
        if (kind == "explosion") into = &parts.explosions;
        if (kind == "motor") into = &parts.motors;
        if (into) (*into)[lower(text_value(section, "nickname"))] = section;
    });
    return parts;
}

const IniSection* named(const std::map<std::string, IniSection>& sections, const std::string& name) {
    const auto found = sections.find(lower(name));
    return found == sections.end() ? nullptr : &found->second;
}

void read_munition(const Parts& parts, const IniSection& ammo, GunArch& gun) {
    gun.lifetime = value_of(ammo, "lifetime");
    gun.hull_damage = value_of(ammo, "hull_damage");
    gun.energy_damage = value_of(ammo, "energy_damage");
    gun.seeks = !text_value(ammo, "seeker").empty();
    gun.needs_ammo = is_true(ammo, "requires_ammo");
    gun.fuse = value_of(ammo, "detonation_dist");
    gun.seek_range = value_of(ammo, "seeker_range");
    gun.seek_cone =
        value_of(ammo, "seeker_fov_deg") * kDegrees / 2;     // assumed: the opening is meant, half to each side
    gun.turn_rate = value_of(ammo, "max_angular_velocity");  // assumed: radians per second
    gun.mine_seek = value_of(ammo, "seek_dist");
    gun.mine_speed = value_of(ammo, "top_speed");
    gun.mine_accel = value_of(ammo, "acceleration");
    gun.drag = value_of(ammo, "linear_drag");
    gun.safe_time = value_of(ammo, "owner_safe_time");
    gun.diversion = value_of(ammo, "diversion_pctg") / 100;
    gun.decoy_range = value_of(ammo, "range");
    gun.weapon_type = text_value(ammo, "weapon_type");
    gun.projectile_effect = text_value(ammo, "const_effect");
    gun.hit_effect = text_value(ammo, "munition_hit_effect");
    if (const IniSection* motor = named(parts.motors, text_value(ammo, "motor"))) {
        gun.motor_accel = value_of(*motor, "accel");
        gun.motor_delay = value_of(*motor, "delay");
        gun.motor_lifetime = value_of(*motor, "lifetime");
        // Assumed: a motor means a missile that needs ammunition from the hold, whatever requires_ammo says.
        gun.needs_ammo = true;
    }
    // A bursting projectile has its damage and its effect there.
    if (const IniSection* blast = named(parts.explosions, text_value(ammo, "explosion_arch"))) {
        gun.blast_radius = value_of(*blast, "radius");
        gun.hull_damage += value_of(*blast, "hull_damage");
        gun.energy_damage += value_of(*blast, "energy_damage");
        if (gun.hit_effect.empty()) gun.hit_effect = text_value(*blast, "effect");
    }
}

}  // namespace

const VisEffect* EffectCatalogue::visual(const std::string& effect) const {
    const auto found = effects.find(lower(effect));
    // Scene scripts name many particles by their [VisEffect], which has no [Effect] of its own.
    const auto visual = visuals.find(found == effects.end() ? lower(effect) : found->second.visual);
    return visual == visuals.end() ? nullptr : &visual->second;
}

const EffectType* EffectCatalogue::type(const std::string& effect) const {
    const auto found = effects.find(lower(effect));
    if (found == effects.end()) return nullptr;
    const auto type = types.find(found->second.type);
    return type == types.end() ? nullptr : &type->second;
}

std::string EffectCatalogue::sound(const std::string& effect) const {
    const auto found = effects.find(lower(effect));
    return found == effects.end() ? std::string() : found->second.sound;
}

const BeamStyle* EffectCatalogue::beam(const std::string& effect) const {
    const auto found = effects.find(lower(effect));
    if (found == effects.end() || found->second.beam.empty()) return nullptr;
    const auto style = beams.find(found->second.beam);
    return style == beams.end() ? nullptr : &style->second;
}

EffectCatalogue load_effect_catalogue(const Install& install) {
    EffectCatalogue catalogue;
    for_sections(install, "effects", [&](const IniSection& section) {
        const std::string nickname = lower(text_value(section, "nickname"));
        if (same_name(section.name, "VisEffect")) catalogue.visuals[nickname] = read_visual(install, section);
        if (same_name(section.name, "BeamSpear") || same_name(section.name, "BeamBolt"))
            catalogue.beams[nickname] = read_beam(section);
        if (same_name(section.name, "Effect"))
            catalogue.effects[nickname] = {
                lower(text_value(section, "vis_effect")), lower(text_value(section, "vis_beam")),
                lower(text_value(section, "effect_type")), lower(text_value(section, "snd_effect"))};
        if (same_name(section.name, "EffectType"))
            catalogue.types[nickname] = {value_of(section, "run_time"), value_of(section, "pbubble")};
    });
    for_sections(install, "effect_shapes", [&](const IniSection& section) {
        const IniEntry* file = find_entry(section, "file");
        const std::string path = file ? path_value(install, *file) : std::string();
        if (!path.empty()) catalogue.shape_libraries.push_back(path);
    });
    return catalogue;
}

float GunArch::range() const {
    const double burn = std::max(0.0, std::min(motor_lifetime, lifetime - motor_delay));
    const double coast = std::max(0.0, lifetime - motor_delay - burn);
    return static_cast<float>(muzzle_velocity * lifetime + motor_accel * burn * (burn / 2 + coast));
}

namespace {

// A gun or dropper with its munition; the caller sets `kind`.
GunArch read_gun(const Parts& parts, const IniSection& section) {
    GunArch gun;
    gun.muzzle_velocity = value_of(section, "muzzle_velocity");
    gun.refire_delay = value_of(section, "refire_delay");
    gun.power_usage = value_of(section, "power_usage");
    gun.flash_effect = text_value(section, "flash_particle_name");
    gun.ammo = lower(text_value(section, "projectile_archetype"));
    if (const IniSection* ammo = named(parts.munitions, gun.ammo)) read_munition(parts, *ammo, gun);
    return gun;
}

}  // namespace

std::map<std::string, GunArch> load_guns(const Install& install) {
    const Parts parts = read_parts(install);
    std::map<std::string, GunArch> guns;
    for (const auto& entry : parts.guns) {
        GunArch gun = read_gun(parts, entry.second);
        if (gun.motor_accel > 0 || gun.seeks) {
            const std::string mount = lower(text_value(entry.second, "hp_gun_type"));
            gun.kind = mount.compare(0, 10, "hp_torpedo") == 0 ? Weapon::Torpedo : Weapon::Missile;
        }
        guns.emplace(entry.first, gun);
    }
    return guns;
}

std::map<std::string, GunArch> load_droppers(const Install& install) {
    const Parts parts = read_parts(install);
    std::map<std::string, GunArch> droppers;
    for (const auto& entry : parts.droppers) {
        GunArch gun = read_gun(parts, entry.second);
        gun.kind = same_name(entry.second.name, "MineDropper") ? Weapon::Mine : Weapon::Countermeasure;
        gun.needs_ammo = true;
        droppers.emplace(entry.first, gun);
    }
    return droppers;
}

}  // namespace fl
