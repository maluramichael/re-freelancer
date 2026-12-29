#include "game/nav_map.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"
#include "re/vk.h"

namespace fl {
namespace {

constexpr int kShape = 64;  // pixels of a symbol picture
constexpr int kRows = 21;   // of the list at once
// In shares of the picture's height: the panel in the middle holds the square plot and the list beside it. A narrow
// picture makes the plot smaller.
constexpr float kPanelTop = 0.06f, kPanelHigh = 0.74f, kPlotTop = 0.12f, kPlotHigh = 0.63f;
constexpr float kPad = 0.02f, kGap = 0.04f, kListWide = 0.6f, kRow = 0.03f;

constexpr std::uint32_t kPanel = 0xE60B1016u, kGrid = 0x24A0C0D0u, kText = 0xFFD8E4ECu, kDim = 0xFF76848Eu,
                        kChosen = 0xFFFFFFFFu, kChosenRow = 0x60408070u, kShipColor = 0xFFFF6A50u;
// By PlaceKind.
constexpr std::uint32_t kColors[] = {0xFFFFD040u, 0xFF58B894u, 0xFFD0D4DCu, 0xFF80D0E8u, 0xFFE8A848u,
                                     0xFFB880E0u, 0xFF5878A8u, 0xFFF8D878u, 0xFF000000u};

std::uint32_t color_of(PlaceKind kind) {
    return kColors[static_cast<int>(kind)];
}

// A white shape with soft edges; `inside` says how much of a point (-1..1 both ways) it covers, in units of -1..1.
template <class Shape>
Image shape(Shape inside) {
    Image image{kShape, kShape, {}};
    image.pixels.resize(static_cast<size_t>(kShape) * kShape);
    for (int y = 0; y < kShape; ++y)
        for (int x = 0; x < kShape; ++x) {
            const float dx = (static_cast<float>(x) + 0.5f) / kShape * 2 - 1;
            const float dy = (static_cast<float>(y) + 0.5f) / kShape * 2 - 1;
            const float cover = std::max(0.0f, std::min(1.0f, inside(dx, dy) * kShape / 4));
            image.pixels[static_cast<size_t>(y) * kShape + x] =
                static_cast<std::uint32_t>(cover * 255) << 24 | 0x00FFFFFFu;
        }
    return image;
}

std::string distance_km(float metres) {
    return std::to_string(static_cast<int>(metres / 1000)) + "." + std::to_string(static_cast<int>(metres / 100) % 10) +
           " km";
}

// The last ring of a lane, walking from one of its ends.
const Thing& other_end(const Sector& sector, const Thing& from) {
    const bool onwards = !from.object.next_ring.empty();
    const Thing* at = &from;
    for (size_t step = 0; step < sector.things.size(); ++step) {
        const std::string& next = onwards ? at->object.next_ring : at->object.prev_ring;
        const int found = next.empty() ? -1 : sector.find(next);
        if (found < 0) break;
        at = &sector.things[static_cast<size_t>(found)];
    }
    return *at;
}

// "Trade lane > place": the planet, station or gate nearest to where it comes out.
std::string lane_name(const Sector& sector, const Texts& texts, const Thing& end, bool german) {
    const Vec3 there = other_end(sector, end).object.position;
    const Thing* nearest = nullptr;
    for (const Thing& thing : sector.things) {
        const PlaceKind kind = place_kind(thing);
        if (kind != PlaceKind::Planet && kind != PlaceKind::Station && kind != PlaceKind::Gate) continue;
        if (!nearest || length(thing.object.position - there) < length(nearest->object.position - there))
            nearest = &thing;
    }
    const std::string lane = thing_name(texts, end, german);
    return nearest ? lane + " > " + thing_name(texts, *nearest, german) : lane;
}

}  // namespace

std::string thing_name(const Texts& texts, const Thing& thing, bool german) {
    // the rings carry no name of their own
    if (same_name(thing.type, "TRADELANE_RING")) return german ? "Handelsroute" : "Trade lane";
    if (same_name(thing.type, kWaypoint)) return german ? "Wegpunkt" : "Waypoint";
    const std::string name = texts.name(thing.object.name);
    return name.empty() ? thing.object.nickname : name;
}

PlaceKind place_kind(const Thing& thing) {
    if (same_name(thing.type, kWaypoint)) return PlaceKind::Waypoint;
    if (same_name(thing.type, "SUN")) return PlaceKind::Sun;
    if (same_name(thing.type, "PLANET")) return PlaceKind::Planet;
    if (same_name(thing.type, "TRADELANE_RING")) return PlaceKind::Lane;
    if (!thing.object.goto_system.empty())
        return same_name(thing.type, "JUMP_HOLE") ? PlaceKind::Hole : PlaceKind::Gate;
    if (same_name(thing.type, "DOCKING_RING")) return PlaceKind::Ring;
    if (same_name(thing.type, "STATION") || !thing.object.dock_with.empty()) return PlaceKind::Station;
    return PlaceKind::None;
}

std::vector<Place> listed_places(const Sector& sector, const Texts& texts, bool german) {
    std::vector<Place> places;
    for (size_t i = 0; i < sector.things.size(); ++i) {
        const Thing& thing = sector.things[i];
        const PlaceKind kind = place_kind(thing);
        if (kind == PlaceKind::Sun || kind == PlaceKind::None) continue;
        const bool lane = kind == PlaceKind::Lane;
        if (lane && !thing.object.prev_ring.empty() && !thing.object.next_ring.empty()) continue;
        places.push_back({kind, static_cast<int>(i),
                          lane ? lane_name(sector, texts, thing, german) : thing_name(texts, thing, german)});
    }
    std::sort(places.begin(), places.end(), [](const Place& a, const Place& b) {
        return a.kind != b.kind ? a.kind < b.kind : a.name != b.name ? a.name < b.name : a.thing < b.thing;
    });
    return places;
}

// One picture of the map: where the plot lies and how far out it reaches.
struct NavMap::Plot {
    Painter& painter;
    const Space& space;
    float width, height;             // of the picture in pixels
    float left, top, side;           // of the plot in pixels
    float list;                      // left edge of the list in pixels
    float reach;                     // metres from the middle to an edge
    mutable std::vector<Box> names;  // where a name already stands

    Point at(Vec3 world) const {
        const auto axis = [this](float value) { return std::max(0.0f, std::min(1.0f, (value / reach + 1) * 0.5f)); };
        return {left + axis(world.x) * side, top + axis(world.z) * side};
    }
    Box around(Point middle, float size) const {
        return {middle.x - size * height / 2, middle.y - size * height / 2, size * height, size * height};
    }
};

NavMap::NavMap(const Texts& texts, bool german)
    : texts_(texts),
      german_(german),
      disc_(shape([](float x, float y) { return 1 - std::sqrt(x * x + y * y); })),
      ring_(shape([](float x, float y) { return 0.2f - std::fabs(std::sqrt(x * x + y * y) - 0.75f); })),
      diamond_(shape([](float x, float y) { return 1 - std::fabs(x) - std::fabs(y); })) {}

void NavMap::draw_symbol(Painter& painter, PlaceKind kind, const Box& box) const {
    const std::uint32_t color = color_of(kind);
    if (kind == PlaceKind::Planet || kind == PlaceKind::Sun)
        painter.picture(box, disc_, color);
    else if (kind == PlaceKind::Gate || kind == PlaceKind::Waypoint)
        painter.picture(box, diamond_, color);
    else if (kind == PlaceKind::Ring || kind == PlaceKind::Hole)
        painter.picture(box, ring_, color);
    else
        painter.fill({box.x + box.w * 0.2f, box.y + box.h * 0.2f, box.w * 0.6f, box.h * 0.6f}, color);
}

// Dots from ring to ring, and a small square for every ring.
void NavMap::draw_lanes(const Plot& plot) const {
    const float dot = std::max(2.0f, 0.004f * plot.height);
    const Sector& sector = plot.space.sector();
    for (size_t i = 0; i < sector.things.size(); ++i) {
        const Thing& thing = sector.things[i];
        if (place_kind(thing) != PlaceKind::Lane) continue;
        const Point from = plot.at(thing.object.position);
        const Box box = plot.around(from, 0.008f);
        plot.painter.fill(box, color_of(PlaceKind::Lane));
        const Box touch = plot.around(from, 0.022f);
        hits_.push_back({{touch.x / plot.width, touch.y / plot.height, touch.w / plot.width, touch.h / plot.height},
                         static_cast<int>(i),
                         true});
        const int next = thing.object.next_ring.empty() ? -1 : sector.find(thing.object.next_ring);
        if (next < 0) continue;
        const Point to = plot.at(sector.things[static_cast<size_t>(next)].object.position);
        const float dx = to.x - from.x, dy = to.y - from.y;
        const int steps = static_cast<int>(std::sqrt(dx * dx + dy * dy) / (dot * 2.5f));
        for (int step = 1; step < steps; ++step) {
            const float share = static_cast<float>(step) / static_cast<float>(steps);
            plot.painter.fill({from.x + dx * share - dot / 2, from.y + dy * share - dot / 2, dot, dot}, 0xB05878A8u);
        }
    }
}

void NavMap::draw_marks(const Plot& plot) const {
    static constexpr float kSizes[] = {0.026f, 0.032f, 0.022f, 0.018f, 0.026f, 0.024f, 0, 0.042f, 0};  // by PlaceKind
    const Sector& sector = plot.space.sector();
    for (size_t i = 0; i < sector.things.size(); ++i) {
        const Thing& thing = sector.things[i];
        const PlaceKind kind = place_kind(thing);
        if (kind == PlaceKind::Lane || kind == PlaceKind::None) continue;
        const Point middle = plot.at(thing.object.position);
        draw_symbol(plot.painter, kind, plot.around(middle, kSizes[static_cast<int>(kind)]));
        if (kind == PlaceKind::Sun) continue;
        const Box touch = plot.around(middle, 0.03f);
        hits_.push_back({{touch.x / plot.width, touch.y / plot.height, touch.w / plot.width, touch.h / plot.height},
                         static_cast<int>(i),
                         false});
    }
}

// The target framed and named first; other names where they do not cover one another.
void NavMap::draw_names(const Plot& plot) const {
    const Sector& sector = plot.space.sector();
    const int size = static_cast<int>(0.022f * plot.height), target = plot.space.target();
    const auto write = [&](const Thing& thing, std::uint32_t color) {
        const std::string name = thing_name(texts_, thing, german_);
        const float wide = plot.painter.text_width(name, size), gap = 0.016f * plot.height;
        const Point middle = plot.at(thing.object.position);
        for (const float x : {middle.x + gap, middle.x - gap - wide}) {
            const Box box{x, middle.y - size * 0.5f, wide, static_cast<float>(size)};
            const bool covers = std::any_of(plot.names.begin(), plot.names.end(), [&](const Box& other) {
                return box.x < other.x + other.w && other.x < box.x + box.w && box.y < other.y + other.h &&
                       other.y < box.y + box.h;
            });
            if (covers || box.x < plot.left || box.x + box.w > plot.left + plot.side) continue;
            plot.painter.text({box.x, box.y}, name, size, color);
            plot.names.push_back(box);
            return;
        }
    };
    if (target >= 0) {
        const Thing& thing = sector.things[static_cast<size_t>(target)];
        const Box box = plot.around(plot.at(thing.object.position), 0.036f);
        const float line = std::max(1.0f, 0.002f * plot.height);
        plot.painter.fill({box.x, box.y, box.w, line}, kChosen);
        plot.painter.fill({box.x, box.y + box.h - line, box.w, line}, kChosen);
        plot.painter.fill({box.x, box.y, line, box.h}, kChosen);
        plot.painter.fill({box.x + box.w - line, box.y, line, box.h}, kChosen);
        write(thing, kChosen);
    }
    for (const PlaceKind kind :
         {PlaceKind::Waypoint, PlaceKind::Planet, PlaceKind::Station, PlaceKind::Gate, PlaceKind::Hole})
        for (size_t i = 0; i < sector.things.size(); ++i)
            if (static_cast<int>(i) != target && place_kind(sector.things[i]) == kind)
                write(sector.things[i], color_of(kind));
}

// A dot with a short dotted line the way the nose points.
void NavMap::draw_ship(const Plot& plot) const {
    const Point middle = plot.at(plot.space.ship().position);
    plot.painter.picture(plot.around(middle, 0.018f), disc_, kShipColor);
    const Vec3 nose = forward_of(plot.space.ship());
    const float flat = std::sqrt(nose.x * nose.x + nose.z * nose.z);
    if (flat < 0.1f) return;
    for (int step = 2; step <= 5; ++step) {
        const float out = static_cast<float>(step) * 0.007f * plot.height;
        plot.painter.picture(plot.around({middle.x + nose.x / flat * out, middle.y + nose.z / flat * out}, 0.006f),
                             disc_, kShipColor);
    }
}

void NavMap::draw_list(const Plot& plot) const {
    const std::vector<Place> places = listed_places(plot.space.sector(), texts_, german_);
    const int count = static_cast<int>(places.size()), size = static_cast<int>(0.022f * plot.height);
    int chosen = 0;
    for (int i = 0; i < count; ++i)
        if (places[static_cast<size_t>(i)].thing == plot.space.target()) chosen = i;
    const int first = std::max(0, std::min(chosen - kRows / 2, count - kRows));
    for (int i = first; i < std::min(count, first + kRows); ++i) {
        const Place& place = places[static_cast<size_t>(i)];
        const Box row{plot.list / plot.width, kPlotTop + static_cast<float>(i - first) * kRow,
                      kListWide * plot.height / plot.width, kRow};
        const float x = row.x * plot.width, y = row.y * plot.height, high = row.h * plot.height;
        const bool target = place.thing == plot.space.target();
        if (target) plot.painter.fill({x, y, row.w * plot.width, high}, kChosenRow);
        draw_symbol(plot.painter, place.kind, plot.around({x + high * 0.6f, y + high / 2}, 0.018f));
        const Vec3 way =
            plot.space.sector().things[static_cast<size_t>(place.thing)].object.position - plot.space.ship().position;
        const std::string distance = distance_km(length(way));
        const float right = x + row.w * plot.width - plot.painter.text_width(distance, size) - 4;
        plot.painter.text({x + high * 1.3f, y + (high - size) / 2}, place.name, size, target ? kChosen : kText);
        plot.painter.fill({right - 4, y, x + row.w * plot.width - right + 4, high}, target ? 0xFF1C3C34u : kPanel);
        plot.painter.text({right, y + (high - size) / 2}, distance, size, kDim);
        hits_.push_back({row, place.thing, false});
    }
}

void NavMap::draw(Painter& painter, const Space& space) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    float reach = 1000;
    for (const Thing& thing : space.sector().things)
        if (place_kind(thing) != PlaceKind::None)
            reach = std::max({reach, std::fabs(thing.object.position.x), std::fabs(thing.object.position.z)});
    const float beside = (kListWide + kGap + 2 * kPad) * h;
    const float side = std::max(1.0f, std::min(kPlotHigh * h, w - beside));
    const float left = (w - side - beside) / 2;
    const Plot plot{painter,       space, w, h, left + kPad * h, kPlotTop * h, side, left + side + (kPad + kGap) * h,
                    reach * 1.08f, {}};
    hits_.clear();

    painter.fill({left, kPanelTop * h, side + beside, kPanelHigh * h}, kPanel);
    const int size = static_cast<int>(0.032f * h);
    painter.text({plot.left, (kPanelTop + 0.012f) * h}, texts_.name(space.sector().name), size, kChosen);
    // A line every 10, 20 or 50 km (and so on), at most about eight across.
    float step = 10000;
    for (int i = 0; plot.reach * 2 / step > 8; ++i) step *= i % 3 == 1 ? 2.5f : 2.0f;
    const int lines = static_cast<int>(plot.reach / step);  // on each side of the middle
    for (int line = -lines; line <= lines; ++line) {
        const float metres = static_cast<float>(line) * step;
        const Point at = plot.at({metres, 0, metres});
        painter.fill({at.x, plot.top, 1, side}, kGrid);
        painter.fill({plot.left, at.y, side, 1}, kGrid);
    }
    const int small = static_cast<int>(0.02f * h);
    const std::string grid = (german_ ? "Raster " : "Grid ") + std::to_string(static_cast<int>(step / 1000)) + " km";
    painter.text({plot.left, plot.top + side + 2}, grid, small, kDim);
    painter.text({plot.list, (kPanelTop + 0.018f) * h},
                 german_ ? "Auf/Ab: wählen   F2: Anflug   F3: Andocken   F6: schließen"
                         : "Up/Down: choose   F2: goto   F3: dock   F6: close",
                 small, kDim);
    draw_lanes(plot);
    draw_marks(plot);
    draw_ship(plot);
    draw_names(plot);
    draw_list(plot);
}

bool NavMap::press(int code, Space& space) const {
    if (!open_ || (code != re::kVkUp && code != re::kVkDown)) return false;
    const std::vector<Place> places = listed_places(space.sector(), texts_, german_);
    const int count = static_cast<int>(places.size());
    if (!count) return true;
    int at = code == re::kVkDown ? -1 : 0;
    for (int i = 0; i < count; ++i)
        if (places[static_cast<size_t>(i)].thing == space.target()) at = i;
    space.select(places[static_cast<size_t>((at + (code == re::kVkDown ? 1 : count - 1)) % count)].thing);
    return true;
}

// Of all hits under the point the one whose middle is nearest.
bool NavMap::click(Point share, Space& space) const {
    int best = -1;
    float nearest = 1e9f;
    for (const Hit& hit : hits_) {
        const float x = (share.x - hit.box.x) / hit.box.w * 2 - 1, y = (share.y - hit.box.y) / hit.box.h * 2 - 1;
        if (std::fabs(x) > 1 || std::fabs(y) > 1) continue;
        const float off = x * x + y * y + (hit.ring ? 2.0f : 0.0f);
        if (off < nearest) {
            nearest = off;
            best = hit.thing;
        }
    }
    if (best < 0 || best >= static_cast<int>(space.sector().things.size())) return false;
    space.select(best);
    return true;
}

bool NavMap::spot(int thing, Point& share) const {
    for (const Hit& hit : hits_)
        if (hit.thing == thing) {
            share = {hit.box.x + hit.box.w / 2, hit.box.y + hit.box.h / 2};
            return true;
        }
    return false;
}

}  // namespace fl
