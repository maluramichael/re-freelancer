#include "game/front_end.h"

#include <algorithm>
#include <cstdio>

#include "assets/ini.h"
#include "assets/texture.h"
#include "core/files.h"
#include "core/text.h"
#include "data/universe.h"
#include "re/menu_standard.h"
#include "re/vk.h"
#include "render/system_scene.h"

namespace fl {
namespace {

// The labels of the original main menu, by their numbers in resources.dll.
constexpr std::uint32_t kNewGame = 1268, kLoadGame = 1269, kMultiplayer = 1270, kOptions = 1272, kExit = 1273;
// The tabs of the options menu of the original.
constexpr std::uint32_t kGeneral = 1901, kAudio = 1905, kVideo = 1906;

// Assumption: which piece the original plays in its menu is not known to us (docs/formate.md).
constexpr char kMenuMusic[] = "audio/music/music_awe_and_wonderment.wav";
constexpr char kRollover[] = "audio/sounds/ui/ui_rollover.wav";
constexpr char kConfirm[] = "audio/sounds/ui/ui_select_confirm.wav";

constexpr float kFilmAspect = 4.0f / 3.0f;
constexpr float kOptionsHeight = 360.0f;  // virtual pixels of the options menu

constexpr const char* kRenderers[] = {"auto", "gdi"};

std::shared_ptr<const Clip> load_sound(const Install& install, const char* name) {
    const std::string path = resolve(install.data_dir, name);
    if (path.empty()) {
        tell(install.log, std::string("left out: ") + name);
        return nullptr;
    }
    try {
        const Bytes bytes = read_file(path);
        return std::make_shared<const Clip>(decode_wave({bytes.data(), bytes.size()}));
    } catch (const std::exception& error) {
        std::printf("%s: %s\n", name, error.what());
        tell(install.log, std::string("left out: ") + name + " (" + error.what() + ")");
        return nullptr;
    }
}

// The films the original shows at its start: [Startup] movie_file in EXE/Freelancer.ini.
std::vector<std::string> startup_films(const Install& install) {
    std::vector<std::string> films;
    const std::string ini = resolve(install.root, "EXE/Freelancer.ini");
    for (const IniSection& section : parse_ini(read_file(ini))) {
        if (!same_name(section.name, "Startup")) continue;
        for (const IniEntry& entry : section.entries) {
            if (!same_name(entry.name, "movie_file") || entry.values.empty()) continue;
            const std::string path = resolve(install.data_dir, entry.values.front().text);
            if (path.empty())
                tell(install.log, "left out: " + entry.values.front().text);
            else
                films.push_back(path);
        }
    }
    return films;
}

// Tab by tab: the menu shows the tabs in the order their first row comes.
std::vector<re::menu::Entry> option_entries() {
    using re::menu::Kind;
    using re::menu::kTabPicture;
    std::vector<re::menu::Entry> entries = {re::menu::skip_intro_entry("game")};
    // Of anvil's window rows only the first: this game has no integer scale and no borders.
    constexpr bool kExclusiveFullscreen = false;  // only windowed and borderless
    re::menu::Entry window = re::menu::window_entries("display", kExclusiveFullscreen).front();
    window.def = 0;  // windowed, as read_settings has it
    entries.push_back(window);
    entries.insert(entries.end(),
                   {{"width", kTabPicture, Kind::Number, "display", "width", 1280, 640, 7680, 160},
                    {"height", kTabPicture, Kind::Number, "display", "height", 720, 360, 4320, 90},
                    {"renderer", kTabPicture, Kind::Choice, "display", "renderer", 0, 0, 1, 1, kRenderers},
                    {"half_resolution", kTabPicture, Kind::Toggle, "display", "half_resolution", 0}});
    for (const re::menu::Entry& entry : re::perf::menu_entries(kTabPicture, "display")) entries.push_back(entry);
    std::vector<re::menu::Entry> volumes = re::menu::volume_entries("audio", {"music", "sfx"});
    volumes.front().def = 70;  // music starts quieter than the sounds
    entries.insert(entries.end(), volumes.begin(), volumes.end());
    return entries;
}

// The keys of flight and fight keep tabs of their own: with all of them under Controls the menu, which cannot
// scroll, would not fit the picture. Then Controls: the other keys, the mouse and the way back to the defaults.
std::vector<re::menu::Entry> key_entries() {
    using re::menu::Kind;
    std::vector<re::menu::Entry> entries;
    const KeyBindings defaults;
    const std::vector<KeyRow>& rows = key_rows();
    entries.reserve(rows.size() + 2);
    for (size_t i = 0; i < rows.size(); ++i) {
        const char* tab = std::string_view(rows[i].tab) == "keys_other" ? re::menu::kTabControls : rows[i].tab;
        entries.push_back({rows[i].id, tab, Kind::Key, "controls", rows[i].id, defaults.key(i)});
    }
    entries.push_back(
        {"mouse_sensitivity", re::menu::kTabControls, Kind::Number, "controls", "mouse_sensitivity", 50, 10, 100, 10});
    entries.push_back({"reset_keys", re::menu::kTabControls, Kind::Action});
    return entries;
}

std::string option_label(std::string_view id, bool german) {
    static constexpr struct {
        const char* id;
        const char* english;
        const char* german;
    } kLabels[] = {{"window", "Window", "Fenster"},
                   {"width", "Window width", "Fensterbreite"},
                   {"height", "Window height", "Fensterhöhe"},
                   {"renderer", "Renderer", "Darstellung"},
                   {"half_resolution", "Software: half resolution", "Software: halbe Auflösung"},
                   {"music_volume", "Music", "Musik"},
                   {"sfx_volume", "Sounds", "Geräusche"},
                   {"skip_intro", "Skip intro films", "Vorspann überspringen"},
                   {"performance_display", "Performance display", "Leistungsanzeige"},
                   {"performance_corner", "Corner of the display", "Ecke der Anzeige"},
                   {"small", "small", "klein"},
                   {"detailed", "detailed", "ausführlich"},
                   {"top_left", "top left", "oben links"},
                   {"top_right", "top right", "oben rechts"},
                   {"bottom_left", "bottom left", "unten links"},
                   {"bottom_right", "bottom right", "unten rechts"},
                   {"mouse_sensitivity", "Mouse sensitivity", "Mausempfindlichkeit"},
                   {"reset_keys", "Back to the default keys", "Zurück zu den Standardtasten"},
                   {"keys_flight", "Flight", "Flug"},
                   {"keys_combat", "Combat", "Kampf"},
                   {re::menu::kTabControls, "Controls", "Steuerung"},
                   {re::menu::kTabSaves, "Saves", "Spielstände"},
                   {"load_game", "Load game", "Spiel laden"},
                   {re::menu::kTabCheats, "Cheats", "Cheats"},
                   {"tp_kit", "Ship and money", "Schiff und Geld"},
                   {"kit_carried", "as carried", "wie jetzt"},
                   {"kit_fresh", "as in a new game", "wie im neuen Spiel"},
                   {"kit_all", "everything", "alles"},
                   {"tp_mission", "Mission", "Mission"},
                   {"tp_go_mission", "Start this mission", "Diese Mission starten"},
                   {"tp_system", "Star system", "Sternsystem"},
                   {"tp_place", "Place", "Ort"},
                   {"tp_go_place", "Go there", "Dorthin springen"},
                   {"windowed", "Windowed", "Fenster"},
                   {"borderless", "Borderless", "Randlos"},
                   {"on", "on", "an"},
                   {"off", "off", "aus"}};
    for (const auto& label : kLabels)
        if (id == label.id) return german ? label.german : label.english;
    for (const KeyRow& row : key_rows())
        if (id == row.id) return german ? row.german : row.english;
    return std::string(id);
}

}  // namespace

std::vector<re::menu::Entry> option_rows() {
    std::vector<re::menu::Entry> entries = option_entries();
    for (const re::menu::Entry& entry : key_entries()) entries.push_back(entry);
    for (const char* id : {"save_game", "load_game"})
        entries.push_back({id, re::menu::kTabSaves, re::menu::Kind::Action});
    return entries;
}

FrontEnd::FrontEnd(const Install& install, IniFile& ini, Mixer& mixer, TextSource texts)
    : install_(install),
      names_(load_texts(install)),
      ini_(ini),
      settings_(read_settings(ini)),
      keys_(read_bindings(ini)),
      mixer_(mixer),
      texts_(std::move(texts)) {
    build_menu();
    load_assets(install);
    start_film();
}

// Entries and option rows, with the labels of the game.
void FrontEnd::build_menu() {
    const auto name = [&](std::uint32_t id, const char* fallback) {
        const std::string text = names_.name(id);
        return text.empty() ? std::string(fallback) : text;
    };
    // ponytail: our own option rows know German and English; the data tells which one.
    german_ = names_.name(kNewGame) == "NEUES SPIEL";

    items_ = {{Screen::Space, name(kNewGame, "NEW GAME"), true},
              {Screen::Menu, name(kLoadGame, "LOAD GAME"), false},  // once there is a save
              {Screen::Menu, name(kMultiplayer, "MULTIPLAYER"), false},
              {Screen::Options, name(kOptions, "OPTIONS"), true},
              {Screen::Quit, name(kExit, "EXIT"), true}};
    for (size_t i = 0; i < items_.size(); ++i) {
        MenuItem& item = items_[i];
        item.left = 0.66f;
        item.right = 0.96f;
        item.top = 0.50f + 0.085f * static_cast<float>(i);
        item.bottom = item.top + 0.07f;
    }

    tabs_ = {name(kGeneral, "GENERAL"), name(kVideo, "VIDEO"), name(kAudio, "AUDIO")};
    build_options();
}

void FrontEnd::build_options() {
    const bool german = german_;
    re::menu::Hooks hooks;
    hooks.label = [this, german](std::string_view id) {
        if (id == "save_game") return save_row_label();
        if (id == re::menu::kTabGame) return tabs_[0];
        if (id == re::menu::kTabPicture) return tabs_[1];
        if (id == re::menu::kTabSound) return tabs_[2];
        const auto found = teleport_labels_.find(std::string(id));
        return found != teleport_labels_.end() ? found->second : option_label(id, german);
    };
    hooks.changed = [this](const char* id, int value) {
        if (!teleporter_changed(id, value)) key_changed(id, value);
    };
    hooks.act = [this](const char* id) {
        if (std::string_view(id) == "reset_keys")
            reset_keys();
        else
            menu_action_ = id;  // a jump or a load closes the menu: once it is done with the key
    };
    // The hint takes a line on every tab: only where the teleporter is.
    if (settings_.cheats)
        hooks.hint = [german](std::string_view id) -> std::string {
            if (id.substr(0, 3) != "tp_") return {};
            return german ? "Nach einem Sprung wird nicht gespeichert." : "Nothing is saved after a jump.";
        };
    hooks.key_name = [](int key) { return key_name(key); };
    hooks.key_code = [](std::string_view name) { return key_from_name(std::string(name)); };
    std::vector<re::menu::Entry> entries = option_rows();
    if (settings_.cheats) teleporter_entries(entries);
    options_ = std::make_unique<re::menu::Menu>(std::move(entries), std::move(hooks));
    options_->set_exclusive_keys(false);  // key_changed swaps bindings and needs the previous owner intact.
}

// What may be missing comes first: the log then names it even when a needed file ends the start.
void FrontEnd::load_assets(const Install& install) {
    constexpr char kLogo[] = "interface/intro/images/front_freelancerlogo.tga";
    const std::string logo = resolve(install.data_dir, kLogo);
    if (logo.empty()) {
        tell(install.log, std::string("left out: ") + kLogo);
    } else {
        const Bytes bytes = read_file(logo);
        logo_ = decode_texture({bytes.data(), bytes.size()});
    }
    music_ = load_sound(install, kMenuMusic);
    rollover_ = load_sound(install, kRollover);
    confirm_ = load_sound(install, kConfirm);
    if (!settings_.skip_intro) films_ = startup_films(install);
    scenery_ = load_scenery(install, load_system(install, "Li01"));
    focus_ = focus_body(scenery_, "");
}

void FrontEnd::sound(const std::shared_ptr<const Clip>& clip) {
    mixer_.play(clip, static_cast<float>(settings_.sound_volume) / 100.0f, false);
}

// The next film that can be played; without one the menu.
void FrontEnd::start_film() {
    while (!films_.empty()) {
        std::string why;
        movie_ = Movie::open(films_.front(), why);
        films_.erase(films_.begin());
        if (!movie_) {
            std::printf("film skipped: %s\n", why.c_str());
            tell(install_.log, "film skipped: " + why);
            continue;
        }
        screen_ = Screen::Film;
        film_time_ = 0;
        film_sound_ = 0;
        film_picture_ = {0, 0, {}, film_picture_.revision};
        if (movie_->sound_rate())
            film_voice_ = mixer_.open_stream(movie_->sound_rate(), movie_->sound_channels(),
                                             static_cast<float>(settings_.sound_volume) / 100.0f);
        return;
    }
    enter(Screen::Menu);
}

void FrontEnd::end_film() {
    movie_.reset();
    // For logs and the start test: whether the film could be heard.
    std::printf("film sound: %.2f s handed over, %.2f s mixed\n", film_sound_, mixer_.played(film_voice_));
    std::fflush(stdout);
    mixer_.stop(film_voice_);
    start_film();
}

void FrontEnd::play_films() {
    if (screen_ == Screen::Film) return;
    mixer_.stop(music_voice_);  // of the menu
    films_ = startup_films(install_);
    start_film();
}

void FrontEnd::skip_films() {
    films_.clear();
    if (screen_ == Screen::Film) end_film();
}

void FrontEnd::enter(Screen screen) {
    // The world stands still on every other screen, and so do its sounds: scene voices, radio lines, shots.
    if (screen_ == Screen::Space && screen != Screen::Space) mixer_.hold();
    if (screen == Screen::Space) mixer_.resume();
    screen_ = screen;
    if (screen == Screen::Menu || screen == Screen::Pause || screen == Screen::Confirm) selected_ = 0;
    if (screen == Screen::Pause) refresh_pause();
    const bool menu = screen == Screen::Menu || screen == Screen::Options || screen == Screen::Saves;
    if (menu && !mixer_.playing(music_voice_))
        music_voice_ = mixer_.play(music_, static_cast<float>(settings_.music_volume) / 100.0f, true);
    if (screen == Screen::Space || screen == Screen::Pause || screen == Screen::Confirm) mixer_.stop(music_voice_);
}

void FrontEnd::select(int item) {
    if (item < 0 || item >= static_cast<int>(items().size()) || item == selected_ || !items()[item].enabled) return;
    selected_ = item;
    sound(rollover_);
}

void FrontEnd::activate() {
    const MenuItem& item = items()[static_cast<size_t>(selected_)];
    if (!item.enabled) return;
    sound(confirm_);
    if (screen_ == Screen::Confirm) {
        const bool discard = selected_ != 0;
        if (!discard || pending_leave_ == Leave::Load) enter(behind_confirmation_);
        if (discard) perform_leave(pending_leave_);
    } else if (screen_ == Screen::Pause)
        activate_pause();
    else if (item.leads_to == Screen::Options)
        open_options();
    else if (selected_ == kLoadItem)
        load_game();
    else if (item.leads_to == Screen::Space)
        request_leave(Leave::NewGame);
    else if (item.leads_to == Screen::Quit)
        request_leave(Leave::Quit);
}

void FrontEnd::use_volumes(Voyage& voyage) const {
    voyage.set_volume(static_cast<float>(settings_.sound_volume) / 100.0f,
                      static_cast<float>(settings_.music_volume) / 100.0f);
}

// A new game begins where the story does.
void FrontEnd::new_game() {
    auto voyage = std::make_unique<Voyage>(install_, names_, german_);
    try {
        voyage->begin_mission("M01a", &mixer_);
    } catch (const std::exception& error) {
        std::printf("no story: %s\n", error.what());
        fly({});
        return;
    }
    start(std::move(voyage));
}

void FrontEnd::fly(const FlightStart& start) {
    if (!start.from_mission.empty()) {
        take_over(start.from_mission, start.time_factor);
        return;
    }
    auto voyage = std::make_unique<Voyage>(install_, names_, german_);
    if (!start.mission.empty()) {
        voyage->begin_mission(start.mission, nullptr);
        this->start(std::move(voyage));
        voyage_->set_controls(KeyBindings(), Settings().mouse_sensitivity);
        return;
    }
    voyage->launch(start.place.empty() ? "Li01_01_Base" : start.place);
    if (start.place.empty()) voyage->land("Li01_01_Base");
    if (!start.autopilot.empty()) voyage->fly_to(start.autopilot);
    voyage->set_time_factor(start.time_factor);
    this->start(std::move(voyage));
}

void FrontEnd::start(std::unique_ptr<Voyage> voyage, bool keeps) {
    keeps_ = keeps;
    saved_file_.clear();
    saved_progress_.clear();
    preserve_autosave_ = true;
    if (keeps) voyage->on_save([this](const PlayerState& player) { autosave(player); });
    // The pictures of an earlier flight are gone. generation() adds the count of its voyage: that one goes in too, or
    // a new voyage could end on the same number and the renderer would keep the textures of the old one.
    if (voyage_) generation_ += voyage_->generation();
    ++generation_;
    voyage_ = std::move(voyage);
    mixer_.drop_held();  // what was left of the flight before
    voyage_->show_films(true);
    voyage_->populate(traffic_allowed_);
    voyage_->hear_with(&mixer_);
    use_volumes(*voyage_);
    use_controls();
    flight_sound_ = std::make_unique<FlightSound>(install_, mixer_);
    skip_films();
    enter(Screen::Space);
}

void FrontEnd::release(int code) {
    if (code == re::kVkShift) modifiers_ &= ~kKeyShift;
    if (code == re::kVkControl) modifiers_ &= ~kKeyControl;
    if (voyage_) voyage_->release(code);
}

void FrontEnd::button_up() {
    if (voyage_) voyage_->button(false);
}

void FrontEnd::blur() {
    modifiers_ = 0;
    if (voyage_) voyage_->release_all();
}

void FrontEnd::open_options() {
    if (!menu_allowed_) return;
    behind_options_ = screen_;
    if (settings_.cheats) {
        teleporter_to_here();
        build_options();
    }
    show_options();
    enter(Screen::Options);
}

void FrontEnd::show_options() {
    options_->set_developer(settings_.cheats);
    options_->load({[this](const char* s, const char* k) -> std::optional<std::string> {
                        std::string value = setting_text(ini_, s, k);
                        if (value.empty()) return std::nullopt;
                        return value;
                    },
                    {}});
    hand_save_ = HandSave::None;
    options_->open(true);
    enable_save_rows();
}

void FrontEnd::options_changed() {
    options_->save({{}, [this](const char* s, const char* k, const std::string& value) { ini_.write(s, k, value); }});
    settings_ = read_settings(ini_);
    keys_ = read_bindings(ini_);
    use_controls();
    changed_ = true;
    mixer_.set_volume(music_voice_, static_cast<float>(settings_.music_volume) / 100.0f);
    if (voyage_) use_volumes(*voyage_);
    sound(rollover_);
}

void FrontEnd::use_controls() {
    if (voyage_) voyage_->set_controls(keys_, settings_.mouse_sensitivity);
}

// A key set on the settings screen goes to the action; one that another action had gives it its old key.
// ponytail: no question, the two swap.
void FrontEnd::key_changed(const char* id, int key) {
    const std::vector<KeyRow>& rows = key_rows();
    const auto row = std::find_if(rows.begin(), rows.end(), [id](const KeyRow& r) { return std::string(r.id) == id; });
    if (row != rows.end() && key) {
        const size_t at = static_cast<size_t>(row - rows.begin());
        for (size_t i = 0; i < rows.size(); ++i)
            if (i != at && keys_.key(i) == key && rows[i].action != row->action)
                options_->set(rows[i].id, keys_.key(at));
    }
    options_changed();
}

void FrontEnd::reset_keys() {
    const KeyBindings defaults;
    for (size_t i = 0; i < key_rows().size(); ++i) options_->set(key_rows()[i].id, defaults.key(i));
    options_changed();
}

bool FrontEnd::capture_key(int code) {
    if (!options_->capturing()) return false;
    if (code == re::kVkShift || code == re::kVkControl) return true;  // it goes with the key that follows
    if (code == re::kVkEscape)
        options_->nav(re::menu::Nav::Back);
    else
        options_->capture(code == re::kVkDelete ? 0 : (code | modifiers_));
    return true;
}

void FrontEnd::menu_key(int code) {
    if (screen_ == Screen::Menu && code == re::kVkEscape && voyage_) {
        enter(Screen::Space);
        return;
    }
    const int step = code == re::kVkUp ? -1 : code == re::kVkDown ? 1 : 0;
    if (step) {
        const int count = static_cast<int>(items().size());
        for (int i = 1; i < count; ++i) {
            const int next = (selected_ + step * i + count * count) % count;
            if (!items()[next].enabled) continue;
            select(next);
            break;
        }
    }
    if (code == re::kVkReturn) activate();
}

void FrontEnd::options_key(int code) {
    using re::menu::Nav;
    if (capture_key(code)) return;
    static constexpr struct {
        int code;
        Nav nav;
    } kKeys[] = {{re::kVkUp, Nav::Up},         {re::kVkDown, Nav::Down},       {re::kVkLeft, Nav::Left},
                 {re::kVkRight, Nav::Right},   {re::kVkReturn, Nav::Activate}, {re::kVkEscape, Nav::Back},
                 {re::kVkPrior, Nav::PrevTab}, {re::kVkNext, Nav::NextTab},    {re::kVkTab, Nav::NextTab}};
    if (code == re::kVkBack) options_->backspace();
    if (code >= '0' && code <= '9') options_->type(static_cast<char>(code));
    for (const auto& key : kKeys)
        if (key.code == code) options_->nav(key.nav);
    if (keys_.matches(KeyAction::Menu, code, modifiers_)) options_->close();
    settle_menu();
    if (screen_ == Screen::Options && !options_->is_open()) enter(behind_options_);
}

// Ctrl+F11: off, small, detailed. An open settings screen shows the new level.
void FrontEnd::next_performance_level() {
    const int next = (static_cast<int>(settings_.performance_display) + 1) % 3;
    settings_.performance_display = static_cast<re::perf::Level>(next);
    ini_.write("display", re::perf::kLevelKey, re::perf::kLevelNames[next]);
    if (screen_ == Screen::Options) options_->set(re::perf::kLevelKey, next);
    changed_ = true;
}

void FrontEnd::key(int code) {
    if (code == re::kVkShift) modifiers_ |= kKeyShift;
    if (code == re::kVkControl) modifiers_ |= kKeyControl;
    if (code == re::perf::kKey && (modifiers_ & kKeyControl)) {
        next_performance_level();  // the game does not see this press
        return;
    }
    screen_key(code, keys_.matches(KeyAction::Menu, code, modifiers_));
}

void FrontEnd::screen_key(int code, bool menu) {
    switch (screen_) {
        case Screen::Film:
            if (code == re::kVkEscape || code == re::kVkReturn || code == re::kVkSpace) end_film();
            break;
        case Screen::Menu:
        case Screen::Saves:
            if (menu)
                open_options();
            else if (screen_ == Screen::Saves)
                saves_key(code);
            else
                menu_key(code);
            break;
        case Screen::Options:
            options_key(code);
            break;
        case Screen::Pause:
        case Screen::Confirm:
            pause_key(code, menu);
            break;
        case Screen::Space:
            space_key(code, menu);
            break;
        case Screen::Credits:
            end_credits();
            break;
        case Screen::Quit:
            break;
    }
}

int FrontEnd::item_at(int x, int y) const {
    const float fx = static_cast<float>(x) / static_cast<float>(width_);
    const float fy = static_cast<float>(y) / static_cast<float>(height_);
    const auto& rows = items();
    for (size_t i = 0; i < rows.size(); ++i)
        if (fx >= rows[i].left && fx < rows[i].right && fy >= rows[i].top && fy < rows[i].bottom)
            return static_cast<int>(i);
    return -1;
}

void FrontEnd::move(int x, int y) {
    if (screen_ == Screen::Space) {
        const float half = static_cast<float>(height_) / 2;
        voyage_->point((static_cast<float>(x) - static_cast<float>(width_) / 2) / half,
                       static_cast<float>(y) / half - 1);
        voyage_->hover({static_cast<float>(x) / static_cast<float>(width_), static_cast<float>(y) / half / 2});
    }
    if (screen_ == Screen::Menu || screen_ == Screen::Pause || screen_ == Screen::Confirm) select(item_at(x, y));
    if (screen_ == Screen::Saves) saves_move(x, y);
    if (screen_ != Screen::Options || !canvas_.text_width) return;
    const float scale = static_cast<float>(height_) / kOptionsHeight;
    const re::menu::Style style{{0, 0, static_cast<int>(static_cast<float>(width_) / scale), 360}, 420, 20, 12, 0};
    const re::menu::Hit hit =
        re::menu::hit(options_->layout(canvas_, style), static_cast<int>(static_cast<float>(x) / scale),
                      static_cast<int>(static_cast<float>(y) / scale));
    if (hit.area == re::menu::Hit::Area::Row) options_->select(options_->tab(), hit.index);
}

void FrontEnd::click(int x, int y) {
    if (screen_ == Screen::Film)
        end_film();
    else if (screen_ == Screen::Credits)
        end_credits();
    else if (screen_ == Screen::Space) {
        move(x, y);
        const Point share{static_cast<float>(x) / static_cast<float>(width_),
                          static_cast<float>(y) / static_cast<float>(height_)};
        if (!voyage_->docked().empty() || voyage_->window_open())
            voyage_->pick(share);
        else if (!voyage_->click_hud(share))
            voyage_->button(true);
    } else if (screen_ == Screen::Menu || screen_ == Screen::Pause || screen_ == Screen::Confirm) {
        const int item = item_at(x, y);
        if (item >= 0 && items()[item].enabled) {
            select(item);
            activate();
        }
    } else if (screen_ == Screen::Options && canvas_.text_width) {
        click_options(x, y);
    } else if (screen_ == Screen::Saves) {
        saves_click(x, y);
    }
}

void FrontEnd::click_options(int x, int y) {
    const float scale = static_cast<float>(height_) / kOptionsHeight;
    const re::menu::Style style{{0, 0, static_cast<int>(static_cast<float>(width_) / scale), 360}, 420, 20, 12, 0};
    const re::menu::Layout layout = options_->layout(canvas_, style);
    const int vx = static_cast<int>(static_cast<float>(x) / scale);
    const re::menu::Hit hit = re::menu::hit(layout, vx, static_cast<int>(static_cast<float>(y) / scale));
    if (hit.area == re::menu::Hit::Area::Tab) options_->select(hit.index, 0);
    if (hit.area == re::menu::Hit::Area::Row && options_->select(options_->tab(), hit.index)) {
        // A key row waits for the key; else the left half of the row is down, the right half up.
        const re::menu::Kind kind = options_->rows()[static_cast<size_t>(hit.index)]->kind;
        if (kind == re::menu::Kind::Key || kind == re::menu::Kind::Action)
            options_->nav(re::menu::Nav::Activate);
        else
            options_->nav(vx < layout.window.x + layout.window.w / 2 ? re::menu::Nav::Left : re::menu::Nav::Right);
    }
    if (hit.area == re::menu::Hit::Area::Outside) options_->close();
    settle_menu();
    if (screen_ == Screen::Options && !options_->is_open()) enter(behind_options_);
}

void FrontEnd::draw_menu(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    if (logo_.width > 0) {
        const float wide = 0.55f * w;
        const float high = wide * static_cast<float>(logo_.height) / static_cast<float>(logo_.width);
        painter.picture({0.04f * w, 0.05f * h, wide, high}, logo_);
    }
    const int size = static_cast<int>(0.05f * h);
    for (size_t i = 0; i < items_.size(); ++i) {
        const MenuItem& item = items_[i];
        const bool chosen = static_cast<int>(i) == selected_;
        painter.fill({item.left * w, item.top * h, (item.right - item.left) * w, (item.bottom - item.top) * h},
                     chosen ? 0xC0204878u : 0x80101828u);
        const std::uint32_t color = !item.enabled ? 0xFF606878u : chosen ? 0xFFFFFFFFu : 0xFF90B8E0u;
        const float x = (item.left + item.right) * 0.5f * w - painter.text_width(item.label, size) * 0.5f;
        const float y = item.top * h + ((item.bottom - item.top) * h - static_cast<float>(size)) * 0.5f;
        painter.text({x, y}, item.label, size, color);
    }
    painter.text({0.01f * w, 0.965f * h}, "re-freelancer", static_cast<int>(0.028f * h), 0xFF707880u);
}

void FrontEnd::draw_options(Painter& painter) {
    const float scale = static_cast<float>(painter.height()) / kOptionsHeight;
    const int size = static_cast<int>(16 * scale);
    canvas_.char_h = 16;
    canvas_.text_width = [this, scale, size](const std::string& text) {
        return static_cast<int>(static_cast<float>(texts_.get(text, size).width) / scale);
    };
    canvas_.fill = [&painter, scale](int x, int y, int w, int h, std::uint32_t argb) {
        painter.fill({static_cast<float>(x) * scale, static_cast<float>(y) * scale, static_cast<float>(w) * scale,
                      static_cast<float>(h) * scale},
                     argb);
    };
    canvas_.text = [&painter, scale, size](int x, int y, const std::string& text, std::uint32_t argb) {
        painter.text({x * scale, y * scale}, text, size, argb);
    };
    const re::menu::Style style{
        {0, 0, static_cast<int>(static_cast<float>(painter.width()) / scale), 360}, 420, 20, 12, 0};
    options_->draw(canvas_, style);
    canvas_.fill = {};
    canvas_.text = {};
}

void FrontEnd::roll_credits() {
    credits_ = std::make_unique<Credits>(install_, names_);
    voyage_->release_all();
    enter(Screen::Credits);
    mixer_.stop(music_voice_);
    music_voice_ = mixer_.play(credits_->music(), static_cast<float>(settings_.music_volume) / 100.0f, true);
}

void FrontEnd::end_credits() {
    credits_.reset();
    enter(Screen::Space);  // stops the music
}

Scene FrontEnd::flight(double seconds, float aspect) {
    // A picture without time (the story pilot steps the voyage itself) must not move anything: ticks left over from a
    // pause would run at another moment than without a picture.
    if (seconds > 0) voyage_->advance(seconds);
    if (voyage_->take_credits()) roll_credits();
    flight_sound_->update(observe(*voyage_), static_cast<float>(settings_.sound_volume) / 100.0f);
    // The HUD changes its numbers all the time: their pictures must not pile up.
    if (texts_.size() > 600) {
        texts_.clear();
        ++generation_;
    }
    Scene scene = voyage_->show(aspect);
    Painter painter(scene, texts_, width_, height_);
    voyage_->draw_hud(painter);
    return scene;
}

void FrontEnd::advance_film(double seconds) {
    film_time_ += seconds;
    std::vector<std::int16_t> samples;
    const bool more = movie_->advance(film_time_, film_picture_, samples);
    mixer_.push(film_voice_, samples);
    if (movie_->sound_rate())
        film_sound_ += static_cast<double>(samples.size()) / movie_->sound_channels() / movie_->sound_rate();
    if (!more) end_film();
}

Scene FrontEnd::frame(double seconds, int width, int height) {
    if (height != height_) {
        texts_.clear();  // letters in other sizes
        ++generation_;
    }
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = static_cast<float>(width_) / static_cast<float>(height_);
    time_ += seconds;

    if (screen_ == Screen::Film && movie_) advance_film(seconds);
    if (screen_ == Screen::Space) return flight(seconds, aspect);
    if (screen_ == Screen::Pause || screen_ == Screen::Confirm) {
        Scene scene = voyage_->show(aspect);
        Painter painter(scene, texts_, width_, height_);
        voyage_->draw_hud(painter);
        draw_pause(painter);
        return scene;
    }
    Scene scene;
    Painter painter(scene, texts_, width_, height_);
    if (screen_ == Screen::Film) {
        // Black bars keep the shape of the film.
        const float wide = std::min(1.0f, kFilmAspect / aspect), high = std::min(1.0f, aspect / kFilmAspect);
        if (film_picture_.width > 0)
            scene.overlay.push_back(
                {(1 - wide) / 2, (1 - high) / 2, (1 + wide) / 2, (1 + high) / 2, &film_picture_, 0xFFFFFFFFu});
        return scene;
    }
    if (screen_ == Screen::Credits) {
        credits_->advance(seconds);
        if (credits_->over()) {
            end_credits();
            return flight(0, aspect);
        }
        scene = show_system(scenery_, focus_, 0, aspect);  // a still picture, as in the original
        credits_->draw(painter);
        return scene;
    }
    scene = show_system(scenery_, focus_, static_cast<float>(time_ * 0.05), aspect);
    if (screen_ == Screen::Menu) draw_menu(painter);
    if (screen_ == Screen::Options) draw_options(painter);
    if (screen_ == Screen::Saves) draw_saves(painter);
    return scene;
}

}  // namespace fl
