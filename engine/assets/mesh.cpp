// Layout taken from Librelancer (MIT, Utf/Vms/VMeshData.cs, TMeshHeader.cs, Utf/Cmp/VMeshRef.cs, CrcTool.cs) and
// checked against the game files (tests/test_models.cpp).
#include "assets/mesh.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <stdexcept>

namespace fl {
namespace {

// Direct3D vertex format bits.
constexpr std::uint16_t kNormal = 0x10;
constexpr std::uint16_t kDiffuse = 0x40;

constexpr size_t kHeaderSize = 16;
constexpr size_t kGroupSize = 12;
constexpr size_t kRefSize = 60;

// CRC-32 with the usual polynomial, but the table is built with a sign-extending shift.
constexpr std::array<std::uint32_t, 256> crc_table() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t shifted = (c >> 1) | (c & 0x80000000u);
            c = (c & 1u) ? 0xEDB88320u ^ shifted : shifted;
        }
        table[i] = c;
    }
    return table;
}

size_t vertex_size(std::uint16_t format) {
    const size_t texture_sets = (format >> 8) & 0xF;
    return 12 + ((format & kNormal) ? 12 : 0) + ((format & kDiffuse) ? 4 : 0) + texture_sets * 8;
}

Vec3 read_vec3(ByteView data, size_t offset) {
    return {data.read<float>(offset), data.read<float>(offset + 4), data.read<float>(offset + 8)};
}

Vertex read_vertex(ByteView data, std::uint16_t format) {
    Vertex vertex;
    vertex.position = read_vec3(data, 0);
    size_t offset = 12;
    if (format & kNormal) {
        vertex.normal = read_vec3(data, offset);
        offset += 12;
    }
    if (format & kDiffuse) {
        vertex.color = data.read<std::uint32_t>(offset);
        offset += 4;
    }
    if ((format >> 8) & 0xF) {
        vertex.u = data.read<float>(offset);
        vertex.v = data.read<float>(offset + 4);
    }
    return vertex;
}

}  // namespace

VertexRange rebase_indices(std::uint16_t* indices, size_t count) {
    if (count == 0) return {};
    const auto ends = std::minmax_element(indices, indices + count);
    const auto first = *ends.first;
    const auto width = std::uint32_t{*ends.second} - first + 1;
    if (first != 0)
        std::transform(indices, indices + count, indices,
                       [first](std::uint16_t index) { return static_cast<std::uint16_t>(index - first); });
    return {first, width};
}

std::uint32_t name_crc(const std::string& name) {
    static constexpr auto kTable = crc_table();
    std::uint32_t crc = 0xFFFFFFFFu;
    for (const char c : name) {
        const auto byte = static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(c)));
        crc = (crc >> 8) ^ kTable[(crc ^ byte) & 0xFF];
    }
    return ~crc;
}

VMesh parse_vmesh(ByteView data) {
    const auto group_count = data.read<std::uint16_t>(8);
    const auto index_count = data.read<std::uint16_t>(10);
    const auto format = data.read<std::uint16_t>(12);
    const auto vertex_count = data.read<std::uint16_t>(14);

    VMesh mesh;
    std::uint32_t first_index = 0;
    for (size_t i = 0; i < group_count; ++i) {
        const ByteView entry = data.sub(kHeaderSize + i * kGroupSize, kGroupSize);
        const MeshGroup group{
            entry.read<std::uint32_t>(0), entry.read<std::uint16_t>(8), first_index, {entry.read<std::uint16_t>(4), 0}};
        first_index += group.index_count;
        mesh.groups.push_back(group);
    }
    if (first_index > index_count) throw std::runtime_error("mesh groups need more indices than there are");

    const size_t index_offset = kHeaderSize + group_count * kGroupSize;
    mesh.indices.resize(index_count);
    for (size_t i = 0; i < index_count; ++i) mesh.indices[i] = data.read<std::uint16_t>(index_offset + i * 2);
    for (MeshGroup& group : mesh.groups) {
        if (group.index_count == 0) continue;
        const VertexRange range = rebase_indices(mesh.indices.data() + group.first_index, group.index_count);
        group.vertices.first += range.first;
        group.vertices.count = range.count;
    }

    const size_t size = vertex_size(format);
    const size_t vertex_offset = index_offset + index_count * size_t{2};
    mesh.vertices.reserve(vertex_count);
    for (size_t i = 0; i < vertex_count; ++i)
        mesh.vertices.push_back(read_vertex(data.sub(vertex_offset + i * size, size), format));
    return mesh;
}

MeshRef parse_mesh_ref(ByteView data) {
    const ByteView record = data.sub(0, kRefSize);
    MeshRef ref;
    ref.mesh = record.read<std::uint32_t>(4);
    ref.start_vertex = record.read<std::uint16_t>(8);
    ref.first_group = record.read<std::uint16_t>(16);
    ref.group_count = record.read<std::uint16_t>(18);
    ref.center = read_vec3(record, 44);  // after the bounding box: max x, min x, max y, min y, max z, min z
    ref.radius = record.read<float>(56);
    return ref;
}

}  // namespace fl
