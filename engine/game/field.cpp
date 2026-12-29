#include "game/field.h"

#include <algorithm>

namespace fl {
namespace {

// A number in 0..1 that depends on the cube only.
float chance(int x, int y, int z) {
    std::uint32_t h = static_cast<std::uint32_t>(x) * 73856093u ^ static_cast<std::uint32_t>(y) * 19349663u ^
                      static_cast<std::uint32_t>(z) * 83492791u;
    h = (h ^ (h >> 13)) * 0x5BD1E995u;
    return static_cast<float>((h ^ (h >> 15)) & 0xFFFFu) / 65536.0f;
}

// The cubes of the grid that touch a box around `at`, as cube numbers.
struct Span {
    int low[3] = {}, high[3] = {};
    Span(Vec3 at, float reach, float cube) {
        const float mid[3] = {at.x, at.y, at.z};
        for (int axis = 0; axis < 3; ++axis) {
            low[axis] = static_cast<int>(std::floor((mid[axis] - reach) / cube));
            high[axis] = static_cast<int>(std::floor((mid[axis] + reach) / cube));
        }
    }
};

void fill_cube(const Sector& sector, const AsteroidField& field, Vec3 middle, std::vector<PlacedRock>& out) {
    for (const Rock& rock : field.rocks) {
        const auto kind = sector.rock_kinds.find(rock.archetype);
        if (kind == sector.rock_kinds.end()) continue;
        const Vec3 position = middle + rock.offset * (field.cube / 2);
        out.push_back({&kind->second, position, translation(position) * turned(rock.rotation)});
    }
}

}  // namespace

std::vector<PlacedRock> rocks_near(const Sector& sector, Vec3 at, float reach) {
    std::vector<PlacedRock> out;
    for (const AsteroidField& field : sector.fields.asteroids) {
        const float radius = std::min(reach, field.fill);
        const Span span(at, radius, field.cube);
        for (int x = span.low[0]; x <= span.high[0]; ++x)
            for (int y = span.low[1]; y <= span.high[1]; ++y)
                for (int z = span.low[2]; z <= span.high[2]; ++z) {
                    const Vec3 middle = Vec3{x + 0.5f, y + 0.5f, z + 0.5f} * field.cube;
                    if (length(middle - at) > radius || !field.region.holds(middle) || chance(x, y, z) < field.empty)
                        continue;
                    fill_cube(sector, field, middle, out);
                }
    }
    return out;
}

}  // namespace fl
