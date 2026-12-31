#include "game/front_end.h"

#include "re/vk.h"

namespace fl {
namespace {

void draw_rows(Painter& painter, const std::vector<MenuItem>& rows, int selected) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    for (size_t i = 0; i < rows.size(); ++i) {
        const MenuItem& row = rows[i];
        const Box box{row.left * w, row.top * h, (row.right - row.left) * w, (row.bottom - row.top) * h};
        const bool active = static_cast<int>(i) == selected;
        painter.fill(box, active ? 0xFFB4E7F5u : 0xFF263B49u);
        const float inset = 0.017f * w;
        const int size = fitting(painter, row.label, static_cast<int>(0.033f * h), box.w - 2 * inset);
        painter.text({box.x + inset, box.y + (box.h - static_cast<float>(size)) * 0.5f}, row.label, size,
                     active        ? 0xFF132B36u
                     : row.enabled ? 0xFFE2F2F9u
                                   : 0xFF98A7B1u);
    }
}

}  // namespace

const std::vector<MenuItem>& FrontEnd::items() const {
    if (screen_ == Screen::Pause) return pause_items_;
    if (screen_ == Screen::Confirm) return confirmation_items_;
    return items_;
}

void FrontEnd::pause() {
    voyage_->release_all();
    hand_save_ = HandSave::None;
    items_[kLoadItem].enabled = !offered_saves().empty();
    pause_items_ = {
        {Screen::Space, german_ ? "Weiterspielen" : "Resume", true},
        {Screen::Pause, "", false},
        {Screen::Saves, german_ ? "Spiel laden" : "Load game", false},
        {Screen::Options, german_ ? "Optionen" : "Options", menu_allowed_},
        {Screen::Menu, german_ ? "Zum Hauptmenü" : "Return to title", true},
        {Screen::Confirm, german_ ? "Neues Spiel starten" : "Start a new game", true},
    };
    for (size_t i = 0; i < pause_items_.size(); ++i) {
        MenuItem& row = pause_items_[i];
        row.left = 0.066f;
        row.right = 0.406f;
        row.top = 0.218f + 0.09f * static_cast<float>(i);
        row.bottom = row.top + 0.077f;
    }
    enter(Screen::Pause);
}

void FrontEnd::refresh_pause() {
    pause_items_[1].label = save_row_label();
    pause_items_[1].enabled = can_save_by_hand() && hand_save_ != HandSave::Done;
    pause_items_[2].enabled = items_[kLoadItem].enabled;
}

void FrontEnd::space_key(int code, bool menu) {
    if (code == re::kVkEscape) {
        if (!voyage_->cancel()) pause();
    } else if (menu) {
        voyage_->release_all();
        open_options();
    } else if (code == re::kVkF1 && !voyage_->film()) {
        pause();
    } else {
        voyage_->press(code);
    }
}

void FrontEnd::pause_key(int code, bool menu) {
    if (screen_ == Screen::Confirm) {
        if (code == re::kVkEscape)
            enter(behind_confirmation_);
        else
            menu_key(code);
    } else if (code == re::kVkEscape || code == re::kVkF1)
        enter(Screen::Space);
    else if (menu)
        open_options();
    else
        menu_key(code);
}

void FrontEnd::activate_pause() {
    switch (pause_items_[static_cast<size_t>(selected_)].leads_to) {
        case Screen::Space:
            enter(Screen::Space);
            break;
        case Screen::Pause:
            save_by_hand();
            break;
        case Screen::Saves:
            load_game();
            break;
        case Screen::Options:
            open_options();
            break;
        case Screen::Menu:
            request_leave(Leave::Title);
            break;
        case Screen::Confirm:
            request_leave(Leave::NewGame);
            break;
        case Screen::Film:
        case Screen::Credits:
        case Screen::Quit:
            break;
    }
}

std::string FrontEnd::progress(const PlayerState& player) const {
    PlayerState state = player;
    state.description.clear();
    state.time = 0;
    std::string text = player_text(state);
    if (voyage_->docked().empty())
        text += voyage_->space().sector().system + ":" + std::to_string(voyage_->space().time());
    if (const Story* story = voyage_->story())
        for (const MissionTrigger* trigger : story->runner().waiting()) text += "\n" + trigger->nickname;
    return text;
}

void FrontEnd::request_leave(Leave action) {
    if (!voyage_ || saved_progress_ == progress(voyage_->saved())) {
        perform_leave(action);
        return;
    }
    voyage_->release_all();
    behind_confirmation_ = screen_;
    pending_leave_ = action;
    confirmation_items_ = {
        {Screen::Confirm, german_ ? "Spiel behalten" : "Keep playing", true, 0.22f, 0.51f, 0.78f, 0.59f},
        {Screen::Confirm, german_ ? "Fortschritt verwerfen" : "Discard progress", true, 0.22f, 0.61f, 0.78f, 0.69f},
    };
    enter(Screen::Confirm);
}

void FrontEnd::perform_leave(Leave action) {
    switch (action) {
        case Leave::Title:
            generation_ += voyage_->generation() + 1;
            flight_sound_.reset();
            voyage_.reset();
            mixer_.drop_held();
            enter(Screen::Menu);
            break;
        case Leave::NewGame:
            new_game();
            break;
        case Leave::Load:
            load_save();
            break;
        case Leave::Quit:
            enter(Screen::Quit);
            break;
    }
}

bool FrontEnd::request_quit() {
    if (screen_ != Screen::Confirm && screen_ != Screen::Quit) request_leave(Leave::Quit);
    return screen_ == Screen::Quit;
}

void FrontEnd::draw_pause(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    painter.fill({0, 0, w, h}, 0x80121E28u);
    if (screen_ == Screen::Pause) {
        painter.fill({0.046f * w, 0.093f * h, 0.38f * w, 0.69f * h}, 0xF41B2A34u);
        painter.text({0.083f * w, 0.133f * h}, german_ ? "Spiel pausiert" : "Game paused", static_cast<int>(0.052f * h),
                     0xFFF4FBFFu);
    } else {
        painter.fill({0.19f * w, 0.32f * h, 0.62f * w, 0.40f * h}, 0xFF1B2A34u);
        const char* heading = german_ ? "Ungespeicherter Fortschritt" : "Unsaved progress";
        const char* question = "";
        switch (pending_leave_) {
            case Leave::Title:
                question = german_ ? "Zum Hauptmenü zurückkehren?" : "Return to title?";
                break;
            case Leave::NewGame:
                question = german_ ? "Ein neues Spiel starten?" : "Start a new game?";
                break;
            case Leave::Load:
                question = german_ ? "Den Spielstand laden?" : "Load the selected save?";
                break;
            case Leave::Quit:
                question = german_ ? "Das Spiel beenden?" : "Quit the game?";
                break;
        }
        painter.text({0.22f * w, 0.366f * h}, heading, static_cast<int>(0.05f * h), 0xFFF4FBFFu);
        painter.text({0.22f * w, 0.434f * h}, question, static_cast<int>(0.035f * h), 0xFFE2F2F9u);
    }
    draw_rows(painter, items(), selected_);
}

}  // namespace fl
