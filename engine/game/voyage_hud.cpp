// The HUD of a flight and of a base: what the player reads over the picture. It only draws, it changes no state.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "game/voyage.h"

namespace fl {
namespace {

// The picture of a mission camera has this shape, whatever lens the script has (freelancer.exe 0x0041a140).
constexpr float kLetterbox = 1.85f;
constexpr float kFadeIn = 1;  // seconds: a landing comes out of the black (freelancer.exe 0x00447c30)

// Black above and below a picture of that shape.
void draw_bars(Painter& painter, float aspect) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float bar = (h - w / aspect) / 2;
    if (bar <= 0) return;
    painter.fill({0, 0, w, bar}, 0xFF000000u);
    painter.fill({0, h - bar, w, bar}, 0xFF000000u);
}

// Black over the whole picture, 0..1.
void draw_darkness(Painter& painter, float black) {
    if (black <= 0) return;
    painter.fill({0, 0, static_cast<float>(painter.width()), static_cast<float>(painter.height())},
                 static_cast<std::uint32_t>(std::lround(std::min(1.0f, black) * 255)) << 24);
}

std::string clock_text(double seconds) {
    char text[32];
    const int whole = static_cast<int>(seconds);
    std::snprintf(text, sizeof(text), "%02d:%02d.%d", whole / 60, whole % 60, static_cast<int>(seconds * 10) % 10);
    return text;
}

}  // namespace

void Voyage::draw_target(Painter& painter) const {
    if (space_.target() < 0) return;
    const Thing& thing = space_.sector().things[static_cast<size_t>(space_.target())];
    float x = 0, y = 0;
    if (!view_.project(thing.object.position, x, y) || x < 0 || x > 1 || y < 0 || y > 1) return;
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float cx = x * w, cy = y * h, half = 0.03f * h, line = std::max(1.0f, 0.003f * h);
    const std::uint32_t color = 0xFF70D0FFu;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f}) {
            painter.fill({cx + sx * half - (sx > 0 ? half / 2 : 0), cy + sy * half, half / 2, line}, color);
            painter.fill({cx + sx * half, cy + sy * half - (sy > 0 ? half / 2 : 0), line, half / 2}, color);
        }
    const int size = static_cast<int>(0.028f * h);
    painter.text({cx + half + 6, cy - half}, thing_name(texts_, thing, german_), size, color);
    painter.text({cx + half + 6, cy - half + size},
                 distance_text(length(thing.object.position - space_.ship().position)), size, color);
}

// Speed, throttle and the state of the engines, bottom middle.
void Voyage::draw_status(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const ShipState& ship = space_.ship();
    const int size = static_cast<int>(0.04f * h);
    char speed[32];
    std::snprintf(speed, sizeof(speed), "%.0f m/s", length(ship.velocity));
    painter.text({0.5f * w - painter.text_width(speed, size) / 2, 0.84f * h}, speed, size, 0xFFFFFFFFu);
    painter.fill({0.4f * w, 0.9f * h, 0.2f * w, 0.012f * h}, 0x80203040u);
    painter.fill({0.4f * w, 0.9f * h, 0.2f * w * ship.throttle, 0.012f * h}, 0xFF70D0FFu);

    std::string state;
    if (ship.drifting) state = word("ENGINE OFF", "ANTRIEB AUS");
    if (ship.cruise >= 0)
        state = cruising(ship, space_.stats()) ? word("CRUISE", "REISEANTRIEB")
                                               : word("CRUISE CHARGING", "REISEANTRIEB LÄDT");
    if (space_.current_order() == Order::Goto) state = word("GOTO", "ANFLUG");
    if (space_.current_order() == Order::Dock) state = word("DOCKING", "ANDOCKEN");
    if (space_.current_order() == Order::Lane) state = word("TRADE LANE", "HANDELSROUTE");
    if (pilot_) state = "AUTOPILOT  " + state;
    painter.text({0.5f * w - painter.text_width(state, size) / 2, 0.92f * h}, state, size, 0xFF70D0FFu);
}

// The keys the player has set, in the order of what one needs first.
std::string Voyage::key_hint() const {
    const auto key = [this](KeyAction action) { return keys_.name(action); };
    const std::string gap = "   ";
    return key(KeyAction::MouseFlight) + word(": mouse flight", ": Maussteuerung") + gap + key(KeyAction::ThrottleUp) +
           "/" + key(KeyAction::ThrottleDown) + word(": throttle", ": Schub") + gap + key(KeyAction::Cruise) +
           word(": cruise", ": Reiseantrieb") + gap + key(KeyAction::Thruster) + word(": thruster", ": Nachbrenner") +
           gap + key(KeyAction::NextTarget) + word(": target", ": Ziel") + gap + key(KeyAction::Goto) +
           word(": goto", ": Anflug") + gap + key(KeyAction::Dock) + word(": dock", ": Andocken") + gap +
           key(KeyAction::Map) + word(": map", ": Karte") + gap + key(KeyAction::Cockpit) +
           word(": cockpit", ": Cockpit") + gap + key(KeyAction::Fire) + word(": fire", ": Feuer") + gap +
           key(KeyAction::NextEnemy) + word(": enemy", ": Gegner");
}

void Voyage::draw_room_hud(Painter& painter) const {
    if (const SceneView* playing = film()) {
        if (visit_->plays() == Visit::Play::Landing && visit_->entrance() && playing == visit_->entrance()->film())
            draw_darkness(painter, 1 - static_cast<float>(playing->run().time()) / kFadeIn);
        draw_bars(painter, playing->run().lens().aspect);
        if (story_ && story_->paused()) story_->draw(painter, view_);  // the window of an offer over its scene
        return;
    }
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    painter.text({0.01f * w, 0.01f * h}, place_name(docked_), static_cast<int>(0.028f * h), 0xFFC0D8F0u);
    draw_waiting(painter, 0.045f * h);
    if (trade_) trade_->draw(painter, player_);
    if (dealer_) dealer_->draw(painter, player_);
    if (board_) board_->draw(painter, job_ ? job_->objective() : "");
    visit_->draw(painter);
    if (talk_) talk_->draw(painter, visit_->guest_boxes());
    if (standings_.open()) standings_.draw(painter);
    if (story_) story_->draw(painter, view_);
    draw_notice(painter);
}

void Voyage::draw_hud(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.028f * h);
    if (visit_) {
        draw_room_hud(painter);
        return;
    }
    draw_darkness(painter, space_.darkness());
    // No HUD and no radio window, only what waits for an answer. A window the player opens in flight stays on top.
    if (looks_away() || (letterbox_ > 0 && !window_open())) {
        draw_bars(painter, w / h + (kLetterbox - w / h) * letterbox_);
        if (story_) story_->draw_pause(painter);
        return;
    }
    if (map_.open()) {
        map_.draw(painter, space_);
        draw_status(painter);
        if (job_)
            painter.text({0.01f * w, 0.01f * h},
                         job_->objective() + word("   Del: abort the mission", "   Entf: Einsatz abbrechen"), size,
                         0xFFFFD040u);
        return;
    }
    draw_target(painter);
    skirmish_.draw_hud(painter, view_, space_, {texts_, german_});
    draw_status(painter);
    if (story_) story_->draw(painter, view_);
    if (job_) job_->draw(painter, view_);
    draw_notice(painter);
    if (hold_list_.open()) hold_list_.draw(painter, hold_lines_, std::max(0, hold_));
    if (standings_.open()) standings_.draw(painter);
    if (mouse_flight_ || button_ || keys_.held(KeyAction::Fire, held_)) {
        const float x = 0.5f * w + pointer_x_ * 0.5f * h, y = 0.5f * h + pointer_y_ * 0.5f * h;
        painter.fill({x - 8, y - 1, 16, 2}, 0xC0FFFFFFu);
        painter.fill({x - 1, y - 8, 2, 16}, 0xC0FFFFFFu);
    }
    painter.text({0.01f * w, 0.01f * h}, texts_.name(space_.sector().name), size, 0xFFC0D8F0u);
    draw_waiting(painter, 0.045f * h);
    painter.text({0.99f * w - painter.text_width("00:00.0", size), 0.01f * h}, clock_text(space_.time()), size,
                 0xFFC0D8F0u);
    if (!docked_.empty() || space_.time() < message_until_) {
        painter.text({0.5f * w - painter.text_width(message_, size) / 2, 0.2f * h}, message_, size, 0xFFFFFFFFu);
        if (!docked_.empty()) {
            const std::string hint = word("Enter: launch", "Enter: starten");
            painter.text({0.5f * w - painter.text_width(hint, size) / 2, 0.25f * h}, hint, size, 0xFF90B8E0u);
        }
    }
    painter.text({0.01f * w, 0.965f * h}, key_hint(), static_cast<int>(0.022f * h), 0xFF707880u);
}

void Voyage::draw_notice(Painter& painter) const {
    if (clock_ >= notice_until_) return;
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.03f * h);
    const float wide = painter.text_width(notice_, size);
    painter.fill({(w - wide) / 2 - 8, 0.03f * h, wide + 16, 0.045f * h}, 0xD0101828u);
    painter.text({(w - wide) / 2, 0.037f * h}, notice_, size, 0xFFFFD040u);
}

void Voyage::draw_waiting(Painter& painter, float top) const {
    if (story_ || player_.worth_due <= 0) return;
    const std::string text = word("Next mission: earn $ ", "Nächste Mission: noch $ ") + std::to_string(to_go_) +
                             word(" more", " verdienen");
    painter.text({0.01f * static_cast<float>(painter.width()), top}, text,
                 static_cast<int>(0.024f * static_cast<float>(painter.height())), 0xFFFFD040u);
}

}  // namespace fl
