// What the fight puts on the HUD: marks on what the scanner has, pointers at the screen edge, the contact list and the
// state of the own ship. The original puts a small mark on everything that can be targeted and lists the contacts its
// scanner reaches, with filter buttons and scrolling (docs/original.md). Shapes, colours and layout are our own.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/nav_map.h"
#include "game/skirmish.h"

namespace fl {
namespace {

constexpr std::uint32_t kHostile = 0xFFFF6050u, kChosen = 0xFFFFD040u, kPlain = 0xFFC0D8F0u, kFriendly = 0xFF70E090u,
                        kShieldColor = 0xFF60A0FFu, kHullColor = 0xFFE06040u, kEnergyColor = 0xFF70E090u,
                        kBack = 0x80203040u, kLootColor = 0xFFE0C080u;
constexpr size_t kListRows = 8;

std::uint32_t colour_of(Attitude attitude) {
    if (attitude == Attitude::Hostile) return kHostile;
    return attitude == Attitude::Friendly ? kFriendly : kPlain;
}

void bar(Painter& painter, const Box& box, float share, std::uint32_t color) {
    painter.fill(box, kBack);
    painter.fill({box.x, box.y, box.w * std::max(0.0f, std::min(1.0f, share)), box.h}, color);
}

bool reached(float distance, float reach) {
    return reach <= 0 || distance <= reach;
}

float share_of(float value, float full) {
    return full > 0 ? value / full : 0;
}

// Four corners around a point, our own plain mark.
void frame(Painter& painter, Point at, float half, std::uint32_t color) {
    const float line = std::max(1.0f, half * 0.12f), arm = half * 0.5f;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f}) {
            painter.fill({at.x + sx * half - (sx > 0 ? arm : 0), at.y + sy * half, arm, line}, color);
            painter.fill({at.x + sx * half, at.y + sy * half - (sy > 0 ? arm : 0), line, arm}, color);
        }
}

void dot_at(Painter& painter, Point at, float side, std::uint32_t color) {
    painter.fill({at.x - side / 2, at.y - side / 2, side, side}, color);
}

// A hollow square for a place.
void box_mark(Painter& painter, Point at, float half, std::uint32_t color) {
    const float line = std::max(1.0f, half * 0.35f);
    painter.fill({at.x - half, at.y - half, 2 * half, line}, color);
    painter.fill({at.x - half, at.y + half - line, 2 * half, line}, color);
    painter.fill({at.x - half, at.y - half, line, 2 * half}, color);
    painter.fill({at.x + half - line, at.y - half, line, 2 * half}, color);
}

// A plus for a crate.
void plus_mark(Painter& painter, Point at, float half, std::uint32_t color) {
    const float line = std::max(1.0f, half * 0.6f);
    painter.fill({at.x - half, at.y - line / 2, 2 * half, line}, color);
    painter.fill({at.x - line / 2, at.y - half, line, 2 * half}, color);
}

struct Mark {
    Point at;
    float half;
    std::uint32_t color;
};

// Ship: a dot, place: a hollow square, crate: a plus. The same in view, in the list and on the buttons.
void kind_mark(Painter& painter, Contact::Kind kind, const Mark& mark) {
    if (kind == Contact::Kind::Ship)
        dot_at(painter, mark.at, 2 * mark.half, mark.color);
    else if (kind == Contact::Kind::Loot)
        plus_mark(painter, mark.at, mark.half, mark.color);
    else
        box_mark(painter, mark.at, mark.half, mark.color);
}

// An arrow of three bars for scrolling, `way` -1 up, 1 down.
void arrow(Painter& painter, const Box& box, float way, std::uint32_t color) {
    const float step = box.h / 5, middle = box.x + box.w / 2;
    for (int i = 0; i < 3; ++i) {
        const float wide = box.w * (0.2f + 0.3f * static_cast<float>(i));
        const int row = way < 0 ? i : 2 - i;
        painter.fill({middle - wide / 2, box.y + step * static_cast<float>(1 + row), wide, step}, color);
    }
}

// A box in pixels as shares of the picture.
Box shares(const Painter& painter, const Box& box) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    return {box.x / w, box.y / h, box.w / w, box.h / h};
}

// A chevron of squares at the screen's edge, its tip towards `way` (screen directions, from the middle).
void edge_pointer(Painter& painter, Point way, std::uint32_t color) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float distance = std::sqrt(way.x * way.x + way.y * way.y);
    const Point d = distance > 0 ? Point{way.x / distance, way.y / distance} : Point{0, 1};  // dead astern points down
    const float margin = 0.03f * h, side = std::max(2.0f, 0.007f * h);
    const float reach_x = d.x != 0 ? (0.5f * w - margin) / std::fabs(d.x) : 1e9f;
    const float reach_y = d.y != 0 ? (0.5f * h - margin) / std::fabs(d.y) : 1e9f;
    const float reach = std::min(reach_x, reach_y);
    const Point tip{0.5f * w + d.x * reach, 0.5f * h + d.y * reach};
    dot_at(painter, tip, side, color);
    for (const float step : {1.0f, 2.0f})
        for (const float turn : {-1.0f, 1.0f})
            dot_at(painter, {tip.x - (d.x + turn * d.y) * step * side, tip.y - (d.y - turn * d.x) * step * side}, side,
                   color);
}

// The places of the system that can be a target.
void add_places(std::vector<Contact>& list, const Space& space, float reach) {
    const std::vector<Thing>& things = space.sector().things;
    for (size_t i = 0; i < things.size(); ++i) {
        const Thing& thing = things[i];
        const bool waypoint = same_name(thing.type, kWaypoint);
        if (thing.object.name == 0 && !thing.added) continue;  // what cannot be a target either
        // Planets and stations are big: what counts is how far their surface is.
        const float distance = length(thing.object.position - space.ship().position);
        if (!waypoint && !reached(distance - thing.radius, reach)) continue;
        // Assumed for "important": where one can dock or jump, not the many rings of a trade lane.
        const bool important = waypoint || static_cast<int>(i) == space.target() ||
                               (thing.dockable && !same_name(thing.type, "TRADELANE_RING"));
        list.push_back({Contact::Kind::Solar, static_cast<int>(i), distance, Attitude::Neutral, important});
    }
}

}  // namespace

std::string distance_text(float metres) {
    char text[32];
    if (metres < 1000)
        std::snprintf(text, sizeof(text), "%.0f m", metres);
    else
        std::snprintf(text, sizeof(text), "%.1f km", metres / 1000);
    return text;
}

bool passes(const Contact& contact, ContactFilter filter) {
    const bool ship = contact.kind == Contact::Kind::Ship, loot = contact.kind == Contact::Kind::Loot;
    switch (filter) {
        case ContactFilter::Important:
            return contact.important;
        case ContactFilter::Ships:
            return ship;
        case ContactFilter::Solars:
            return !ship && !loot;
        case ContactFilter::Loot:
            return loot;
        case ContactFilter::All:
            break;
    }
    return true;
}

void Skirmish::add_ships(std::vector<Contact>& list, Vec3 from, float reach) const {
    if (!battle_) return;
    for (const auto& entry : battle_->fighters()) {
        const Fighter& other = entry.second;
        const float distance = length(other.ship.position - from);
        if (entry.first == player_ || !other.alive || other.cloaked() || !reached(distance, reach)) continue;
        Attitude attitude = Attitude::Hostile;
        if (!battle_->hostile(player_, entry.first)) {
            const std::string group = group_of(entry.first);
            attitude = group.empty() ? Attitude::Neutral : reputation_.attitude(group);
            // A ship that does not shoot at the player is not shown as one that does.
            if (attitude == Attitude::Hostile) attitude = Attitude::Neutral;
        }
        const bool solar = other.spec.type == "solar";
        if (solar && attitude != Attitude::Hostile) continue;
        list.push_back({solar ? Contact::Kind::Platform : Contact::Kind::Ship, entry.first, distance, attitude, true});
    }
}

std::vector<Contact> Skirmish::contacts(const Space& space) const {
    std::vector<Contact> list;
    const ShipSpec* own = own_spec();  // also in a flight that had no fight yet
    if (!own) return list;
    // The original has no limit without a scanner.
    const float reach = armory().scanner_range(*own);
    const Vec3 from = space.ship().position;
    add_ships(list, from, reach);
    add_places(list, space, reach);
    for (const Crate& crate : field_.crates()) {
        const float distance = length(crate.position - from);
        if (reached(distance, reach))
            list.push_back({Contact::Kind::Loot, crate.id, distance, Attitude::Neutral, false});
    }
    std::stable_sort(list.begin(), list.end(), [](const Contact& a, const Contact& b) {
        const bool first = a.attitude == Attitude::Hostile, second = b.attitude == Attitude::Hostile;
        return first != second ? first : a.distance < b.distance;
    });
    return list;
}

// A dot on a ship in view that is no enemy, a pointer at the edge for an enemy or the target out of view.
void Skirmish::mark_ship(Painter& painter, const FlightView& view, const ShipState& own, const Contact& contact) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const Vec3 at = battle_->find(contact.id)->ship.position;
    const bool chosen = contact.id == target_, hostile = contact.attitude == Attitude::Hostile;
    float x = 0, y = 0;
    if (view.project(at, x, y) && x >= 0 && x <= 1 && y >= 0 && y <= 1) {
        if (!hostile) dot_at(painter, {x * w, y * h}, 0.009f * h, colour_of(contact.attitude));
    } else if (hostile || chosen) {
        const Vec3 to = at - own.position;
        const Vec3 right = transform_direction(own.rotation, {1, 0, 0}),
                   up = transform_direction(own.rotation, {0, 1, 0});
        edge_pointer(painter, {dot(to, right), -dot(to, up)}, chosen ? kChosen : kHostile);
    }
}

// Small marks on what the scanner has.
void Skirmish::draw_contacts(Painter& painter, const FlightView& view, const Space& space,
                             const std::vector<Contact>& list) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    for (const Contact& contact : list) {
        float x = 0, y = 0;
        if (contact.kind == Contact::Kind::Solar) {
            const Vec3 at = space.sector().things[static_cast<size_t>(contact.id)].object.position;
            if (view.project(at, x, y))
                box_mark(painter, {x * w, y * h}, 0.006f * h, contact.id == space.target() ? kChosen : kPlain);
        } else if (contact.kind == Contact::Kind::Loot) {
            const Crate* crate = field_.find(contact.id);
            if (crate && view.project(crate->position, x, y))
                plus_mark(painter, {x * w, y * h}, 0.006f * h, kLootColor);
        } else {
            mark_ship(painter, view, space.ship(), contact);
        }
    }
}

std::string Skirmish::contact_name(const Contact& contact, const Space& space, const HudWords& words) const {
    if (contact.kind == Contact::Kind::Solar)
        return thing_name(words.texts, space.sector().things[static_cast<size_t>(contact.id)], words.german);
    if (contact.kind == Contact::Kind::Loot) {
        const Crate* crate = field_.find(contact.id);
        if (!crate) return "";
        const auto ids = loot_table().names.find(crate->item);
        const std::string name = ids != loot_table().names.end() ? words.texts.name(ids->second) : "";
        return name.empty() ? crate->item : name;
    }
    const std::string& arch = battle_->find(contact.id)->spec.arch;
    const std::string name = words.texts.name(armory().name_ids(arch));
    return name.empty() ? arch : name;
}

// The filter buttons above the list, the arrows beside them when there are more rows than fit.
void Skirmish::draw_buttons(Painter& painter, size_t rows) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float side = 0.03f * h, step = 0.036f * h;
    Box box{0.01f * w, 0.26f * h, side, side};
    for (const ContactFilter filter : {ContactFilter::Important, ContactFilter::Ships, ContactFilter::Solars,
                                       ContactFilter::Loot, ContactFilter::All}) {
        const std::uint32_t color = filter == filter_ ? kChosen : kPlain;
        const Point at{box.x + side / 2, box.y + side / 2};
        const float half = 0.27f * side, thin = 0.14f * side;
        painter.fill(box, kBack);
        if (filter == ContactFilter::Important) {
            painter.fill({at.x - thin / 2, at.y - half - thin, thin, 2 * half}, color);
            dot_at(painter, {at.x, at.y + half + thin / 2}, thin, color);
        } else if (filter == ContactFilter::Ships) {
            kind_mark(painter, Contact::Kind::Ship, {at, half, color});
        } else if (filter == ContactFilter::Solars) {
            kind_mark(painter, Contact::Kind::Solar, {at, half, color});
        } else if (filter == ContactFilter::Loot) {
            kind_mark(painter, Contact::Kind::Loot, {at, half, color});
        } else {
            for (const float line : {-1.0f, 0.0f, 1.0f})
                painter.fill({at.x - half, at.y + line * half - thin / 2, 2 * half, thin}, color);
        }
        hits_.push_back({shares(painter, box), ListHit::Does::Filter, filter, {}});
        box.x += step;
    }
    if (rows <= kListRows) return;
    for (const float way : {-1.0f, 1.0f}) {
        const bool more = way < 0 ? scroll_ > 0 : scroll_ + kListRows < rows;
        painter.fill(box, kBack);
        arrow(painter, box, way, more ? kPlain : kBack);
        hits_.push_back({shares(painter, box), way < 0 ? ListHit::Does::Up : ListHit::Does::Down, filter_, {}});
        box.x += step;
    }
}

// The contacts on the left, mark, name and distance, enemies first.
void Skirmish::draw_list(Painter& painter, const Space& space, const HudWords& words,
                         const std::vector<Contact>& list) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.024f * h);
    std::vector<Contact> shown;
    for (const Contact& contact : list)
        if (passes(contact, filter_)) shown.push_back(contact);
    scroll_ = std::min(scroll_, shown.size() > kListRows ? shown.size() - kListRows : 0);
    hits_.clear();
    draw_buttons(painter, shown.size());
    const float left = 0.01f * w, row = 0.028f * h;
    float top = 0.3f * h;
    for (size_t i = scroll_; i < shown.size() && i < scroll_ + kListRows; ++i, top += row) {
        const Contact& contact = shown[i];
        const bool solar = contact.kind == Contact::Kind::Solar;
        const bool chosen =
            solar ? contact.id == space.target() : contact.kind != Contact::Kind::Loot && contact.id == target_;
        std::uint32_t color = contact.kind == Contact::Kind::Loot ? kLootColor : colour_of(contact.attitude);
        if (chosen) color = kChosen;
        kind_mark(painter, contact.kind, {{left + 0.008f * h, top + row / 2}, 0.005f * h, color});
        const std::string text = contact_name(contact, space, words) + "  " + distance_text(contact.distance);
        painter.text({left + 0.022f * h, top}, text, size, color);
        hits_.push_back({shares(painter, {left, top, 0.022f * h + painter.text_width(text, size), row}),
                         ListHit::Does::Row, filter_, contact});
    }
}

bool Skirmish::click(Point at, Space& space) {
    for (const ListHit& hit : hits_) {
        const Box& box = hit.box;
        if (at.x < box.x || at.x >= box.x + box.w || at.y < box.y || at.y >= box.y + box.h) continue;
        if (hit.does == ListHit::Does::Filter) {
            filter_ = hit.filter;
            scroll_ = 0;
        } else if (hit.does == ListHit::Does::Up) {
            if (scroll_ > 0) --scroll_;
        } else if (hit.does == ListHit::Does::Down) {
            ++scroll_;  // drawing stops it at the end
        } else if (hit.contact.kind == Contact::Kind::Solar) {
            space.select(hit.contact.id);
        } else if (hit.contact.kind != Contact::Kind::Loot) {
            target_ = hit.contact.id;
        }
        return true;
    }
    return false;
}

void Skirmish::draw_marks(Painter& painter, const FlightView& view, const Space& space) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    for (const auto& entry : battle_->fighters()) {
        const Fighter& ship = entry.second;
        float x = 0, y = 0;
        if (!ship.alive || !battle_->hostile(player_, entry.first) || !view.project(ship.ship.position, x, y)) continue;
        const bool chosen = entry.first == target_;
        const Point at{x * w, y * h};
        frame(painter, at, 0.022f * h, chosen ? kChosen : kHostile);
        if (!chosen) continue;
        const float left = at.x + 0.03f * h, wide = 0.09f * h, thin = 0.008f * h;
        bar(painter, {left, at.y - thin * 2, wide, thin}, share_of(ship.shield, ship.spec.shield.capacity),
            kShieldColor);
        bar(painter, {left, at.y, wide, thin}, share_of(ship.hull, ship.spec.hull), kHullColor);
        painter.text({left, at.y + thin * 2}, distance_text(length(ship.ship.position - space.ship().position)),
                     static_cast<int>(0.024f * h), kChosen);
        // Where to aim: ahead of the enemy by the time a shot needs.
        const GunArch* gun = main_gun(battle_->find(player_)->spec);
        if (!gun) continue;
        const Vec3 lead = lead_point(space.ship(), ship.ship, gun->muzzle_velocity);
        if (view.project(lead, x, y)) frame(painter, {x * w, y * h}, 0.008f * h, kChosen);
    }
}

// Shield, hull and energy of the own ship, bottom left.
void Skirmish::draw_own(Painter& painter) const {
    const Fighter* own = battle_->find(player_);
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float wide = 0.16f * w, thin = 0.012f * h, left = 0.01f * w;
    bar(painter, {left, 0.88f * h, wide, thin}, share_of(own->shield, own->spec.shield.capacity), kShieldColor);
    bar(painter, {left, 0.90f * h, wide, thin}, share_of(own->hull, own->spec.hull), kHullColor);
    bar(painter, {left, 0.92f * h, wide, thin}, share_of(own->energy, own->spec.power.capacity), kEnergyColor);
    char kits[64];
    std::snprintf(kits, sizeof(kits), "G %d  F %d  Q %d  C %d  E %d", own->repairs, own->batteries,
                  ammo_left(*own, Weapon::Missile) + ammo_left(*own, Weapon::Torpedo),
                  ammo_left(*own, Weapon::Countermeasure), ammo_left(*own, Weapon::Mine));
    painter.text({left, 0.94f * h}, kits, static_cast<int>(0.024f * h), kShieldColor);
}

void Skirmish::draw_hud(Painter& painter, const FlightView& view, const Space& space, const HudWords& words) const {
    hits_.clear();
    const std::vector<Contact> list = contacts(space);
    draw_contacts(painter, view, space, list);
    const bool fighting = battle_ && battle_->find(player_);
    if (fighting) draw_marks(painter, view, space);
    if (!list.empty()) draw_list(painter, space, words, list);
    if (fighting) draw_own(painter);
}

}  // namespace fl
