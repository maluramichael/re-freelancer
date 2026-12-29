#include "freelancer.h"

#include <map>

#include "config/keys.h"
#include "config/settings.h"
#include "game_check.h"
#include "re/launcher/performance.h"

extern const unsigned char freelancer_title[], freelancer_lettering[], freelancer_spine[], freelancer_icon[];
extern const unsigned int freelancer_title_size, freelancer_lettering_size, freelancer_spine_size, freelancer_icon_size;

namespace fl::launcher {

using namespace re::launcher;
namespace ui = re::launcher::ui;

namespace {

constexpr const char* kIni = "main";  // freelancer.ini, the only one
constexpr int kCheckTimeoutMs = 120000;
constexpr size_t kReportLines = 6;
constexpr bool kDeveloperPage = true;
constexpr bool kWholeMachine = true;  // HKEY_LOCAL_MACHINE, not the user's part of the registry

// The engine and its file functions take paths in the ANSI code page of Windows.
std::string ansi(const std::string& utf8) {
    std::string out;
    return to_ansi(utf8, &out) ? out : utf8;
}

// The row of the second key of an action: "<id>_2" behind "<id>".
const KeyRow* second_row(const std::string& id) {
    for (const KeyRow& row : key_rows())
        if (row.id == id + "_2") return &row;
    return nullptr;
}

const KeyRow* row_of(const std::string& id) {
    for (const KeyRow& row : key_rows())
        if (id == row.id) return &row;
    return nullptr;
}

// The keys of a binding as the engine reads them: a missing or unreadable entry is the default, "none" is no key.
std::string bound_keys(const Control& control, const re::launcher::IniFile& ini) {
    std::string keys;
    for (const IniRef& ref : control.ini) {
        const std::string stored = ini.get(ref.section, ref.key).value_or("");
        int key = stored.empty() ? -1 : key_from_name(stored);
        if (key < 0) key = key_from_name(row_of(ref.key)->fallback);
        if (key & kKeyCode) keys += (keys.empty() ? "" : ",") + fl::key_name(key);
    }
    return keys;
}

// The last lines the check printed: what is missing, what cannot be read and the sum.
std::string last_lines(const std::string& text) {
    std::vector<std::string> lines;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(at, end - at));
        if (!line.empty()) lines.push_back(line);
        at = end + 1;
    }
    std::string out;
    for (size_t i = lines.size() > kReportLines ? lines.size() - kReportLines : 0; i < lines.size(); ++i)
        out += (out.empty() ? "" : "\n") + lines[i];
    return out;
}

constexpr const char* kOneStart = "For one start";

Control& add_text_switch(Model& model, const char* name, const char* label) {
    return model.add("workshop", Kind::Text, name, label).as_switch(name);
}

void add_start_place(Model& model) {
    add_text_switch(model, "-start", "Start at")
        .in_group(kOneStart)
        .with_help("A base or an object, the flight begins there.");
    add_text_switch(model, "-autopilot", "Autopilot to")
        .in_group(kOneStart)
        .with_help("A base the ship flies to by itself.");
    model.add("workshop", Kind::Number, "-timefactor", "Time factor")
        .in_group(kOneStart)
        .with_help("The flight runs that many times faster.")
        .with_range(1, 100000)
        .as_switch("-timefactor");
    add_text_switch(model, "-story", "Story plays itself up to")
        .in_group(kOneStart)
        .with_help("A mission, M01a to M13. A new game, flown by the pilot.");
}

void add_story_video(Model& model) {
    const char* const video = "Video of the story";
    Control& film = model.add("workshop", Kind::Path, "-showcase-record", "Record into");
    film.in_group(video)
        .with_help("The pilot plays the story unseen and it is filmed. Needs ffmpeg in PATH.")
        .as_switch("-showcase-record");
    film.path_kind = PathKind::SaveFile;
    film.filter = "Video|*.mp4";
    model.add("workshop", Kind::Number, "-showcase-speed", "Speed of the video")
        .in_group(video)
        .with_help("Game seconds in a second of video. The whole story takes about 13 hours at 1.")
        .with_range(1, 1000)
        .as_switch("-showcase-speed");
    model.add("workshop", Kind::Check, "-showcase-nomusic", "Without music")
        .in_group(video)
        .as_switch("-showcase-nomusic", Form::Flag);
}

void add_settings_this_time(Model& model) {
    model.add("workshop", Kind::Choice, "-skipintro", "Intro films this time")
        .in_group(kOneStart)
        .with_choices({{"", "As set"}, {"1", "Skip"}, {"0", "Show"}})
        .as_switch("-skipintro");
    model.add("workshop", Kind::Choice, "-renderer", "Renderer this time")
        .in_group(kOneStart)
        .with_choices({{"", "As set"}, {"auto", "Automatic"}, {"gdi", "Software (GDI)"}})
        .as_switch("-renderer");
}

void add_testing(Model& model) {
    model.add("workshop", Kind::Choice, "-mission", "Start in mission")
        .in_group("Testing")
        .with_help("For one start: you play from there, with a ship and money that fit. Nothing is saved.")
        .with_choices({{"", "No, main menu"},
                       {"M01a", "1 Unsettling Developments"},
                       {"M01b", "1 Second part"},
                       {"M02", "2 Hunt Down Ashcroft"},
                       {"M03", "3 Expose the Traitor"},
                       {"M04", "4 Escape from New York"},
                       {"M05", "5 Find Dr. Sinclair"},
                       {"M06", "6 Unsafe at Any Speed"},
                       {"M07", "7 The Search for Kress"},
                       {"M08", "8 Capture Tekagi's Transport"},
                       {"M09", "9 Retrieve the Proteus Tome"},
                       {"M10", "10 Into the Lion's Den"},
                       {"M11", "11 Free President Jacobi"},
                       {"M12", "12 On the Edge of Victory and Defeat"},
                       {"M13", "13 The Trouble with Nomads"}})
        .as_switch("-mission");
    model.add("workshop", Kind::Check, "cheats", "Teleporter for testers")
        .with_default("0")
        .in_group("Testing")
        .with_help("In the game F10 has a tab that jumps to every mission, system and base.")
        .stored(kIni, "testing", "cheats");
}

void add_one_thing(Model& model) {
    const char* const look = "Look at one thing";
    add_text_switch(model, "-system", "Show system").in_group(look).with_help("A star system, Li01 for example.");
    add_text_switch(model, "-at", "Look at object").in_group(look).with_help("An object of that system.");
    add_text_switch(model, "-ship", "Show ship").in_group(look).with_help("The nickname of a ship.");
}

void add_pictures(Model& model) {
    const char* const pictures = "Pictures";
    Control& shot = model.add("workshop", Kind::Path, "-shot", "Write one picture and end");
    shot.in_group(pictures).with_help("The game runs without a window.").as_switch("-shot");
    shot.path_kind = PathKind::SaveFile;
    shot.filter = "Picture|*.bmp";
    model.add("workshop", Kind::Number, "-after", "Seconds before the picture")
        .in_group(pictures)
        .with_help("Without a picture the game ends after that time.")
        .with_range(0, 100000)
        .as_switch("-after");
}

void add_installation_check(Model& model) {
    const char* const install = "Installation";
    Control& check = model.add("workshop", Kind::Button, "check", "Check installation");
    check.in_group(install).with_help("Reads the whole game folder, a few seconds.");
    check.long_running = true;
    model.add("workshop", Kind::Message, "report", "Result")
        .in_group(install)
        .shown_when([](const re::launcher::Model& m) { return !m.value("report").empty(); });
}

}  // namespace

Info info() {
    return {"re-freelancer", "re-freelancer", FREELANCER_VERSION, "FREELANCER", {"freelancer"}, true};
}

ui::Theme theme() {
    ui::Theme t;
    t.dark = ui::rgb(0x0B2A36);
    t.light = ui::rgb(0xE4F6F2);
    t.main = ui::rgb(0x8FE0D0);  // the accent of the icon
    t.on_main = ui::rgb(0x061018);
    t.hot = ui::rgb(0xC4F4EA);
    t.table = ui::rgb(0x061018);
    t.play = ui::rgb(0xC9302C);
    t.on_play = ui::rgb(0xFFFFFF);
    ui::decode_png(freelancer_title, freelancer_title_size, &t.title);
    ui::decode_png(freelancer_lettering, freelancer_lettering_size, &t.lettering);
    ui::decode_png(freelancer_spine, freelancer_spine_size, &t.spine);
    ui::decode_png(freelancer_icon, freelancer_icon_size, &t.icon);
    t.name = "re-freelancer";
    t.folder_hint = "Choose the folder with EXE and DATA of your copy of Freelancer.";
    return t;
}

std::string View::key_name(const ui::KeyInput& input) const {
    if (input.mouse)
        return input.name == "MouseRight" ? "RightMouse" : input.name == "MouseLeft" ? "LeftMouse" : "MiddleMouse";
    // The engine stores the key codes of Windows, so the layout of the keyboard does not matter.
    const int modifiers = (input.shift ? kKeyShift : 0) | (input.ctrl ? kKeyControl : 0);
    return input.code > 0 && input.code <= kKeyCode ? fl::key_name(input.code | modifiers) : std::string();
}

void Launcher::declare() {
    texts.language = "en";  // the labels of this game have no other language yet, a mix of two reads badly
    IniSpec ini{kIni, "freelancer.ini"};
    ini.ansi = true;             // the setup writes the game folder in the code page of the system
    ini.beside_only = true;      // the engine reads no other place
    ini.read_unattended = true;  // the game folder the setup stored
    add_ini(ini);
    model.add("", Kind::Path, "game_dir", "Game folder").stored(kIni, "game", "folder").as_switch("-data");
    add_game_pages();
    add_keys();
    add_workshop();
}

void Launcher::add_game_pages() {
    const Settings defaults;
    const auto slider = [&](const char* page, const char* key, const char* label) -> Control& {
        Control& c = model.add(page, Kind::Slider, key, label);
        c.whole = true;
        return c.with_range(0, 100);
    };
    model.add_page("game", "Game");
    model.add("game", Kind::Check, "skip_intro", "Skip intro films")
        .with_default(defaults.skip_intro ? "1" : "0")
        .stored(kIni, "game", "skip_intro");

    model.add_page("picture", "Picture");
    model.add("picture", Kind::Choice, "window", "Window")
        .with_choices({{"windowed", "Windowed"}, {"borderless", "Borderless"}})
        .with_default("windowed")
        .stored(kIni, "display", "window");
    Control& size = model.add("picture", Kind::Choice, "size", "Window size");
    size.editable = true;
    for (const char* choice : {"1024x768", "1280x720", "1600x900", "1920x1080", "2560x1440", "3840x2160"})
        size.choices.push_back({choice, choice});
    size.with_default(std::to_string(defaults.width) + "x" + std::to_string(defaults.height))
        .stored_size(kIni, "display", "width", "height")
        .with_check([](const re::launcher::Model&, const std::string& value) {
            int width = 0, height = 0;
            return parse_size(value, &width, &height) && width > 0 ? std::string()
                                                                   : "Window size: width x height, as in 1280x720.";
        });
    model.add("picture", Kind::Choice, "renderer", "Renderer")
        .with_choices({{"auto", "Automatic"}, {"gdi", "Software (GDI)"}})
        .with_default("auto")
        .stored(kIni, "display", "renderer");
    model.add("picture", Kind::Check, "half_resolution", "Software renderer: half resolution")
        .with_default(defaults.half_resolution ? "1" : "0")
        .stored(kIni, "display", "half_resolution");
    add_performance_display(model, "picture", kIni, "display");

    model.add_page("sound", "Sound");
    slider("sound", "music", "Music volume").with_default(std::to_string(defaults.music_volume));
    model.find("music")->stored(kIni, "audio", "music");
    slider("sound", "sound", "Effects volume").with_default(std::to_string(defaults.sound_volume));
    model.find("sound")->stored(kIni, "audio", "sound");

    model.add_page("controls", "Controls");
    slider("controls", "mouse_sensitivity", "Mouse sensitivity")
        .with_range(10, 100)
        .with_default(std::to_string(defaults.mouse_sensitivity))
        .in_group("Mouse")
        .stored(kIni, "controls", "mouse_sensitivity");
}

// One row per action with its one or two keys.
void Launcher::add_keys() {
    const std::map<std::string, std::string> groups{
        {"keys_flight", "Flight"}, {"keys_combat", "Combat"}, {"keys_other", "Other"}};
    for (const KeyRow& row : key_rows()) {
        const std::string id = row.id;
        if (id.size() > 2 && id.compare(id.size() - 2, 2, "_2") == 0) continue;
        Control& c = model.add("controls", Kind::Keys, id, row.english);
        c.in_group(groups.at(row.tab));
        c.mouse = c.chords = true;
        c.stored(kIni, "controls", id);
        std::string keys = row.fallback;
        c.max_keys = 1;
        if (const KeyRow* second = second_row(id)) {
            c.stored(kIni, "controls", second->id);
            keys += std::string(",") + second->fallback;
            c.max_keys = 2;
        }
        c.with_default(keys);
    }
}

// For one start only, passed to the game and never stored; the switch for testers alone stays.
void Launcher::add_workshop() {
    model.add_page("workshop", "Workshop", kDeveloperPage);
    add_start_place(model);
    add_story_video(model);
    add_settings_this_time(model);
    add_testing(model);
    add_one_thing(model);
    add_pictures(model);
    add_installation_check(model);
}

std::vector<std::string> Launcher::folder_candidates() {
    return {setup_entry("re-freelancer", "GameDir"),
            // Named in the game's programs; not checked against a registry that the original setup wrote.
            registry_value(kWholeMachine, "SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", "AppPath"),
            join_path(env_value("ProgramFiles"), "Microsoft Games\\Freelancer")};
}

FolderState Launcher::check_folder(const std::string& folder) {
    FolderState base = re::launcher::Launcher::check_folder(folder);
    if (!base.ok) return base;
    const std::string problem = setup::game_folder_problem(ansi(folder));
    return problem.empty() ? base : FolderState{false, Severity::Error, tr(problem)};
}

// Shows what the engine would read: an unreadable value counts as the default, a key has its name of today. What the
// player does not change stays in the file as it is.
std::optional<std::string> Launcher::read_value(const Control& control, const re::launcher::IniFile& ini,
                                                const IniRef& ref) {
    if (ref.key == "folder") return ini.get(ref.section, ref.key);
    if (control.kind == Kind::Keys) return bound_keys(control, ini);
    const Settings s = read_settings(fl::IniFile(ini.text()));
    const char* const level = re::perf::kLevelNames[static_cast<int>(s.performance_display)];
    const char* const corner = re::perf::kCornerNames[static_cast<int>(s.performance_corner)];
    const std::map<std::string, std::string> values{{"window", s.borderless ? "borderless" : "windowed"},
                                                    {"width", std::to_string(s.width)},
                                                    {"height", std::to_string(s.height)},
                                                    {"renderer", s.gdi ? "gdi" : "auto"},
                                                    {"half_resolution", s.half_resolution ? "1" : "0"},
                                                    {re::perf::kLevelKey, level},
                                                    {re::perf::kCornerKey, corner},
                                                    {"music", std::to_string(s.music_volume)},
                                                    {"sound", std::to_string(s.sound_volume)},
                                                    {"skip_intro", s.skip_intro ? "1" : "0"},
                                                    {"cheats", s.cheats ? "1" : "0"},
                                                    {"mouse_sensitivity", std::to_string(s.mouse_sensitivity)}};
    return values.at(ref.key);
}

bool Launcher::write_value(const Control& control, re::launcher::IniFile& ini, const std::string& ini_id) {
    if (control.kind != Kind::Keys) return re::launcher::Launcher::write_value(control, ini, ini_id);
    std::vector<std::string> keys;
    for (size_t at = 0; at < control.value.size();) {
        size_t end = control.value.find(',', at);
        if (end == std::string::npos) end = control.value.size();
        keys.push_back(control.value.substr(at, end - at));
        at = end + 1;
    }
    bool ok = true;
    for (size_t i = 0; i < control.ini.size(); ++i)
        ok = ini.set(control.ini[i].section, control.ini[i].key, i < keys.size() ? keys[i] : "none") && ok;
    return ok;
}

void Launcher::pressed(const std::string& id, Progress& progress) {
    if (id != "check") return;
    progress.report(0, "Reading the game folder");
    Run r;
    r.exe = engine_path();
    r.args = {"-data", folder(), "-check"};
    r.dir = dir();
    r.capture = true;
    r.timeout_ms = kCheckTimeoutMs;
    const RunResult result = run(r);
    if (!result.started)
        report_ = "The game could not be started: " + result.error;
    else
        report_ = (result.exit_code == 0 ? "" : "The check found problems.\n") + last_lines(result.output);
}

void Launcher::finished(const std::string& id) {
    if (id != "check") return;
    model.find("report")->value = report_;
    view().refresh();
}

// Unattended, the launcher does not wait for the game: a script watches the game itself (tools/prove.py), and a story
// that plays itself runs longer than the launcher would wait.
RunResult Launcher::run_engine(const Run& r) {
    Run started = r;
    started.wait = false;
    RunResult result = run(started);
    if (result.started) result.exit_code = 0;  // the launcher takes it for the end of the game
    return result;
}

}  // namespace fl::launcher
