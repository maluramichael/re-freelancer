#include "game/sector.h"

#include <algorithm>
#include <cstdio>

#include "assets/mesh.h"
#include "assets/sur.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

// A trade lane ring has no docking sphere in the data, yet ships dock there.
constexpr float kLaneRadius = 150;

Solid make_solid(const SurHull& hull, const Mat4& to_model) {
    Solid solid;
    std::vector<Vec3> points;
    points.reserve(hull.points.size());
    for (const Vec3 point : hull.points) points.push_back(transform_point(to_model, point));
    for (const Vec3 point : points) solid.center = solid.center + point * (1.0f / static_cast<float>(points.size()));
    for (const Vec3 point : points) solid.radius = std::max(solid.radius, length(point - solid.center));
    for (const auto& triangle : hull.triangles) {
        const Vec3 a = points[triangle[0]];
        const Vec3 normal = normalize(cross(points[triangle[1]] - a, points[triangle[2]] - a));
        if (length(normal) > 0.5f) solid.planes.push_back({normal, dot(normal, a)});
    }
    return solid;
}

// The hulls of the .sur beside a model, each part placed as its model part is.
std::unique_ptr<std::vector<Solid>> load_solids(const std::string& sur_path, const Model& model) {
    auto solids = std::make_unique<std::vector<Solid>>();
    try {
        const Bytes bytes = read_file(sur_path);
        for (const SurPart& part : parse_sur({bytes.data(), bytes.size()})) {
            Mat4 to_model;
            for (const ModelPart& named : model.parts)
                if (part.id != 0 && name_crc(named.name) == part.id) to_model = named.transform;
            for (const SurHull& hull : part.hulls)
                if (hull.points.size() > 2) solids->push_back(make_solid(hull, to_model));
        }
    } catch (const std::exception& error) {
        std::printf("no collision shape %s: %s\n", sur_path.c_str(), error.what());
    }
    return solids;
}

// The .sur has the name of the model.
const std::vector<Solid>* solids_of(const Install& install, const std::string& model_name, Sector& sector,
                                    const std::string& archetype) {
    std::unique_ptr<std::vector<Solid>>& solids = sector.solids[archetype];
    if (!solids) {
        const std::string name = model_name.substr(0, model_name.find_last_of('.')) + ".sur";
        const std::string path = resolve(install.data_dir, name);
        const auto asset = sector.scenery.assets.find(archetype);
        solids = path.empty() || asset == sector.scenery.assets.end() ? std::make_unique<std::vector<Solid>>()
                                                                      : load_solids(path, asset->second->model);
    }
    return solids->empty() ? nullptr : solids.get();
}

float reach(const Thing& thing, const Asset* asset) {
    if (thing.solids) {
        float radius = 0;
        for (const Solid& solid : *thing.solids) radius = std::max(radius, length(solid.center) + solid.radius);
        return radius;
    }
    if (!asset) return 0;
    Vec3 center;
    float radius = 0;
    model_bounds(asset->model, center, radius);
    return length(center) + radius;
}

// Ships come to a mount along one of its axes, from the side that points away from `from`.
void place_mount(Thing& thing, const Archetype& archetype, const Asset* asset, Vec3 from) {
    thing.mount = thing.object.position;
    Vec3 axis{0, 0, 1};
    if (!archetype.docks.empty()) {
        thing.mount_radius = archetype.docks.front().radius;
        if (asset)
            for (const Hardpoint& point : asset->model.hardpoints)
                if (same_name(point.name, archetype.docks.front().hardpoint)) {
                    thing.mount = transform_point(
                        thing.world, {point.transform.m[0][3], point.transform.m[1][3], point.transform.m[2][3]});
                    axis = {point.transform.m[0][2], point.transform.m[1][2], point.transform.m[2][2]};
                }
    }
    axis = normalize(transform_direction(thing.world, axis));
    // A berth has its door on the side away from the station, wherever the planet is; only a ring looks to the planet.
    if (!archetype.docks.empty() && same_name(archetype.docks.front().kind, "berth")) from = thing.object.position;
    thing.outward = dot(axis, thing.mount - from) < 0 ? axis * -1.0f : axis;
}

Vec3 nearest_planet(const StarSystem& system, const std::map<std::string, Archetype>& archetypes, Vec3 to,
                    Vec3 otherwise) {
    float best = 8000;  // further away it says nothing about the side to come from
    Vec3 found = otherwise;
    for (const SystemObject& object : system.objects) {
        const auto archetype = archetypes.find(object.archetype);
        if (archetype == archetypes.end() || !same_name(archetype->second.type, "PLANET")) continue;
        if (length(object.position - to) < best) {
            best = length(object.position - to);
            found = object.position;
        }
    }
    return found;
}

// Every kind of rock the fields of the system use, loaded once.
void load_rocks(const Install& install, Sector& sector) {
    const std::map<std::string, Archetype> archetypes = load_rock_archetypes(install);
    for (const AsteroidField& field : sector.fields.asteroids)
        for (const Rock& rock : field.rocks) {
            const auto found = archetypes.find(rock.archetype);
            if (found == archetypes.end() || sector.rock_kinds.count(rock.archetype) != 0) continue;
            std::unique_ptr<Asset>& asset = sector.scenery.assets[rock.archetype];
            asset = load_asset(install, found->second);
            RockKind& kind = sector.rock_kinds[rock.archetype];
            kind.asset = asset.get();
            kind.thing.type = "ASTEROID";
            kind.thing.solids = solids_of(install, found->second.model, sector, rock.archetype);
            kind.thing.radius = reach(kind.thing, kind.asset);
        }
}

}  // namespace

int Sector::find(const std::string& nickname) const {
    for (size_t i = 0; i < things.size(); ++i)
        if (same_name(things[i].object.nickname, nickname)) return static_cast<int>(i);
    return -1;
}

int Sector::find_base(const std::string& base) const {
    for (size_t i = 0; i < things.size(); ++i)
        if (things[i].dockable && same_name(things[i].object.dock_with, base)) return static_cast<int>(i);
    return -1;
}

Sector load_sector(const Install& install, const std::string& system) {
    const StarSystem stars = load_system(install, system);
    const std::map<std::string, Archetype> archetypes = load_archetypes(install);
    Sector sector;
    sector.system = stars.nickname;
    sector.name = stars.name;
    sector.scenery = load_scenery(install, stars);
    for (const SystemObject& object : stars.objects) {
        const auto found = archetypes.find(object.archetype);
        if (found == archetypes.end()) continue;
        const Archetype& archetype = found->second;
        Thing thing{object, archetype.type, {}, 0, nullptr, false, {}, {}, 0};
        const Asset* asset = nullptr;
        for (const Body& body : sector.scenery.bodies)
            if (body.nickname == object.nickname) {
                asset = body.asset;
                thing.world = body.world;
            }
        if (!asset) thing.world = translation(object.position);
        const bool planet = same_name(archetype.type, "PLANET"), sun = same_name(archetype.type, "SUN");
        if (!planet && !sun) thing.solids = solids_of(install, archetype.model, sector, object.archetype);
        thing.radius = sun ? archetype.solar_radius : reach(thing, asset);
        const bool lane = same_name(archetype.type, "TRADELANE_RING");
        thing.dockable = lane || !object.dock_with.empty() || !object.goto_system.empty();
        if (thing.dockable)
            place_mount(thing, archetype, asset, nearest_planet(stars, archetypes, object.position, object.position));
        if (lane) thing.mount_radius = kLaneRadius;
        sector.things.push_back(std::move(thing));
    }
    sector.fields = load_fields(install, stars.nickname);
    load_rocks(install, sector);
    return sector;
}

void add_dock(Sector& sector, const Install& install, const SystemObject& object) {
    const std::map<std::string, Archetype> archetypes = load_archetypes(install);
    const auto found = archetypes.find(object.archetype);
    if (found == archetypes.end()) return;
    Thing thing{object, found->second.type, translation(object.position), 0, nullptr, true, {}, {}, 0};
    const StarSystem stars = load_system(install, sector.system);
    place_mount(thing, found->second, nullptr, nearest_planet(stars, archetypes, object.position, object.position));
    sector.things.push_back(std::move(thing));
}

bool collide(const Thing& thing, float ball, Vec3& position, Vec3& velocity) {
    const Vec3 to = position - thing.object.position;
    if (length(to) > thing.radius + ball) return false;
    bool touched = false;
    const auto away = [&](Vec3 normal, float depth) {
        position = position + normal * depth;
        const float inwards = dot(velocity, normal);
        if (inwards < 0) velocity = velocity - normal * inwards;
        touched = true;
    };
    if (!thing.solids) {
        const bool solid = same_name(thing.type, "PLANET") || same_name(thing.type, "SUN");
        if (solid) away(normalize(to), thing.radius + ball - length(to));
        return touched;
    }
    for (const Solid& solid : *thing.solids) {
        const Vec3 local = unturn_direction(thing.world, position - thing.object.position);
        if (solid.planes.empty() || length(local - solid.center) > solid.radius + ball) continue;
        // ponytail: distance to the planes, a bit too far out at edges and corners; a real distance if it matters.
        float nearest = -1e30f;
        Vec3 normal;
        for (const Solid::Plane& plane : solid.planes) {
            const float distance = dot(plane.normal, local) - plane.offset;
            if (distance > nearest) {
                nearest = distance;
                normal = plane.normal;
            }
        }
        if (nearest < ball) away(transform_direction(thing.world, normal), ball - nearest);
    }
    return touched;
}

}  // namespace fl
