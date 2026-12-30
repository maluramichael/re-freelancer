#include "data/combat_data.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>
#include <stdexcept>

#include "assets/ini.h"
#include "assets/model.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"
#include "data/loot.h"
#include "data/ships.h"

namespace fl {
namespace {

constexpr float kDegrees = 3.14159265f / 180;

// Calls `use` for every section of every file Freelancer.ini lists under `key`.
template <class Use>
void listed_sections(const Install& install, const char* key, Use use) {
    for (const DataFile& file : install.data_files) {
        if (file.key != key || file.path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) use(section);
    }
}

float read_number(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values.front()) : 0;
}

std::string nickname_of(const IniSection& section) {
    return lower(text_value(section, "nickname"));
}

ShieldStats read_shield(const IniSection& section) {
    ShieldStats shield;
    shield.capacity = read_number(section, "max_capacity");
    shield.regeneration = read_number(section, "regeneration_rate");
    shield.offline_threshold = read_number(section, "offline_threshold");
    shield.rebuild_delay = read_number(section, "offline_rebuild_time");
    shield.constant_draw = read_number(section, "constant_power_draw");
    shield.rebuild_draw = read_number(section, "rebuild_power_draw");
    shield.type = lower(text_value(section, "shield_type"));
    return shield;
}

GunMount mounted_at(const Model& model, const std::string& name, const std::string& weapon, const GunArch& gun) {
    GunMount mount;
    mount.weapon = weapon;
    mount.gun = gun;
    for (const Hardpoint& point : model.hardpoints) {
        if (!same_name(point.name, name)) continue;
        mount.seat = point.transform;
        mount.muzzle = transform_point(point.transform, {});
        mount.turn_low = point.low;
        mount.turn_high = point.high;
        break;
    }
    return mount;
}

// Replaces the default only if the section has the value.
template <class Number>
void read_if_there(const IniSection& section, const char* name, Number& value) {
    if (find_entry(section, name)) value = read_number(section, name);
}

Gunnery read_gunnery(const IniSection& section) {
    Gunnery gunnery;
    gunnery.burst = read_number(section, "gun_fire_burst_interval_time");
    gunnery.pause = read_number(section, "gun_fire_no_burst_interval_time");
    gunnery.interval = read_number(section, "gun_fire_interval_time");
    gunnery.cone = read_number(section, "gun_fire_accuracy_cone_angle");
    read_if_there(section, "auto_turret_burst_interval_time", gunnery.turret_burst);
    read_if_there(section, "auto_turret_no_burst_interval_time", gunnery.turret_pause);
    read_if_there(section, "auto_turret_interval_time", gunnery.turret_interval);
    read_if_there(section, "gun_range_threshold", gunnery.reach);
    read_if_there(section, "gun_fire_accuracy_power", gunnery.spread);
    read_if_there(section, "gun_fire_accuracy_power_npc", gunnery.npc_spread);
    return gunnery;
}

CloakStats read_cloak(const IniSection& section) {
    CloakStats cloak;
    cloak.fitted = true;
    cloak.appear_time = read_number(section, "cloakin_time");
    cloak.vanish_time = read_number(section, "cloakout_time");
    cloak.appear_effect = text_value(section, "cloakin_fx");
    cloak.vanish_effect = text_value(section, "cloakout_fx");
    return cloak;
}

}  // namespace

const GunArch* main_gun(const ShipSpec& spec) {
    for (const GunMount& mount : spec.guns)
        if (mount.gun.kind == Weapon::Gun && !mount.gun.needs_ammo) return &mount.gun;
    return nullptr;
}

float DamageRules::modifier(const std::string& weapon_type, const std::string& shield_type) const {
    const auto weapon = shield_mods.find(lower(weapon_type));
    if (weapon == shield_mods.end()) return 1;
    const auto factor = weapon->second.find(lower(shield_type));
    return factor == weapon->second.end() ? 1 : factor->second;
}

Armory::Armory(const Install& install) : install_(install), guns_(load_guns(install)) {
    for (const auto& dropper : load_droppers(install)) guns_.emplace(dropper);
    for (const auto& gun : guns_)
        if (gun.second.needs_ammo) ammo_names_.insert(gun.second.ammo);
    read_equipment();
    levels_ = load_pilot_levels(install);
    read_ships();
    read_rules();
    read_pilots();
}

void Armory::read_pilots() {
    for (const char* file : {"MISSIONS/pilots_population.ini", "MISSIONS/pilots_story.ini"}) {
        const std::string path = resolve(install_.data_dir, file);
        if (path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(path))) {
            if (same_name(section.name, "Pilot"))
                pilots_[nickname_of(section)] = {
                    lower(text_value(section, "job_id")), lower(text_value(section, "gun_id")),
                    lower(text_value(section, "missile_id")), lower(text_value(section, "inherit"))};
            if (same_name(section.name, "GunBlock")) guns_of_pilots_[nickname_of(section)] = read_gunnery(section);
            if (same_name(section.name, "MissileBlock"))
                missiles_of_pilots_[nickname_of(section)] = {
                    read_number(section, "missile_launch_interval_time"),
                    read_number(section, "missile_launch_interval_variance_percent")};
            if (!same_name(section.name, "JobBlock")) continue;
            Preferences& prefers = jobs_[nickname_of(section)];
            for (const IniEntry& entry : section.entries)
                if (same_name(entry.name, "attack_preference") && entry.values.size() > 1)
                    prefers.emplace_back(lower(entry.values[0].text), number(entry.values[1]));
        }
    }
}

std::string Armory::pilot_value(const std::string& pilot, std::string PilotData::* field) const {
    std::string at = lower(pilot);
    for (int depth = 0; depth < 8; ++depth) {  // a file that inherits in a circle ends here
        const auto found = pilots_.find(at);
        if (found == pilots_.end()) break;
        if (!(found->second.*field).empty()) return found->second.*field;
        at = found->second.inherit;
    }
    return "";
}

Preferences Armory::preferences(const std::string& pilot) const {
    const auto job = jobs_.find(pilot_value(pilot, &PilotData::job));
    return job != jobs_.end() ? job->second : Preferences();
}

Gunnery Armory::gunnery(const std::string& pilot) const {
    const auto gun = guns_of_pilots_.find(pilot_value(pilot, &PilotData::gun));
    Gunnery gunnery = gun != guns_of_pilots_.end() ? gun->second : Gunnery();
    const auto missile = missiles_of_pilots_.find(pilot_value(pilot, &PilotData::missile));
    if (missile != missiles_of_pilots_.end()) {
        gunnery.missile_interval = missile->second.first;
        gunnery.missile_variance = missile->second.second;
    }
    return gunnery;
}

float Armory::scanner_range(const ShipSpec& spec) const {
    for (const Mounted& mounted : spec.fitted) {
        const auto scanner = scanners_.find(mounted.item);
        if (scanner != scanners_.end()) return scanner->second;
    }
    return 0;
}

std::uint32_t Armory::name_ids(const std::string& arch) const {
    const auto ship = ships_.find(arch);
    return ship != ships_.end() ? ship->second.name : 0;
}

void Armory::read_equipment() {
    listed_sections(install_, "equipment", [this](const IniSection& section) {
        if (same_name(section.name, "ShieldGenerator")) shields_[nickname_of(section)] = read_shield(section);
        if (same_name(section.name, "Power"))
            powers_[nickname_of(section)] = {read_number(section, "capacity"), read_number(section, "charge_rate")};
        if (same_name(section.name, "Tractor")) tractors_[nickname_of(section)] = read_number(section, "max_length");
        if (same_name(section.name, "Scanner")) scanners_[nickname_of(section)] = read_number(section, "range");
        if (same_name(section.name, "CloakingDevice")) cloaks_[nickname_of(section)] = read_cloak(section);
        if (same_name(section.name, "Armor")) armors_[nickname_of(section)] = read_number(section, "hit_pts_scale");
        if (same_name(section.name, "RepairKit")) repair_kits_[nickname_of(section)] = read_number(section, "hit_pts");
        if (same_name(section.name, "ShieldBattery"))
            batteries_[nickname_of(section)] = read_number(section, "hit_pts");
    });
    read_loadouts();
}

void Armory::read_loadouts() {
    listed_sections(install_, "loadouts", [this](const IniSection& section) {
        std::vector<Fitting>& fittings = loadouts_[nickname_of(section)];
        fittings.clear();
        for (const IniEntry& entry : section.entries) {
            if (entry.values.empty()) continue;
            if (same_name(entry.name, "cargo") && entry.values.size() > 1)
                fittings.push_back({lower(entry.values[0].text), "", to_int(number(entry.values[1]))});
            if (!same_name(entry.name, "equip")) continue;
            const std::string hardpoint = entry.values.size() > 1 ? entry.values[1].text : std::string();
            fittings.push_back({lower(entry.values[0].text), lower(hardpoint)});
        }
    });
}

void Armory::read_ships() {
    listed_sections(install_, "ships", [this](const IniSection& section) {
        if (!same_name(section.name, "Ship")) return;
        ships_[nickname_of(section)] = {read_number(section, "hit_pts"), lower(text_value(section, "explosion_arch")),
                                        lower(text_value(section, "type")),
                                        static_cast<std::uint32_t>(to_int(read_number(section, "ids_name")))};
    });
    listed_sections(install_, "solar", [this](const IniSection& section) {
        if (same_name(section.name, "Solar") && read_number(section, "hit_pts") > 0)
            solars_[nickname_of(section)] = {read_number(section, "hit_pts"), read_number(section, "solar_radius"),
                                             text_value(section, "DA_archetype")};
    });
    listed_sections(install_, "explosions", [this](const IniSection& section) {
        const std::string effect = text_value(section, "effect");
        if (same_name(section.name, "explosion") && !effect.empty()) explosions_[nickname_of(section)] = effect;
    });
}

void Armory::read_rules() {
    listed_sections(install_, "weaponmoddb", [this](const IniSection& section) {
        if (!same_name(section.name, "WeaponType")) return;
        std::map<std::string, float>& mods = rules_.shield_mods[nickname_of(section)];
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "shield_mod") && entry.values.size() > 1)
                mods[lower(entry.values[0].text)] = number(entry.values[1]);
    });
    listed_sections(install_, "constants", [this](const IniSection& section) {
        const float cone = read_number(section, "MUZZLE_CONE_ANGLE");
        if (cone > 0) rules_.gun_cone = cone * kDegrees;
        const float share = read_number(section, "HULL_DAMAGE_FACTOR");
        if (same_name(section.name, "ShieldEquipConsts") && share > 0) rules_.hull_to_shield = share;
    });
}

void Armory::fit(ShipSpec& spec, const std::vector<Fitting>& fittings) const {
    const ShipArch arch = find_ship(install_, spec.arch);
    const Model model = load_model(Utf::parse(read_file(arch.model)));
    Vec3 center;
    float radius = 0;
    model_bounds(model, center, radius);
    // ponytail: for the small ships one ball a bit smaller than the box around the model.
    if (radius > 0) spec.radius = radius * 0.7f;
    shape(spec);
    for (const Fitting& fitting : fittings) {
        if (fitting.cargo) {
            carry(spec, fitting);
            continue;
        }
        spec.fitted.push_back({fitting.equipment, fitting.hardpoint});
        const auto tractor = tractors_.find(fitting.equipment);
        if (tractor != tractors_.end()) spec.tractor_range = tractor->second;
        const auto cloak = cloaks_.find(fitting.equipment);
        if (cloak != cloaks_.end()) spec.cloak = cloak->second;
        const auto armor = armors_.find(fitting.equipment);
        if (armor != armors_.end() && armor->second > 0) spec.hull *= armor->second;
        const auto shield = shields_.find(fitting.equipment);
        if (shield != shields_.end()) spec.shield = shield->second;
        const auto power = powers_.find(fitting.equipment);
        if (power != powers_.end()) spec.power = power->second;
        const auto gun = guns_.find(fitting.equipment);
        if (gun != guns_.end()) spec.guns.push_back(mounted_at(model, fitting.hardpoint, gun->first, gun->second));
    }
}

void Armory::carry(ShipSpec& spec, const Fitting& fitting) const {
    spec.cargo[fitting.equipment] += fitting.cargo;
    if (ammo_names_.count(fitting.equipment)) spec.ammo[fitting.equipment] += fitting.cargo;
    const auto kit = repair_kits_.find(fitting.equipment);
    if (kit != repair_kits_.end()) {
        spec.repairs += fitting.cargo;
        spec.repair_hull = kit->second;
    }
    const auto battery = batteries_.find(fitting.equipment);
    if (battery != batteries_.end()) {
        spec.batteries += fitting.cargo;
        spec.battery_shield = battery->second;
    }
}

ShipSpec Armory::fitted(const std::string& arch, const std::vector<Mounted>& mounted,
                        const std::map<std::string, int>& hold) {
    const auto ship = ships_.find(lower(arch));
    if (ship == ships_.end()) throw std::runtime_error("unknown ship: " + arch);
    std::vector<Fitting> fittings;
    std::set<std::string> equipment;
    for (const Mounted& piece : mounted) {
        fittings.push_back({piece.item, piece.hardpoint, 0});
        equipment.insert(piece.item);
    }
    for (const auto& cargo : hold)
        if (cargo.second > 0) fittings.push_back({lower(cargo.first), "", cargo.second});
    ShipSpec spec;
    spec.arch = ship->first;
    spec.type = ship->second.type;
    spec.flight = load_flight_stats(install_, arch, equipment);
    spec.hull = ship->second.hull;
    const auto explosion = explosions_.find(ship->second.explosion);
    if (explosion != explosions_.end()) spec.explosion_effect = explosion->second;
    fit(spec, fittings);
    return spec;
}

void Armory::shape(ShipSpec& spec) const {
    std::string model;
    if (spec.type == "solar") {
        const auto found = solars_.find(spec.arch);
        if (found != solars_.end() && !found->second.model.empty())
            model = resolve(install_.data_dir, found->second.model);
    } else if (spec.type == "gunboat" || spec.type == "cruiser" || spec.type == "capital") {
        model = find_ship(install_, spec.arch).model;
    }
    if (!model.empty()) spec.solids = hulls_beside(model);
}

// The .sur has the name of the model. nullptr if there is none.
std::shared_ptr<const std::vector<Solid>> Armory::hulls_beside(const std::string& model_path) const {
    const auto known = hulls_.find(model_path);
    if (known != hulls_.end()) return known->second;
    std::shared_ptr<const std::vector<Solid>>& kept = hulls_[model_path];
    const size_t name = model_path.find_last_of("/\\") + 1;
    const std::string sur =
        resolve(model_path.substr(0, name), model_path.substr(name, model_path.find_last_of('.') - name) + ".sur");
    if (sur.empty()) return kept;
    std::vector<Solid> solids = load_solids(sur, load_model(Utf::parse(read_file(model_path))));
    if (!solids.empty()) kept = std::make_shared<const std::vector<Solid>>(std::move(solids));
    return kept;
}

float Armory::lift_low(const std::string& weapon) {
    const auto known = lift_lows_.find(weapon);
    if (known != lift_lows_.end()) return known->second;
    if (looks_.empty()) looks_ = load_equipment_looks(install_);
    float& low = lift_lows_[weapon];
    const auto look = looks_.find(weapon);
    if (look == looks_.end() || look->second.model.empty()) return low;
    for (const auto& [part, joint] : load_model(Utf::parse(read_file(look->second.model))).joints)
        if (joint.kind == ModelJoint::Kind::Turn && std::fabs(joint.axis.x) > 0.9f) low = joint.low;
    return low;
}

bool Armory::solar_spec(const std::string& arch, const std::string& loadout, ShipSpec& out) {
    const auto found = solars_.find(lower(arch));
    if (found == solars_.end()) return false;
    const std::string key = lower(arch) + "/" + lower(loadout);
    const auto known = solar_specs_.find(key);
    if (known != solar_specs_.end()) {
        out = known->second;
        return true;
    }
    out = ShipSpec();
    out.arch = found->first;
    out.hull = found->second.hull;
    out.type = "solar";
    shape(out);
    out.radius = std::max(10.0f, found->second.radius * 0.5f);
    const auto fittings = loadouts_.find(lower(loadout));
    if (fittings != loadouts_.end()) {
        const std::string path = resolve(install_.data_dir, found->second.model);
        const Model model = path.empty() ? Model() : load_model(Utf::parse(read_file(path)));
        for (const Fitting& fitting : fittings->second) {
            if (fitting.cargo) continue;
            const auto cloak = cloaks_.find(fitting.equipment);
            if (cloak != cloaks_.end()) out.cloak = cloak->second;
            const auto power = powers_.find(fitting.equipment);
            if (power != powers_.end()) out.power = power->second;
            const auto armor = armors_.find(fitting.equipment);
            if (armor != armors_.end() && armor->second > 0) out.hull *= armor->second;
            const auto gun = guns_.find(fitting.equipment);
            if (gun == guns_.end()) continue;
            out.guns.push_back(mounted_at(model, fitting.hardpoint, gun->first, gun->second));
            out.guns.back().lift_low = lift_low(gun->first);
        }
    }
    solar_specs_[key] = out;
    return true;
}

const ShipSpec& Armory::spec(const std::string& arch, const std::string& loadout) {
    const std::string key = lower(arch) + "/" + lower(loadout);
    const auto found = specs_.find(key);
    if (found != specs_.end()) return found->second;
    const auto ship = ships_.find(lower(arch));
    if (ship == ships_.end()) throw std::runtime_error("unknown ship: " + arch);
    const auto fittings = loadouts_.find(lower(loadout));
    if (fittings == loadouts_.end()) throw std::runtime_error("unknown loadout: " + loadout);

    ShipSpec spec;
    spec.arch = ship->first;
    spec.type = ship->second.type;
    spec.flight = load_flight_stats(install_, arch, loadout);
    spec.hull = ship->second.hull;
    const auto explosion = explosions_.find(ship->second.explosion);
    if (explosion != explosions_.end()) spec.explosion_effect = explosion->second;
    const auto level = levels_.find(lower(loadout));
    if (level != levels_.end()) spec.level = level->second;
    fit(spec, fittings->second);
    return specs_.emplace(key, std::move(spec)).first->second;
}

}  // namespace fl
