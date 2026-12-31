// Order of the six sides and the direction of their textures after Librelancer (MIT, SphFile.cs, QuadSphere.cs).
#include "assets/sphere.h"

#include <array>
#include <cmath>
#include <stdexcept>

namespace fl {
namespace {

constexpr int kSlices = 24;
// Half a texel of a 256 pixel side: the edge must not mix in the opposite edge of the repeating texture.
constexpr float kInset = 1.0f / 512.0f;
constexpr int kSideVertices = (kSlices + 1) * (kSlices + 1);

// A side of the cube: its middle, and the directions in which the texture's u and v grow.
struct Side {
    Vec3 middle, right, down;
};

// M0 to M5: +Z, +X, -Z, -X, +Y, -Y.
constexpr Side kSides[] = {
    {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{1, 0, 0}, {0, 0, -1}, {0, 1, 0}}, {{0, 0, -1}, {-1, 0, 0}, {0, 1, 0}},
    {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}}, {{0, 1, 0}, {1, 0, 0}, {0, 0, -1}}, {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
};

// Point of the cube surface to the ball, spread more evenly than by shortening.
Vec3 to_ball(Vec3 p) {
    const float x = p.x * p.x, y = p.y * p.y, z = p.z * p.z;
    return {p.x * std::sqrt(1 - y / 2 - z / 2 + y * z / 3), p.y * std::sqrt(1 - z / 2 - x / 2 + z * x / 3),
            p.z * std::sqrt(1 - x / 2 - y / 2 + x * y / 3)};
}

void add_vertices(VMesh& mesh, const Side& side, float radius) {
    for (int row = 0; row <= kSlices; ++row) {
        for (int column = 0; column <= kSlices; ++column) {
            const float u = static_cast<float>(column) / kSlices, v = static_cast<float>(row) / kSlices;
            const Vec3 normal = to_ball(side.middle + side.right * (2 * u - 1) + side.down * (2 * v - 1));
            mesh.vertices.push_back(
                {normal * radius, normal, 0xFFFFFFFFu, kInset + u * (1 - 2 * kInset), kInset + v * (1 - 2 * kInset)});
        }
    }
}

// Appends one triangle, turned so that it is counter-clockwise seen from outside.
void add_triangle(VMesh& mesh, size_t base, std::array<std::uint16_t, 3> corners) {
    const Vec3 pa = mesh.vertices[base + corners[0]].position;
    const Vec3 face =
        cross(mesh.vertices[base + corners[1]].position - pa, mesh.vertices[base + corners[2]].position - pa);
    if (dot(face, pa) < 0) std::swap(corners[1], corners[2]);
    mesh.indices.insert(mesh.indices.end(), corners.begin(), corners.end());
}

void add_side(VMesh& mesh, const Side& side, float radius, std::uint32_t material) {
    const size_t base = mesh.vertices.size();
    const size_t first = mesh.indices.size();
    add_vertices(mesh, side, radius);
    constexpr int kRow = kSlices + 1;
    for (int row = 0; row < kSlices; ++row) {
        for (int column = 0; column < kSlices; ++column) {
            const auto corner = static_cast<std::uint16_t>(row * kRow + column);
            const auto right = static_cast<std::uint16_t>(corner + 1);
            const auto below = static_cast<std::uint16_t>(corner + kRow);
            add_triangle(mesh, base, {corner, right, below});
            add_triangle(mesh, base, {right, static_cast<std::uint16_t>(below + 1), below});
        }
    }
    static_assert(kSideVertices * 6 < 65536, "the start vertex of a group has 16 bits");
    mesh.groups.push_back({material, static_cast<std::uint16_t>(base),
                           static_cast<std::uint16_t>(mesh.indices.size() - first), static_cast<std::uint32_t>(first)});
}

std::string text(const UtfNode& leaf) {
    size_t length = 0;
    while (length < leaf.data.size && leaf.data.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(leaf.data.data), length);
}

}  // namespace

Model load_sphere(const Utf& utf) {
    const UtfNode* sphere = utf.root().child("Sphere");
    const UtfNode* radius_node = sphere ? sphere->child("Radius") : nullptr;
    if (!radius_node) throw std::runtime_error("not a planet file");
    const float radius = radius_node->data.read<float>(0);
    if (!(radius > 0)) throw std::runtime_error("planet without a size");

    VMesh mesh;
    for (int i = 0; i < 6; ++i) {
        const UtfNode* material = sphere->child("M" + std::to_string(i));
        if (!material) throw std::runtime_error("planet with a missing side");
        add_side(mesh, kSides[i], radius, name_crc(text(*material)));
    }
    Model model;
    const std::uint32_t id = name_crc("sphere");
    model.meshes.emplace(id, std::move(mesh));
    model.parts.push_back({"Root", Mat4{}, {MeshRef{id, 0, 0, 6, {}, radius, radius}}});
    return model;
}

}  // namespace fl
