#include "render/scene.h"

#include <utility>

namespace fl {
namespace {

// A mesh group can use only a small part of the vertices of a model. Sort by the middle of its own depth range.
float depth_of(const Draw& draw, const Scene& scene) {
    const Mat4 view = scene.view * draw.world;
    float closest = 0, furthest = 0;
    bool first = true;
    for (size_t i = 0; i < draw.index_count; ++i) {
        const size_t index = draw.indices[i];
        if (index >= draw.vertex_count) continue;
        const float z = transform_point(view, draw.vertices[index].position).z;
        if (!std::isfinite(z)) continue;
        closest = first ? z : std::min(z, closest);
        furthest = first ? z : std::max(z, furthest);
        first = false;
    }
    const float middle = closest * 0.5f + furthest * 0.5f;
    return scene.projection.m[3][2] < 0 ? -middle : middle;
}

void order_layer(std::vector<size_t>& order, const Scene& scene, size_t start, size_t end) {
    size_t tail = end;
    while (tail > start && scene.draws[tail - 1].backdrop) --tail;
    std::vector<std::pair<float, size_t>> transparent;
    for (size_t i = start; i < tail; ++i) {
        const Draw& draw = scene.draws[i];
        if (draw.transparent() && draw.vertices && draw.indices)
            transparent.emplace_back(depth_of(draw, scene), i);
        else
            order.push_back(i);
    }
    std::stable_sort(transparent.begin(), transparent.end(),
                     [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& item : transparent) order.push_back(item.second);
    for (size_t i = tail; i < end; ++i) order.push_back(i);
}

}  // namespace

std::vector<size_t> draw_order(const Scene& scene) {
    std::vector<size_t> order;
    order.reserve(scene.draws.size());
    size_t start = 0;
    for (size_t i = 1; i < scene.draws.size(); ++i) {
        if (scene.draws[i].front == scene.draws[start].front) continue;
        order_layer(order, scene, start, i);
        start = i;
    }
    order_layer(order, scene, start, scene.draws.size());
    return order;
}

}  // namespace fl
