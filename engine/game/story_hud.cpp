// What a mission adds to the screen, in a plain design of our own: the objective, the radio, the chosen ship, the
// targets and the windows that wait for an answer.
#include <algorithm>

#include "core/text.h"
#include "game/story.h"
#include "game/voyage.h"

namespace fl {
namespace {

constexpr std::uint32_t kPicked = 0xFF70D0FFu, kMark = 0xFFFFD040u, kBack = 0xC0101828u, kButton = 0xD0204878u,
                        kText = 0xFFFFFFFFu, kQuiet = 0xFF90B8E0u;

// Lines below each other; returns how far down they go.
float lines(Painter& painter, const std::vector<std::string>& text, Point at, int size) {
    for (const std::string& line : text) {
        painter.text(at, line, size, kText);
        at.y += static_cast<float>(size) * 1.25f;
    }
    return at.y;
}

void button(Painter& painter, const Box& box, const std::string& label, int size) {
    painter.fill(box, kButton);
    painter.text(
        {box.x + (box.w - painter.text_width(label, size)) / 2, box.y + (box.h - static_cast<float>(size)) / 2}, label,
        size, kText);
}

}  // namespace

void Story::draw_ships(Painter& painter, const FlightView& view) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.024f * h);
    for (const std::string& name : fleet_.names()) {
        const Fighter* ship = fleet_.fighter(name);
        const bool picked = name == picked_, marked = fleet_.marked().count(lower(name)) > 0;
        float x = 0, y = 0;
        if (!ship || (!picked && !marked) || !view.project(ship->ship.position, x, y)) continue;
        const float half = 0.028f * h, line = std::max(1.0f, 0.003f * h);
        const std::uint32_t color = picked ? kPicked : kMark;
        for (const float side : {-1.0f, 1.0f}) {
            painter.fill({x * w - half, y * h + side * half, half * 2, line}, color);
            painter.fill({x * w + side * half, y * h - half, line, half * 2}, color);
        }
        const MissionShip* who = find_named(runner_.mission().ships, name);
        const MissionNpc* npc = who ? find_named(runner_.mission().npcs, who->npc) : nullptr;
        const std::string title = npc ? texts_.name(npc->name_ids) : "";
        const std::string tag = name == formation_ ? word("  (formation)", "  (Formation)") : "";
        painter.text({x * w - half, y * h + half + 4}, (title.empty() ? name : title) + tag, size, color);
    }
}

void Story::draw_window(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.028f * h);
    painter.fill({0.2f * w, 0.15f * h, 0.6f * w, 0.65f * h}, 0xF0101828u);
    const bool offer = offering_ >= 0;
    const std::string title = offer ? word("Offer", "Angebot") : popups_.front().title;
    const std::string body = offer ? texts_.card(runner_.mission().offer_ids) : popups_.front().body;
    painter.text({0.23f * w, 0.18f * h}, title, size, kQuiet);
    lines(painter, wrapped(painter, body, size, 0.54f * w), {0.23f * w, 0.24f * h}, size);
    const Box accept{0.33f * w, 0.70f * h, 0.14f * w, 0.065f * h}, reject{0.53f * w, 0.70f * h, 0.14f * w, 0.065f * h};
    if (!offer) {
        button(painter, {0.43f * w, 0.70f * h, 0.14f * w, 0.065f * h}, word("Close (Enter)", "Schließen (Enter)"),
               size);
        return;
    }
    button(painter, accept, word("Accept (Enter)", "Annehmen (Enter)"), size);
    button(painter, reject, word("Decline (Esc)", "Ablehnen (Esc)"), size);
}

void Story::draw(Painter& painter, const FlightView& view) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.026f * h);
    StageCamera away;
    if (voyage_.shows_films() && camera(away)) {  // a camera of the mission: only who talks and what asks
        comm_.draw(painter);
        if (paused()) draw_window(painter);
        return;
    }
    if (docked_.empty()) draw_ships(painter, view);
    if (!objective_text_.empty()) {
        const std::vector<std::string> text = wrapped(painter, objective_text_, size, 0.26f * w);
        painter.fill(
            {0.72f * w, 0.05f * h, 0.27f * w, static_cast<float>(text.size()) * static_cast<float>(size) * 1.25f + 8},
            kBack);
        lines(painter, text, {0.725f * w, 0.05f * h + 4}, size);
    }
    comm_.draw(painter);
    const MissionOutcome outcome = runner_.outcome();
    if (outcome != MissionOutcome::Running) {
        const std::string text = outcome == MissionOutcome::Succeeded ? word("Mission complete", "Auftrag erfüllt")
                                                                      : word("Mission failed", "Auftrag gescheitert");
        painter.text({0.5f * w - painter.text_width(text, size) / 2, 0.3f * h}, text, size, kMark);
    }
    if (paused()) draw_window(painter);
}

}  // namespace fl
