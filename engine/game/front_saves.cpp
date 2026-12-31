// The folder of saved games behind "load game": the autosave the flight writes into it, and the screen that lists,
// loads and deletes them, one save a row, with keys and mouse.
#include <algorithm>
#include <cstdio>
#include <ctime>
#include <iterator>
#include <memory>

#include "core/files.h"
#include "core/text.h"
#include "data/universe.h"
#include "game/front_end.h"
#include "re/vk.h"

namespace fl {
namespace {

constexpr int kRows = 8;  // of one page
constexpr float kListTop = 0.21f, kRowStep = 0.072f, kRowHigh = 0.064f;
constexpr std::uint32_t kGold = 0xFFF0C060u;

struct Column {
    const char* english;
    const char* german;
    float left, right;  // shares of the picture
};
constexpr Column kColumns[] = {{"SAVE", "SPIELSTAND", 0.05f, 0.34f},
                               {"PLACE", "ORT", 0.34f, 0.61f},
                               {"MISSION", "MISSION", 0.61f, 0.69f},
                               {"MONEY", "GELD", 0.69f, 0.81f},
                               {"DATE", "DATUM", 0.81f, 0.95f}};

// Local time as the language writes it, "-" for a save that does not say when it was made.
std::string date_text(long long time, bool german) {
    const auto seconds = static_cast<std::time_t>(time);
    const std::tm* local = time > 0 ? std::localtime(&seconds) : nullptr;
    char text[32] = {};
    if (!local || !std::strftime(text, sizeof(text), german ? "%d.%m.%Y %H:%M" : "%Y-%m-%d %H:%M", local)) return "-";
    return text;
}

// Where a line of text goes: shares of the picture.
struct Cell {
    float left, right, top;
};

struct Ink {
    int size;
    std::uint32_t color;
};

// Smaller if it has to be, so that it stays in its cell; in the middle of the height of a row.
void write_cell(Painter& painter, const Cell& cell, const std::string& text, const Ink& ink) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float inset = 0.008f * w;
    const int fit = fitting(painter, text, ink.size, (cell.right - cell.left) * w - 2 * inset);
    painter.text({cell.left * w + inset, cell.top * h + (kRowHigh * h - static_cast<float>(fit)) * 0.5f}, text, fit,
                 ink.color);
}

const char* button_label(SaveButton::Kind kind, bool german) {
    if (kind == SaveButton::Kind::Back) return german ? "ZURÜCK" : "BACK";
    if (kind == SaveButton::Kind::Previous) return german ? "SEITE ZURÜCK" : "PREVIOUS";
    return german ? "SEITE VOR" : "NEXT";
}

// `own`: the chosen save can be deleted, the autosave cannot.
const char* hint_text(bool own, bool asks, bool german) {
    if (asks)
        return german ? "Diesen Spielstand löschen?  Entf oder Enter: ja     Esc: nein"
                      : "Delete this save?  Delete or Enter: yes     Esc: no";
    if (own)
        return german ? "Enter: laden     Entf: löschen     Esc: zurück"
                      : "Enter: load     Delete: delete     Esc: back";
    return german ? "Enter: laden     Esc: zurück" : "Enter: load     Esc: back";
}

std::string save_title(const SaveSlot& slot) {
    if (slot.autosave) return "Autosave";
    if (!slot.description.empty()) return slot.description;
    const std::string name = slot.file.substr(slot.file.find_last_of("\\/") + 1);
    return name.substr(0, name.rfind('.'));
}

void draw_row(Painter& painter, const SaveList& list, const SaveButton& button, bool german) {
    const auto at = static_cast<size_t>(button.row);
    const SaveSlot& slot = list.slots[at];
    const std::string cells[] = {save_title(slot), list.places[at],
                                 slot.player.mission.empty() ? "-" : slot.player.mission,
                                 std::to_string(slot.player.money) + " $", date_text(slot.time, german)};
    const bool chosen = button.row == list.row;
    const int size = static_cast<int>(0.032f * static_cast<float>(painter.height()));
    for (size_t i = 0; i < std::size(kColumns); ++i) {
        const bool marked = i == 0 && slot.autosave && !chosen;
        write_cell(painter, {kColumns[i].left, kColumns[i].right, button.top}, cells[i],
                   {size, marked   ? kGold
                          : chosen ? 0xFFFFFFFFu
                                   : 0xFF90B8E0u});
    }
}

}  // namespace

// An installation from before the folder kept its one save beside it: that one is offered too.
std::vector<SaveSlot> FrontEnd::offered_saves() const {
    if (save_folder_.empty()) return {};
    const std::string beside = save_folder_.substr(0, save_folder_.find_last_of("\\/") + 1) + "autosave.fl";
    std::vector<SaveSlot> saves = list_saves(save_folder_, beside);
    std::stable_partition(saves.begin(), saves.end(), [](const SaveSlot& slot) { return slot.autosave; });
    return saves;
}

void FrontEnd::set_save_folder(const std::string& folder) {
    if (folder != save_folder_) preserve_autosave_ = true;
    save_folder_ = folder;
    items_[kLoadItem].enabled = !offered_saves().empty();
}

bool FrontEnd::archive_autosave() {
    if (!preserve_autosave_) return true;
    const auto slots = offered_saves();
    if (!slots.empty() && slots.front().autosave) {
        const SaveSlot& previous = slots.front();
        const std::string label = german_ ? "Vorheriger Autosave" : "Previous autosave";
        if (write_save(save_folder_, previous.player, label).empty()) {
            std::printf("cannot archive %s\n", previous.file.c_str());
            return false;
        }
    }
    preserve_autosave_ = false;
    return true;
}

void FrontEnd::remember_save(const std::string& file, const PlayerState& player) {
    saved_file_ = file;
    saved_progress_ = progress(player);
}

void FrontEnd::autosave(const PlayerState& player) {
    if (save_folder_.empty()) return;
    if (!archive_autosave()) return;
    PlayerState saved = player;
    saved.description.clear();  // that of a loaded save is not this one's
    saved.time = static_cast<long long>(std::time(nullptr));
    const std::string file = save_folder_ + "/autosave.fl";
    if (make_folder(save_folder_) && write_player(file, saved)) {
        items_[kLoadItem].enabled = true;
        if (saved.loadable()) remember_save(file, player);
    } else
        std::printf("cannot write %s\n", file.c_str());
}

void FrontEnd::enable_save_rows() {
    options_->set_enabled("save_game", can_save_by_hand());
    options_->set_enabled("load_game", !offered_saves().empty());
}

// On a base, in a flight that keeps its games, and not while a scene plays.
bool FrontEnd::can_save_by_hand() const {
    return voyage_ && keeps_ && !save_folder_.empty() && !voyage_->docked().empty() && !voyage_->film();
}

std::string FrontEnd::save_row_label() const {
    if (hand_save_ == HandSave::Done) return german_ ? "Gespeichert" : "Saved";
    if (hand_save_ == HandSave::Failed) return german_ ? "Speichern ging nicht" : "Could not save";
    std::string label = german_ ? "Spiel speichern" : "Save game";
    if (!voyage_ || voyage_->docked().empty()) label += german_ ? " (nur auf einer Basis)" : " (only on a base)";
    return label;
}

// A file of its own, named by where the player stands. Once until the menu closes.
void FrontEnd::save_by_hand() {
    if (!can_save_by_hand() || hand_save_ == HandSave::Done) return;
    const std::map<std::string, Base> bases = load_bases(install_);
    std::string description = base_title(bases, names_, voyage_->docked());
    for (const StarSystem& system : list_systems(install_))
        if (same_name(system.nickname, voyage_->space().sector().system)) {
            const std::string name = names_.name(system.name);
            description += ", " + (name.empty() ? system.nickname : name);
        }
    const PlayerState player = voyage_->saved();
    const std::string file = write_save(save_folder_, player, description);
    hand_save_ = file.empty() ? HandSave::Failed : HandSave::Done;
    if (file.empty())
        std::printf("cannot write a saved game into %s\n", save_folder_.c_str());
    else {
        items_[kLoadItem].enabled = true;
        remember_save(file, player);
    }
    enable_save_rows();
    if (screen_ == Screen::Pause) {
        refresh_pause();
        if (hand_save_ == HandSave::Done) select(0);
    }
}

void FrontEnd::fill_save_list() {
    saves_.slots = offered_saves();
    saves_.places.clear();
    const std::map<std::string, Base> bases = load_bases(install_);
    for (const SaveSlot& slot : saves_.slots)
        saves_.places.push_back(slot.player.base.empty() ? "-" : base_title(bases, names_, slot.player.base));
    saves_.row = std::max(0, std::min(saves_.row, static_cast<int>(saves_.slots.size()) - 1));
    saves_.asks = false;
    // the last one may be gone, deleted here or by hand
    items_[kLoadItem].enabled = !saves_.slots.empty();
    if (saves_.slots.empty()) selected_ = 0;
}

void FrontEnd::load_game() {
    saves_.row = 0;
    fill_save_list();
    if (!saves_.slots.empty()) {
        behind_saves_ = screen_ == Screen::Options ? behind_options_ : screen_;
        enter(Screen::Saves);
    }
}

// Goes on where the game was saved: at the save point of the mission, else on the base.
void FrontEnd::load_save() {
    const SaveSlot& slot = saves_.slots.at(static_cast<size_t>(saves_.row));
    try {
        auto voyage = std::make_unique<Voyage>(install_, names_, german_);
        voyage->load(slot.player, &mixer_);
        sound(confirm_);
        start(std::move(voyage));
        preserve_autosave_ = !slot.autosave;
        remember_save(slot.file, voyage_->saved());
    } catch (const std::exception& error) {
        std::printf("cannot load %s: %s\n", slot.file.c_str(), error.what());
    }
}

void FrontEnd::delete_chosen() {
    const SaveSlot& slot = saves_.slots.at(static_cast<size_t>(saves_.row));
    if (!slot.autosave) {
        if (!delete_save(slot.file))
            std::printf("cannot delete %s\n", slot.file.c_str());
        else if (slot.file == saved_file_) {
            saved_file_.clear();
            saved_progress_.clear();
        }
    }
    sound(confirm_);
    fill_save_list();
    if (saves_.slots.empty()) enter(behind_saves_);
}

void FrontEnd::choose_save(int row) {
    row = std::max(0, std::min(row, static_cast<int>(saves_.slots.size()) - 1));
    if (row == saves_.row) return;
    saves_.row = row;
    sound(rollover_);
}

void FrontEnd::saves_key(int code) {
    const bool remove = code == re::kVkDelete || code == re::kVkBack;  // a Mac keyboard has only the second
    if (saves_.asks) {
        saves_.asks = false;  // any other key keeps the save
        if (remove || code == re::kVkReturn) delete_chosen();
        return;
    }
    if (code == re::kVkEscape) enter(behind_saves_);
    if (code == re::kVkUp) choose_save(saves_.row - 1);
    if (code == re::kVkDown) choose_save(saves_.row + 1);
    if (code == re::kVkPrior) choose_save(saves_.row - kRows);
    if (code == re::kVkNext) choose_save(saves_.row + kRows);
    if (code == re::kVkReturn) request_leave(Leave::Load);
    if (remove && !saves_.slots.at(static_cast<size_t>(saves_.row)).autosave) saves_.asks = true;
}

std::vector<SaveButton> FrontEnd::save_buttons() const {
    using Kind = SaveButton::Kind;
    std::vector<SaveButton> buttons;
    const int count = static_cast<int>(saves_.slots.size());
    const int first = saves_.row / kRows * kRows;
    for (int row = first; row < std::min(count, first + kRows); ++row) {
        const float top = kListTop + kRowStep * static_cast<float>(row - first);
        buttons.push_back({Kind::Row, row, kColumns[0].left, top, kColumns[4].right, top + kRowHigh});
    }
    constexpr float kTop = 0.87f, kBottom = 0.935f;
    buttons.push_back({Kind::Back, 0, 0.05f, kTop, 0.25f, kBottom});
    if (count > kRows) {
        buttons.push_back({Kind::Previous, 0, 0.53f, kTop, 0.73f, kBottom});
        buttons.push_back({Kind::Next, 0, 0.75f, kTop, 0.95f, kBottom});
    }
    return buttons;
}

const SaveButton* FrontEnd::save_button_at(int x, int y, const std::vector<SaveButton>& buttons) const {
    const float fx = static_cast<float>(x) / static_cast<float>(width_);
    const float fy = static_cast<float>(y) / static_cast<float>(height_);
    for (const SaveButton& button : buttons)
        if (fx >= button.left && fx < button.right && fy >= button.top && fy < button.bottom) return &button;
    return nullptr;
}

void FrontEnd::saves_move(int x, int y) {
    const std::vector<SaveButton> buttons = save_buttons();
    const SaveButton* at = save_button_at(x, y, buttons);
    if (!saves_.asks && at && at->kind == SaveButton::Kind::Row) choose_save(at->row);
}

// A click beside the keys never deletes: while it asks, it only takes the question back.
void FrontEnd::saves_click(int x, int y) {
    if (saves_.asks) {
        saves_.asks = false;
        return;
    }
    const std::vector<SaveButton> buttons = save_buttons();
    const SaveButton* at = save_button_at(x, y, buttons);
    if (!at) return;
    switch (at->kind) {
        case SaveButton::Kind::Row:
            choose_save(at->row);
            request_leave(Leave::Load);
            break;
        case SaveButton::Kind::Back:
            enter(behind_saves_);
            break;
        case SaveButton::Kind::Previous:
            choose_save(saves_.row - kRows);
            break;
        case SaveButton::Kind::Next:
            choose_save(saves_.row + kRows);
            break;
    }
}

// Boxes and colours as the items of the main menu have them.
void FrontEnd::draw_saves(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.032f * h);
    write_cell(painter, {0.05f, 0.95f, 0.06f}, items_[kLoadItem].label, {static_cast<int>(0.06f * h), 0xFFFFFFFFu});
    // a box behind the heads: the planet is bright there
    painter.fill(
        {kColumns[0].left * w, (kListTop - kRowStep) * h, (kColumns[4].right - kColumns[0].left) * w, kRowHigh * h},
        0xC0101828u);
    for (const Column& column : kColumns)
        write_cell(painter, {column.left, column.right, kListTop - kRowStep}, german_ ? column.german : column.english,
                   {static_cast<int>(0.028f * h), 0xFF8890A0u});

    for (const SaveButton& button : save_buttons()) {
        const bool row = button.kind == SaveButton::Kind::Row;
        painter.fill(
            {button.left * w, button.top * h, (button.right - button.left) * w, (button.bottom - button.top) * h},
            row && button.row == saves_.row ? 0xC0204878u : 0x80101828u);
        if (row)
            draw_row(painter, saves_, button, german_);
        else
            write_cell(painter, {button.left, button.right, button.top}, button_label(button.kind, german_),
                       {size, 0xFF90B8E0u});
    }

    const bool own = !saves_.slots.empty() && !saves_.slots[static_cast<size_t>(saves_.row)].autosave;
    write_cell(painter, {0.05f, 0.95f, 0.79f}, hint_text(own, saves_.asks, german_),
               {size, saves_.asks ? kGold : 0xFF90B8E0u});
}

}  // namespace fl
