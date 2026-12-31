#include "game/sector.h"

#include <algorithm>

#include "assets/mesh.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

// A trade lane ring has no docking sphere in the data, yet ships dock there.
constexpr float kLaneRadius = 150;

// The .sur has the name of the model.
const std::vector<Solid>* solids_of(const Install& install, const std::string& model_name, Sector& sector,
                                    const std::string& archetype) {
    std::unique_ptr<std::vector<Solid>>& solids = sector.solids[archetype];
    if (!solids) {
        const std::string name = model_name.substr(0, model_name.find_last_of('.')) + ".sur";
        const std::string path = resolve(install.data_dir, name);
        const auto asset = sector.scenery.assets.find(archetype);
        solids = path.empty() || asset == sector.scenery.assets.end()
                     ? std::make_unique<std::vector<Solid>>()
                     : std::make_unique<std::vector<Solid>>(load_solids(path, asset->second->model));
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

std::optional<Mat4> hardpoint(const Asset* asset, const std::string& name) {
    if (asset)
        for (const Hardpoint& point : asset->model.hardpoints)
            if (same_name(point.name, name)) return point.transform;
    return std::nullopt;
}

Vec3 place_of(const Thing& thing, const Mat4& point) {
    return transform_point(thing.world, transform_point(point, {}));
}

// The hardpoints of the cameras end in the letter of the docking point (freelancer.exe 0x00543f00, 0x00543d50).
std::optional<Vec3> port_camera(const Thing& thing, const Asset* asset, const std::string& name, size_t port) {
    const std::optional<Mat4> point = hardpoint(asset, name + static_cast<char>('A' + port));
    if (!point) return std::nullopt;
    return place_of(thing, *point);
}

// Ships are launched from the docking point they dock at, out of a ring from its second one (server.dll 0x06d00830).
void place_ports(Thing& thing, const Archetype& archetype, const Asset* asset) {
    size_t port = 0;
    std::optional<Mat4> point = hardpoint(asset, archetype.docks.front().hardpoint);
    if (same_name(archetype.type, "DOCKING_RING") && archetype.docks.size() > 1)
        if (const std::optional<Mat4> second = hardpoint(asset, archetype.docks[1].hardpoint)) {
            port = 1;
            point = second;
        }
    if (point) {
        thing.launch_mount = place_of(thing, *point);
        thing.launch_way = normalize(transform_direction(thing.world, transform_direction(*point, {0, 0, 1})));
    }
    thing.dock_camera = port_camera(thing, asset, "HpDockCam", 0);
    thing.launch_camera = port_camera(thing, asset, "HpLaunchCam", port);
    if (!thing.launch_camera) thing.launch_camera = port_camera(thing, asset, "HpDockCam", port);
}

// Two points in front of a berth lead into it. At most stations they lie on the axis of the mount, but a battleship is
// entered from below. Where they do not lie in one line with the mount (the gas miners) the axis has to do.
std::optional<Vec3> berth_way(const Thing& thing, const Asset* asset) {
    const std::optional<Mat4> first = hardpoint(asset, "HpDockPointA01"), second = hardpoint(asset, "HpDockPointA02");
    if (!first || !second) return std::nullopt;
    const Vec3 way = normalize(place_of(thing, *first) - thing.mount);
    if (dot(way, normalize(place_of(thing, *second) - thing.mount)) < 0.9f) return std::nullopt;
    return way;
}

// Ships come to a mount along one of its axes, from the side that points away from `from`.
void place_mount(Thing& thing, const Archetype& archetype, const Asset* asset, Vec3 from) {
    thing.mount = thing.object.position;
    Vec3 axis{0, 0, 1};
    if (!archetype.docks.empty()) {
        thing.mount_radius = archetype.docks.front().radius;
        if (const std::optional<Mat4> point = hardpoint(asset, archetype.docks.front().hardpoint)) {
            thing.mount = place_of(thing, *point);
            axis = transform_direction(*point, axis);
        }
    }
    axis = normalize(transform_direction(thing.world, axis));
    // A berth has its door on the side away from the station, wherever the planet is; only a ring looks to the planet.
    if (!archetype.docks.empty() && same_name(archetype.docks.front().kind, "berth")) from = thing.object.position;
    thing.outward = dot(axis, thing.mount - from) < 0 ? axis * -1.0f : axis;
    thing.launch_mount = thing.mount;
    thing.launch_way = thing.outward;
    if (archetype.docks.empty()) return;
    thing.flies_on = archetype.docking_camera;
    if (const std::optional<Vec3> way = berth_way(thing, asset)) thing.outward = *way;
    place_ports(thing, archetype, asset);
    // From below into a bay whose launches are level: nose in, the other way round than it comes out (seen in footage).
    const Vec3 up = transform_direction(thing.world, {0, 1, 0});
    if (std::fabs(dot(thing.outward, up)) > 0.9f && std::fabs(dot(thing.launch_way, up)) < 0.1f)
        thing.level = thing.launch_way * -1.0f;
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

bool clear_of_things(const Sector& sector, Vec3 at, float margin) {
    return std::none_of(sector.things.begin(), sector.things.end(),
                        [&](const Thing& thing) { return length(thing.object.position - at) < thing.radius + margin; });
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
