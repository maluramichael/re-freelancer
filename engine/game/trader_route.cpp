#include "game/trader_route.h"

#include <utility>

#include "core/text.h"
#include "game/lane.h"
#include "game/way_round.h"

namespace fl {
namespace {

constexpr float kOutside = 400;   // metres beyond a dock where its traders appear
constexpr float kAround = 20000;  // content.dll 0x06f63cc0: half of the goals lie this close

bool is_base(const Thing& thing) {
    return thing.dockable && !thing.added && !thing.object.dock_with.empty();
}

// Computer ships collide with nothing: a straight leg must not lead through what nobody can fly through.
bool clear_leg(const Sector& sector, Vec3 from, Vec3 to) {
    return way_is_free(sector, from, to, [&sector](int index) {
        const std::string& type = sector.things[static_cast<size_t>(index)].type;
        return !same_name(type, "PLANET") && !same_name(type, "SUN");
    });
}

bool clear_way(const Sector& sector, Vec3 from, int goal) {
    const Vec3 there = sector.things[static_cast<size_t>(goal)].object.position;
    const LaneRoute route = quickest_route(sector, from, goal);
    if (route.entry < 0) return clear_leg(sector, from, there);
    return clear_leg(sector, from, sector.things[static_cast<size_t>(route.entry)].object.position) &&
           clear_leg(sector, sector.things[static_cast<size_t>(route.exit)].object.position, there);
}

// Takes one of them out of the list at random.
size_t draw_from(std::vector<size_t>& list, Dice& dice) {
    const auto at = static_cast<size_t>(dice.between(0, static_cast<int>(list.size()) - 1));
    const size_t drawn = list[at];
    list.erase(list.begin() + static_cast<std::ptrdiff_t>(at));
    return drawn;
}

// The other bases in the order they are tried. Assumed: every base takes every trader, the original asks its faction.
std::vector<size_t> goals_for(const Sector& sector, size_t home, Dice& dice) {
    const SystemObject& from = sector.things[home].object;
    std::vector<size_t> close_by, further;
    for (size_t i = 0; i < sector.things.size(); ++i) {
        const Thing& thing = sector.things[i];
        if (!is_base(thing) || same_name(thing.object.dock_with, from.dock_with)) continue;
        (length(thing.object.position - from.position) <= kAround ? close_by : further).push_back(i);
    }
    std::vector<size_t> order;
    if (dice.next() >= 0.5f) close_by.insert(close_by.end(), further.begin(), further.end()), further.clear();
    while (!close_by.empty()) order.push_back(draw_from(close_by, dice));
    while (!further.empty()) order.push_back(draw_from(further, dice));
    return order;
}

}  // namespace

std::optional<TradeRun> choose_trade(const Sector& sector, const TradeRequest& request, Dice& dice) {
    std::vector<size_t> homes;
    std::vector<Vec3> starts(sector.things.size());
    for (size_t i = 0; i < sector.things.size(); ++i) {
        const Thing& thing = sector.things[i];
        if (!is_base(thing)) continue;
        starts[i] = thing.object.position + thing.outward * (thing.radius + kOutside);
        const float away = length(starts[i] - request.player);
        if (away >= request.least && away <= request.most && clear_of_things(sector, starts[i], request.clear))
            homes.push_back(i);
    }
    while (!homes.empty()) {
        const size_t home = draw_from(homes, dice);
        for (const size_t goal : goals_for(sector, home, dice))
            if (clear_way(sector, starts[home], static_cast<int>(goal)))
                return TradeRun{static_cast<int>(goal), starts[home]};
    }
    return std::nullopt;
}

std::vector<MissionOrder> trade_orders(const Sector& sector, Vec3 from, int goal) {
    const auto dock_at = [&sector](int thing) {
        MissionOrder order;
        order.kind = MissionOrderKind::Dock;
        order.target = sector.things[static_cast<size_t>(thing)].object.nickname;
        return order;
    };
    std::vector<MissionOrder> orders;
    const LaneRoute route = quickest_route(sector, from, goal);
    if (route.entry >= 0) {
        orders.push_back(dock_at(route.entry));
        orders.back().names = {sector.things[static_cast<size_t>(route.exit)].object.nickname};
    }
    orders.push_back(dock_at(goal));
    return orders;
}

}  // namespace fl
