#include "data/fields.h"

#include <algorithm>
#include <cmath>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

Vec3 triple(const std::vector<IniValue>& values, size_t first) {
    const auto at = [&](size_t i) { return i < values.size() ? number(values[i]) : 0.0f; };
    return {at(first), at(first + 1), at(first + 2)};
}

Vec3 vector_of(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry ? triple(entry->values, 0) : Vec3{};
}

// The [Zone] sections of a system by lower-case nickname.
using Zones = std::map<std::string, Zone>;

Zones read_zones(const std::vector<IniSection>& system) {
    Zones zones;
    for (const IniSection& section : system)
        if (same_name(section.name, "Zone")) zones.emplace(lower(text_value(section, "nickname")), read_zone(section));
    return zones;
}

// The sections of the file that an [Asteroids] or [Nebula] section names, with the zone it fills.
struct Filling {
    Region region;
    std::vector<IniSection> sections;
};

bool read_filling(const Install& install, const Zones& zones, const IniSection& use, Filling& filling) {
    const auto zone = zones.find(lower(text_value(use, "zone")));
    const std::string path = resolve(install.data_dir, text_value(use, "file"));
    if (zone == zones.end() || path.empty()) return false;
    filling.region.zone = zone->second;
    filling.sections = parse_ini(read_file(path));
    for (const IniSection& section : filling.sections) {
        if (!same_name(section.name, "Exclusion Zones")) continue;
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "exclusion") || entry.values.empty()) continue;
            const auto cut = zones.find(lower(entry.values[0].text));
            if (cut != zones.end()) filling.region.exclusions.push_back(cut->second);
        }
    }
    return true;
}

AsteroidField read_field(const Filling& filling) {
    AsteroidField field;
    field.region = filling.region;
    for (const IniSection& section : filling.sections) {
        if (same_name(section.name, "Field")) {
            field.cube = value_of(section, "cube_size");
            field.fill = value_of(section, "fill_dist");
            field.empty = value_of(section, "empty_cube_frequency");
        }
        if (!same_name(section.name, "Cube")) continue;
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "asteroid") && !entry.values.empty())
                field.rocks.push_back({lower(entry.values[0].text), triple(entry.values, 1), triple(entry.values, 4)});
    }
    return field;
}

Nebula read_nebula(const Filling& filling) {
    Nebula nebula;
    nebula.region = filling.region;
    for (const IniSection& section : filling.sections) {
        if (same_name(section.name, "NebulaLight") && find_entry(section, "ambient"))
            nebula.ambient = vector_of(section, "ambient") * (1.0f / 255.0f);
        if (!same_name(section.name, "Fog") || value_of(section, "fog_enabled") == 0) continue;
        nebula.fog_near = value_of(section, "near");
        nebula.fog_far = value_of(section, "distance");
        const Vec3 colour = vector_of(section, "color");
        nebula.color = 0xFF000000u | static_cast<std::uint32_t>(colour.x) << 16 |
                       static_cast<std::uint32_t>(colour.y) << 8 | static_cast<std::uint32_t>(colour.z);
    }
    return nebula;
}

}  // namespace

Zone read_zone(const IniSection& section) {
    Zone zone;
    zone.position = vector_of(section, "pos");
    zone.turn = turned(vector_of(section, "rotate"));
    zone.size = vector_of(section, "size");
    const IniEntry* size = find_entry(section, "size");
    if (size && size->values.size() == 1) zone.size = {zone.size.x, zone.size.x, zone.size.x};
    const std::string shape = lower(text_value(section, "shape"));
    if (shape == "ellipsoid") zone.shape = Zone::Shape::Ellipsoid;
    if (shape == "box") zone.shape = Zone::Shape::Box;
    if (shape == "cylinder") zone.shape = Zone::Shape::Cylinder;
    if (shape == "ring") zone.shape = Zone::Shape::Ring;
    zone.music = text_value(section, "music");
    return zone;
}

std::vector<Zone> read_music_zones(const std::vector<IniSection>& system) {
    std::vector<Zone> zones;
    for (const IniSection& section : system)
        if (same_name(section.name, "Zone") && !text_value(section, "music").empty())
            zones.push_back(read_zone(section));
    return zones;
}

std::string zone_music(const std::vector<Zone>& zones, Vec3 point) {
    const Zone* smallest = nullptr;
    for (const Zone& zone : zones)
        if ((!smallest || zone.radius() < smallest->radius()) && zone.depth(point) < 1) smallest = &zone;
    return smallest ? smallest->music : std::string();
}

float Zone::radius() const {
    switch (shape) {
        case Shape::Sphere:
            return size.x;
        case Shape::Ellipsoid:
            return std::max({size.x, size.y, size.z});
        case Shape::Box:
            return length(size) / 2;
        case Shape::Cylinder:
            return std::hypot(size.x, size.y / 2);
        case Shape::Ring:
            return std::hypot(size.x, size.z / 2);
    }
    return 0;
}

float Zone::depth(Vec3 point) const {
    const Vec3 p = unturn_direction(turn, point - position);
    const auto share = [](float along, float half) { return half > 0 ? std::abs(along) / half : 2.0f; };
    switch (shape) {
        case Shape::Sphere:
            return share(length(p), size.x);
        case Shape::Ellipsoid:
            return length({share(p.x, size.x), share(p.y, size.y), share(p.z, size.z)});
        case Shape::Box:
            return std::max({share(p.x, size.x / 2), share(p.y, size.y / 2), share(p.z, size.z / 2)});
        case Shape::Cylinder:
            return std::max(share(length({p.x, 0, p.z}), size.x), share(p.y, size.y / 2));
        case Shape::Ring: {
            const float out = length({p.x, 0, p.z});
            return out < size.y ? 2.0f : std::max(share(out, size.x), share(p.y, size.z / 2));
        }
    }
    return 2;
}

bool Region::holds(Vec3 point) const {
    if (zone.depth(point) >= 1) return false;
    return std::none_of(exclusions.begin(), exclusions.end(), [&](const Zone& cut) { return cut.depth(point) < 1; });
}

float Nebula::share(Vec3 point) const {
    const float depth = region.zone.depth(point);
    if (depth >= 1) return 0;
    if (depth <= 0 || fog_far <= 0) return 1;
    const float from_middle = length(point - region.zone.position);
    return std::min(1.0f, (from_middle / depth - from_middle) / fog_far);
}

Fields load_fields(const Install& install, const std::string& system) {
    const std::vector<IniSection> sections = read_system(install, system);
    const Zones zones = read_zones(sections);
    Fields fields;
    for (const IniSection& section : sections) {
        const bool rocks = same_name(section.name, "Asteroids");
        Filling filling;
        if ((!rocks && !same_name(section.name, "Nebula")) || !read_filling(install, zones, section, filling)) continue;
        if (rocks) {
            AsteroidField field = read_field(filling);
            if (field.cube > 0 && !field.rocks.empty()) fields.asteroids.push_back(std::move(field));
        } else {
            const Nebula nebula = read_nebula(filling);
            if (nebula.fog_far > nebula.fog_near) fields.nebulae.push_back(nebula);
        }
    }
    return fields;
}

std::map<std::string, Archetype> load_rock_archetypes(const Install& install) {
    std::map<std::string, Archetype> archetypes;
    const std::string path = resolve(install.data_dir, "solar/asteroidarch.ini");
    if (path.empty()) return archetypes;
    for (const IniSection& section : parse_ini(read_file(path))) {
        if (!same_name(section.name, "Asteroid") && !same_name(section.name, "AsteroidMine")) continue;
        Archetype rock{"ASTEROID", text_value(section, "DA_archetype"), {}, 0, {}};
        for (const IniEntry& entry : section.entries)
            if (same_name(entry.name, "material_library") && !entry.values.empty())
                rock.materials.push_back(entry.values[0].text);
        archetypes.emplace(lower(text_value(section, "nickname")), rock);
    }
    return archetypes;
}

}  // namespace fl
