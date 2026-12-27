// Layout after treewyrm/freelancer (MIT, treewyrm/freelancer/docs/modules/SURFACE.md): the "surf" chunk is a
// memory image of Ipion's compact surface, a tree of bounding spheres whose leaves are convex hulls over shared
// points. Offsets are relative to the record that holds them.
#include "assets/sur.h"

#include <map>
#include <stdexcept>

namespace fl {
namespace {

constexpr std::uint32_t fourcc(const char (&text)[5]) {
    return static_cast<std::uint32_t>(text[0]) | static_cast<std::uint32_t>(text[1]) << 8 |
           static_cast<std::uint32_t>(text[2]) << 16 | static_cast<std::uint32_t>(text[3]) << 24;
}

constexpr std::uint8_t kLeafHull = 4;  // 5 only bounds a subtree
constexpr size_t kHeaderSize = 48, kNodeSize = 28, kRecordSize = 16;

size_t offset_from(size_t base, std::int32_t relative, size_t limit) {
    const long long at = static_cast<long long>(base) + relative;
    if (at < 0 || static_cast<unsigned long long>(at) >= limit) throw std::runtime_error("sur offset outside");
    return static_cast<size_t>(at);
}

SurHull read_hull(ByteView block, size_t at) {
    SurHull hull;
    const size_t points = offset_from(at, block.read<std::int32_t>(at), block.size);
    hull.id = block.read<std::uint32_t>(at + 4);
    const size_t faces = block.read<std::uint16_t>(at + 12);
    std::map<std::uint16_t, std::uint16_t> used;  // shared point index to the hull's own
    for (size_t f = 0; f < faces; ++f) {
        const size_t face = at + kRecordSize + f * kRecordSize;
        std::array<std::uint16_t, 3> triangle{};
        for (size_t v = 0; v < 3; ++v) {
            const auto shared = block.read<std::uint16_t>(face + 4 + v * 4);
            const auto added = used.emplace(shared, static_cast<std::uint16_t>(hull.points.size()));
            if (added.second) {
                const size_t p = points + size_t{shared} * kRecordSize;
                hull.points.push_back({block.read<float>(p), block.read<float>(p + 4), block.read<float>(p + 8)});
            }
            triangle[v] = added.first->second;
        }
        hull.triangles.push_back(triangle);
    }
    return hull;
}

void read_surface(ByteView block, std::vector<SurHull>& hulls) {
    std::vector<size_t> nodes{offset_from(0, block.read<std::int32_t>(32), block.size)};
    size_t visited = 0;
    while (!nodes.empty()) {
        const size_t node = nodes.back();
        nodes.pop_back();
        if (++visited > block.size / kNodeSize) throw std::runtime_error("sur tree with a loop");
        const auto right = block.read<std::int32_t>(node);
        const auto hull = block.read<std::int32_t>(node + 4);
        if (hull) {
            const size_t at = offset_from(node, hull, block.size);
            if ((block.read<std::uint32_t>(at + 8) & 0xFFu) == kLeafHull) {
                hulls.push_back(read_hull(block, at));
                continue;
            }
        }
        if (!right) continue;
        nodes.push_back(offset_from(node, right, block.size));
        nodes.push_back(node + kNodeSize);  // the left child follows its parent
    }
}

}  // namespace

std::vector<SurPart> parse_sur(ByteView data) {
    if (data.read<std::uint32_t>(0) != fourcc("vers") || data.read<float>(4) != 2.0f)
        throw std::runtime_error("not a sur file");
    std::vector<SurPart> parts;
    for (size_t at = 8; at < data.size;) {
        SurPart part;
        part.id = data.read<std::uint32_t>(at);
        const auto chunks = data.read<std::uint32_t>(at + 4);
        at += 8;
        for (std::uint32_t c = 0; c < chunks; ++c) {
            const auto tag = data.read<std::uint32_t>(at);
            at += 4;
            if (tag == fourcc("!fxd")) {
                part.fixed = false;
            } else if (tag == fourcc("exts")) {
                at += 24;  // bounding box, not used: the hulls are exact
            } else if (tag == fourcc("surf")) {
                const size_t size = data.read<std::uint32_t>(at);
                const ByteView block = data.slice(at + 4, size);
                if (size < kHeaderSize) throw std::runtime_error("sur surface too short");
                read_surface(block, part.hulls);
                at += 4 + size;
            } else if (tag == fourcc("hpid")) {
                const size_t count = data.read<std::uint32_t>(at);
                // checked before the sum: in 32 bit it could wrap around to an earlier place
                if (count > (data.size - at - 4) / 4) throw std::runtime_error("sur list longer than the file");
                at += 4 + count * 4;
            } else {
                throw std::runtime_error("unknown sur chunk");
            }
        }
        parts.push_back(std::move(part));
    }
    return parts;
}

}  // namespace fl
