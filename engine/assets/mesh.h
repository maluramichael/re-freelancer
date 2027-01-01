// Meshes of the game: the VMeshData blocks of a VMeshLibrary and the VMeshRef records that pick parts of them
// (docs/formate.md).
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/byte_view.h"
#include "core/math.h"

namespace fl {

struct Vertex {
    Vec3 position;
    Vec3 normal;
    std::uint32_t color = 0xFFFFFFFFu;  // ARGB; before u and v, as the Direct3D vertex format wants it
    float u = 0, v = 0;
};

struct VertexRange {
    std::uint32_t first = 0;
    std::uint32_t count = 0;
};

// Make the indices relative to the first vertex they use.
VertexRange rebase_indices(std::uint16_t* indices, size_t count);

// One run of triangles with one material.
struct MeshGroup {
    std::uint32_t material = 0;  // name_crc of the material name
    std::uint16_t index_count = 0;
    std::uint32_t first_index = 0;
    VertexRange vertices;  // relative to the start vertex of the reference
};

struct VMesh {
    std::vector<Vertex> vertices;
    std::vector<std::uint16_t> indices;  // relative to the start vertex of group and reference
    std::vector<MeshGroup> groups;
};

// Which groups of which mesh one level of detail of a model part draws.
struct MeshRef {
    std::uint32_t mesh = 0;  // name_crc of the mesh name
    std::uint16_t start_vertex = 0;
    std::uint16_t first_group = 0;
    std::uint16_t group_count = 0;
    Vec3 center;
    float radius = 0;
    float cull_radius = -1;  // radius verified against the referenced triangles
};

// The CRC by which meshes and materials are referred to, over the lower-case name.
std::uint32_t name_crc(const std::string& name);

// Both throw std::runtime_error on damaged data.
VMesh parse_vmesh(ByteView data);
MeshRef parse_mesh_ref(ByteView data);

}  // namespace fl
