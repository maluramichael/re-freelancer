#include "freelancer.h"

#include <map>

#include "config/keys.h"
#include "config/settings.h"
#include "freelancer_version.h"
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
constexpr bool kWholeMachine = true;  // HKEY_LOCAL_MACHINE, not the user's part of the registry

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

void add_installation_check(Model& model) {
    const char* const install = "Installation";
    Control& check = model.add("game", Kind::Button, "check", "Check installation");
    check.in_group(install).with_help("Reads the whole game folder, a few seconds.");
    check.long_running = true;
    model.add("game", Kind::Message, "report", "Result").in_group(install).shown_when([](const re::launcher::Model& m) {
        return !m.value("report").empty();
    });
}

}  // namespace

Info info() {
    return {"re-freelancer", "re-freelancer", FREELANCER_VERSION, "FREELANCER", {"freelancer"}};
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
    model.add("game", Kind::Check, "cheats", "Cheats")
        .with_default(defaults.cheats ? "1" : "0")
        .with_help("In the game F10 has the tab Cheats: the teleporter to every mission, system and base.")
        .stored(kIni, "testing", "cheats");
    add_installation_check(model);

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

std::vector<std::string> Launcher::folder_candidates() {
    return {setup_entry("re-freelancer", "GameDir"),
            // Named in the game's programs; not checked against a registry that the original setup wrote.
            registry_value(kWholeMachine, "SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", "AppPath"),
            join_path(env_value("ProgramFiles"), "Microsoft Games\\Freelancer")};
}

FolderState Launcher::check_folder(const std::string& folder) {
    FolderState base = re::launcher::Launcher::check_folder(folder);
    if (!base.ok) return base;
    const std::string problem = setup::game_folder_problem(folder);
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
    // The file is in the code page of the system. A folder it cannot name still reaches the game with -data, only the
    // next start of the launcher does not know it.
    std::string stored;
    if (control.id == "game_dir" && !to_ansi(control.value, &stored)) {
        ini.remove("game", "folder");
        return true;
    }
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
