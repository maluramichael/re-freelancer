#include "assets/solid.h"

#include <algorithm>
#include <cstdio>
#include <exception>

#include "assets/sur.h"
#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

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

// The part of the segment inside the hull begins at the last plane it comes in through; -1 if it goes out before that.
float enters_one(const Solid& solid, Vec3 from, Vec3 way) {
    if (solid.planes.empty()) return -1;
    float in = 0, out = 1;
    for (const Solid::Plane& plane : solid.planes) {
        const float outside = dot(plane.normal, from) - plane.offset;
        const float along = dot(plane.normal, way);
        if (outside > 0 && along >= 0) return -1;
        if (along < 0) in = std::max(in, outside / -along);
        if (along > 0) out = std::min(out, -outside / along);
        if (in > out) return -1;
    }
    // A flat hull (the shield domes are made of single triangles) has two planes and nothing around them.
    return length(from + way * in - solid.center) <= solid.radius * 1.01f + 1 ? in : -1;
}

}  // namespace

std::vector<Solid> load_solids(const std::string& sur_path, const Model& model) {
    std::vector<Solid> solids;
    try {
        const Bytes bytes = read_file(sur_path);
        for (const SurPart& part : parse_sur({bytes.data(), bytes.size()})) {
            Mat4 to_model;
            for (const ModelPart& named : model.parts)
                if (part.id != 0 && name_crc(named.name) == part.id) to_model = named.transform;
            for (const SurHull& hull : part.hulls)
                if (hull.points.size() > 2) solids.push_back(make_solid(hull, to_model));
        }
    } catch (const std::exception& error) {
        std::printf("no collision shape %s: %s\n", sur_path.c_str(), error.what());
    }
    return solids;
}

float enters(const std::vector<Solid>& solids, Vec3 from, Vec3 to) {
    float first = -1;
    for (const Solid& solid : solids) {
        const float at = enters_one(solid, from, to - from);
        if (at >= 0 && (first < 0 || at < first)) first = at;
    }
    return first;
}

}  // namespace fl
