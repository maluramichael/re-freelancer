// What the fight puts on the HUD: marks on the other ships, pointers at the screen edge, the contact list and the state
// of the own ship. The original puts a small mark on everything that can be targeted and lists the contacts its scanner
// reaches (docs/original.md). Shapes, colours and layout are our own.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/skirmish.h"

namespace fl {
namespace {

constexpr std::uint32_t kHostile = 0xFFFF6050u, kChosen = 0xFFFFD040u, kNeutral = 0xFFC0D8F0u, kFriendly = 0xFF70E090u,
                        kShieldColor = 0xFF60A0FFu, kHullColor = 0xFFE06040u, kEnergyColor = 0xFF70E090u,
                        kBack = 0x80203040u;
constexpr size_t kListRows = 8;  // ponytail: no scrolling and no filters, the nearest rows are what one needs

std::uint32_t colour_of(Attitude attitude) {
    if (attitude == Attitude::Hostile) return kHostile;
    return attitude == Attitude::Friendly ? kFriendly : kNeutral;
}

void bar(Painter& painter, const Box& box, float share, std::uint32_t color) {
    painter.fill(box, kBack);
    painter.fill({box.x, box.y, box.w * std::max(0.0f, std::min(1.0f, share)), box.h}, color);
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

// A chevron of squares at the screen's edge, its tip towards `way` (screen directions, from the middle).
void edge_pointer(Painter& painter, Point way, std::uint32_t color) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float far = std::sqrt(way.x * way.x + way.y * way.y);
    const Point d = far > 0 ? Point{way.x / far, way.y / far} : Point{0, 1};  // dead astern points down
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

}  // namespace

std::string distance_text(float metres) {
    char text[32];
    if (metres < 1000)
        std::snprintf(text, sizeof(text), "%.0f m", metres);
    else
        std::snprintf(text, sizeof(text), "%.1f km", metres / 1000);
    return text;
}

std::vector<Contact> Skirmish::contacts() const {
    std::vector<Contact> list;
    const Fighter* own = battle_ ? battle_->find(player_) : nullptr;
    if (!own) return list;
    // The original has no limit without a scanner.
    const float reach = armory_->scanner_range(own->spec);
    for (const auto& entry : battle_->fighters()) {
        const Fighter& other = entry.second;
        const float distance = length(other.ship.position - own->ship.position);
        if (entry.first == player_ || !other.alive || other.cloaked() || (reach > 0 && distance > reach)) continue;
        Attitude attitude = Attitude::Hostile;
        if (!battle_->hostile(player_, entry.first)) {
            const std::string group = group_of(entry.first);
            attitude = group.empty() ? Attitude::Neutral : reputation_.attitude(group);
            // A ship that does not shoot at the player is not shown as one that does.
            if (attitude == Attitude::Hostile) attitude = Attitude::Neutral;
        }
        if (other.spec.type == "solar" && attitude != Attitude::Hostile) continue;
        list.push_back({entry.first, distance, attitude});
    }
    std::sort(list.begin(), list.end(), [](const Contact& a, const Contact& b) {
        const bool first = a.attitude == Attitude::Hostile, second = b.attitude == Attitude::Hostile;
        return first != second ? first : a.distance < b.distance;
    });
    return list;
}

// Small squares on the ships that are no enemies, pointers at the edge for enemies and the target that are out of view.
void Skirmish::draw_contacts(Painter& painter, const FlightView& view, const std::vector<Contact>& list) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const ShipState& own = battle_->find(player_)->ship;
    const Vec3 right = transform_direction(own.rotation, {1, 0, 0}), up = transform_direction(own.rotation, {0, 1, 0});
    for (const Contact& contact : list) {
        const Vec3 at = battle_->find(contact.ship)->ship.position;
        const bool chosen = contact.ship == target_, hostile = contact.attitude == Attitude::Hostile;
        float x = 0, y = 0;
        if (view.project(at, x, y) && x >= 0 && x <= 1 && y >= 0 && y <= 1) {
            if (!hostile) dot_at(painter, {x * w, y * h}, 0.009f * h, colour_of(contact.attitude));
        } else if (hostile || chosen) {
            const Vec3 to = at - own.position;
            edge_pointer(painter, {dot(to, right), -dot(to, up)}, chosen ? kChosen : kHostile);
        }
    }
}

// The contacts on the left, name and distance, enemies first.
void Skirmish::draw_list(Painter& painter, const Texts& texts, const std::vector<Contact>& list) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.024f * h);
    float top = 0.3f * h;
    size_t rows = 0;
    for (const Contact& contact : list) {
        const Fighter& ship = *battle_->find(contact.ship);
        if (ship.spec.type == "solar") continue;
        if (++rows > kListRows) break;
        std::string name = texts.name(armory_->name_ids(ship.spec.arch));
        if (name.empty()) name = ship.spec.arch;
        painter.text({0.01f * w, top}, name + "  " + distance_text(contact.distance), size,
                     contact.ship == target_ ? kChosen : colour_of(contact.attitude));
        top += 0.028f * h;
    }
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

void Skirmish::draw_hud(Painter& painter, const FlightView& view, const Space& space, const Texts& texts) const {
    if (!battle_ || !battle_->find(player_)) return;
    const std::vector<Contact> list = contacts();
    draw_contacts(painter, view, list);
    draw_marks(painter, view, space);
    draw_list(painter, texts, list);
    draw_own(painter);
}

}  // namespace fl
