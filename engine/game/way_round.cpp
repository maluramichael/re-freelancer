#include "game/way_round.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <queue>
#include <unordered_map>

namespace fl {
namespace {

constexpr float kSample = 20;         // metres between two looks along a line
constexpr float kLeaves = 60;         // so far the ship needs no more room than its own: it may stand in a corner
constexpr float kTouching = 1;        // a little less than that, for what it stands against
constexpr float kAside = 3500;        // how far the way may lead aside
constexpr size_t kMostCells = 25000;  // looked at per grid
constexpr float kGreed = 1.5f;        // a way a little longer than the shortest is found much sooner

// The next grid only where the one before finds nothing. The ball is the ship and room for its turns.
struct Grid {
    float cell, ball;
};
constexpr Grid kGrids[] = {{200, 30}, {80, 30}, {40, 14}};

struct Cell {
    int x = 0, y = 0, z = 0;
};

std::int64_t key_of(Cell c) {
    constexpr std::int64_t kSide = 1 << 20;
    return ((c.x + kSide / 2) * kSide + (c.y + kSide / 2)) * kSide + (c.z + kSide / 2);
}

template <typename Use>
void each_around(Cell c, const Use& use) {
    for (int x = -1; x <= 1; ++x)
        for (int y = -1; y <= 1; ++y)
            for (int z = -1; z <= 1; ++z) use(Cell{c.x + x, c.y + y, c.z + z});
}

// What a ship on its way from one place to another must not touch.
class Walls {
public:
    Walls(const Sector& sector, Vec3 from, Vec3 to, const std::function<bool(int)>& open)
        : from_(from), middle_((from + to) * 0.5f), reach_(length(to - from) / 2 + kAside) {
        for (size_t i = 0; i < sector.things.size(); ++i) {
            const Thing& thing = sector.things[i];
            if (open(static_cast<int>(i)) || length(thing.object.position - middle_) > reach_ + thing.radius) continue;
            things_.push_back(&thing);
        }
    }

    bool in_reach(Vec3 at) const { return length(at - middle_) <= reach_; }

    bool free(Vec3 at, float ball) const {
        return std::none_of(things_.begin(), things_.end(), [&](const Thing* wall) {
            Vec3 pushed = at, still;
            return collide(*wall, ball, pushed, still);
        });
    }

    bool free(Vec3 a, Vec3 b, float ball, float step = kSample) const {
        const int looks = static_cast<int>(length(b - a) / step) + 1;
        for (int i = 0; i <= looks; ++i)
            if (!free(a + (b - a) * (static_cast<float>(i) / static_cast<float>(looks)), ball)) return false;
        return true;
    }

    // From where the ship stands, against a wall.
    bool leaves(Vec3 to, float ball) const {
        const float span = length(to - from_);
        const Vec3 clear = span > kLeaves ? from_ + (to - from_) * (kLeaves / span) : to;
        return free(from_, clear, kShipRadius - kTouching, kSample / 4) && (span <= kLeaves || free(clear, to, ball));
    }

private:
    Vec3 from_, middle_;
    float reach_ = 0;  // around the middle, no way leads further out
    std::vector<const Thing*> things_;
};

// A* on a grid that is laid through the goal, which is its cell 0.
class Search {
public:
    Search(const Walls& walls, Grid grid, Vec3 from, Vec3 to) : walls_(walls), grid_(grid), from_(from), to_(to) {}

    // The cells one after another, empty if none lead there.
    std::vector<Vec3> run() {
        const Vec3 start = (from_ - to_) * (1 / grid_.cell);
        const Cell first{static_cast<int>(std::lround(start.x)), static_cast<int>(std::lround(start.y)),
                         static_cast<int>(std::lround(start.z))};
        each_around(first, [&](Cell cell) {
            if (walls_.leaves(place(cell), grid_.ball)) offer(cell, length(place(cell) - from_), kNone);
        });
        while (!next_.empty() && seen_.size() < kMostCells) {
            const std::int64_t key = next_.top().second;
            next_.pop();
            if (key == key_of({})) return trace();
            go_on_from(key);
        }
        return {};
    }

private:
    static constexpr std::int64_t kNone = -1;
    struct Seen {
        Cell cell;
        float cost = 0;
        std::int64_t before = kNone;
        bool done = false;
    };

    Vec3 place(Cell c) const {
        return to_ + Vec3{static_cast<float>(c.x), static_cast<float>(c.y), static_cast<float>(c.z)} * grid_.cell;
    }

    void offer(Cell cell, float cost, std::int64_t before) {
        const std::int64_t key = key_of(cell);
        seen_[key] = {cell, cost, before, false};
        next_.push({-cost - kGreed * length(place(cell) - to_), key});
    }

    void go_on_from(std::int64_t key) {
        if (seen_[key].done) return;
        seen_[key].done = true;
        const Seen from = seen_[key];  // offer() moves the map
        each_around(from.cell, [&](Cell cell) {
            const Vec3 there = place(cell);
            const float cost = from.cost + length(there - place(from.cell));
            const auto known = seen_.find(key_of(cell));
            if (known != seen_.end() && (known->second.done || known->second.cost <= cost)) return;
            if (walls_.in_reach(there) && walls_.free(place(from.cell), there, grid_.ball)) offer(cell, cost, key);
        });
    }

    std::vector<Vec3> trace() {
        std::vector<Vec3> way;
        for (std::int64_t key = key_of({}); key != kNone; key = seen_[key].before)
            way.push_back(place(seen_[key].cell));
        std::reverse(way.begin(), way.end());
        return way;
    }

    const Walls& walls_;
    Grid grid_;
    Vec3 from_, to_;
    std::unordered_map<std::int64_t, Seen> seen_;
    std::priority_queue<std::pair<float, std::int64_t>> next_;  // the cheapest first, so with a minus
};

// Leaves out the points that can be cut off.
std::vector<Vec3> straighten(const Walls& walls, Vec3 from, const std::vector<Vec3>& way, float ball) {
    std::vector<Vec3> result;
    for (size_t i = 0; i < way.size(); ++i) {
        const bool last = i + 1 == way.size();
        if (!last && (result.empty() ? walls.leaves(way[i + 1], ball) : walls.free(from, way[i + 1], ball))) continue;
        result.push_back(way[i]);
        from = way[i];
    }
    return result;
}

}  // namespace

std::vector<Vec3> way_round(const Sector& sector, Vec3 from, Vec3 to, const std::function<bool(int)>& open) {
    const Walls walls(sector, from, to, open);
    for (const Grid& grid : kGrids) {
        if (!walls.free(to, grid.ball)) continue;
        const std::vector<Vec3> way = Search(walls, grid, from, to).run();
        if (!way.empty()) return straighten(walls, from, way, grid.ball);
    }
    return {};
}

bool way_is_free(const Sector& sector, Vec3 from, Vec3 to, const std::function<bool(int)>& open) {
    return Walls(sector, from, to, open).leaves(to, std::end(kGrids)[-1].ball);
}

}  // namespace fl
