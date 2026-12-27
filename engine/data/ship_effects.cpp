#include "data/ship_effects.h"

#include "assets/ini.h"
#include "assets/model.h"
#include "core/files.h"
#include "core/math.h"
#include "core/text.h"
#include "data/ships.h"

namespace fl {
namespace {

const Hardpoint* hardpoint(const Model& model, const std::string& name) {
    for (const Hardpoint& point : model.hardpoints)
        if (same_name(point.name, name)) return &point;
    return nullptr;
}

float number_or(const IniSection& section, const char* name, float fallback) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values[0]) : fallback;
}

// Where the thruster blows, seen from the hardpoint of the ship that holds it.
Mat4 thruster_nozzle(const Install& install, const IniSection& section) {
    const std::string path = resolve(install.data_dir, text_value(section, "DA_archetype"));
    if (path.empty()) return {};
    const Model model = load_model(Utf::parse(read_file(path)));
    const Hardpoint* held = hardpoint(model, text_value(section, "HP_child"));
    const Hardpoint* nozzle = hardpoint(model, text_value(section, "hp_particles"));
    if (!nozzle) return {};
    return held ? inverse_rigid(held->transform) * nozzle->transform : nozzle->transform;
}

// What each [Loadout] puts on, and where.
std::map<std::string, std::vector<Mounted>> read_loadouts(const Install& install) {
    std::map<std::string, std::vector<Mounted>> loadouts;
    for (const DataFile& file : install.data_files) {
        if (file.path.empty() || file.key != "loadouts") continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) {
            if (!same_name(section.name, "Loadout")) continue;
            std::vector<Mounted>& held = loadouts[lower(text_value(section, "nickname"))];
            for (const IniEntry& entry : section.entries)
                if (same_name(entry.name, "equip") && !entry.values.empty())
                    held.push_back(
                        {lower(entry.values[0].text), entry.values.size() > 1 ? lower(entry.values[1].text) : ""});
        }
    }
    return loadouts;
}

}  // namespace

EffectFittings::EffectFittings(const Install& install) : install_(install), loadouts_(read_loadouts(install)) {
    for (const DataFile& file : install.data_files) {
        if (file.path.empty() || (file.key != "equipment" && file.key != "ships")) continue;
        for (const IniSection& section : parse_ini(read_file(file.path))) {
            const std::string nickname = lower(text_value(section, "nickname"));
            const std::string particles = text_value(section, "particles");
            if (same_name(section.name, "Ship"))
                nozzles_[nickname] = to_int(number_or(section, "num_exhaust_nozzles", 0));
            if (same_name(section.name, "Engine"))
                engines_[nickname] = {text_value(section, "flame_effect"), text_value(section, "trail_effect"),
                                      text_value(section, "trail_effect_player")};
            if (same_name(section.name, "Thruster") && !particles.empty())
                thrusters_[nickname] = {particles, thruster_nozzle(install, section)};
            if (same_name(section.name, "AttachedFX") && !particles.empty())
                attached_[nickname] = {particles, same_name(text_value(section, "use_throttle"), "true")};
            // The game has one kind of lane.
            if (same_name(section.name, "TradeLane"))
                lane_ = {text_value(section, "tl_ring_active"), text_value(section, "tl_player_travel"),
                         text_value(section, "tl_ship_travel"), text_value(section, "tl_ship_exit")};
        }
    }
}

std::vector<EffectMount> EffectFittings::of(const std::string& ship, const std::vector<Mounted>& equipment) const {
    const Model model = load_model(Utf::parse(read_file(find_ship(install_, ship).model)));
    const auto count = nozzles_.find(lower(ship));
    std::vector<EffectMount> mounts;
    const auto add = [&mounts](const std::string& effect, const Mat4& place, EffectDrive drive) {
        if (!effect.empty()) mounts.push_back({effect, place, drive});
    };
    for (const Mounted& piece : equipment) {
        const std::string item = lower(piece.item);
        const auto engine = engines_.find(item);
        if (engine != engines_.end())
            for (int i = 1; count != nozzles_.end() && i <= count->second; ++i) {
                const Hardpoint* nozzle = hardpoint(model, "HpEngine0" + std::to_string(i));
                if (!nozzle) continue;
                add(engine->second.flame, nozzle->transform, EffectDrive::Flame);
                add(engine->second.trail, nozzle->transform, EffectDrive::Trail);
                add(engine->second.player_trail, nozzle->transform, EffectDrive::PlayerTrail);
            }
        const Hardpoint* holder = hardpoint(model, piece.hardpoint);
        if (!holder) continue;
        const auto thruster = thrusters_.find(item);
        if (thruster != thrusters_.end())
            add(thruster->second.particles, holder->transform * thruster->second.nozzle, EffectDrive::Thruster);
        const auto attached = attached_.find(item);
        if (attached != attached_.end())
            add(attached->second.particles, holder->transform,
                attached->second.throttle ? EffectDrive::Throttle : EffectDrive::Steady);
    }
    return mounts;
}

std::vector<EffectMount> EffectFittings::of_solar(const Model& model, const std::string& loadout) const {
    std::vector<EffectMount> mounts;
    const auto held = loadouts_.find(lower(loadout));
    if (held == loadouts_.end()) return mounts;
    for (const Mounted& piece : held->second) {
        const auto attached = attached_.find(piece.item);
        if (attached == attached_.end()) continue;
        const Hardpoint* holder = hardpoint(model, piece.hardpoint);
        if (!holder && !piece.hardpoint.empty()) continue;
        mounts.push_back({attached->second.particles, holder ? holder->transform : Mat4{}, EffectDrive::Steady});
    }
    return mounts;
}

}  // namespace fl
