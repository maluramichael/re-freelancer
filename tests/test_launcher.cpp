// The launcher: a control for every entry of freelancer.ini and none for a developer switch (playbook section 11), the
// ini file as the engine reads it, and the keys under the names the engine stores. The model runs without a window, on
// every system.
#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "config/keys.h"
#include "config/settings.h"
#include "core/files.h"
#include "freelancer.h"
#include "re/launcher/standard.h"
#include "re/launcher/system.h"
#include "re/test.h"
#include "re/user_dir.h"

using re::test::check;
using namespace re::launcher;
namespace ui = re::launcher::ui;

namespace {

std::string content(const std::string& path) {
    std::string out;
    read_file(path, &out);
    return out;
}

std::string source(const char* file) {
    std::string path = __FILE__;
    path.erase(path.find_last_of("\\/"));
    return content(path + "/../" + file);
}

// The quoted words that follow `before` in a source file.
std::vector<std::string> quoted_after(const std::string& text, const std::string& before) {
    std::vector<std::string> found;
    for (size_t at = text.find(before); at != std::string::npos; at = text.find(before, at + 1)) {
        const size_t start = at + before.size();
        const size_t end = text.find('"', start);
        if (end != std::string::npos) found.push_back(text.substr(start, end - start));
    }
    return found;
}

std::string listed(const std::vector<std::string>& lines) {
    std::string out;
    for (const std::string& line : lines) out += " " + line;
    return out;
}

// The launcher without a window, in a folder of its own.
struct Rig {
    fl::launcher::View view{fl::launcher::theme()};
    fl::launcher::Launcher launcher{fl::launcher::info(), view};
    std::string dir, ini;

    explicit Rig(const std::string& text = {}, const std::vector<std::string>& more = {}) {
        const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
        dir = join_path(join_path(executable_dir(), "launcher-model"), std::to_string(stamp));
        ini = join_path(dir, "freelancer.ini");
        check(write_file(ini, text), "write the ini");
        std::vector<std::string> args{"-background", "-ini", ini};
        args.insert(args.end(), more.begin(), more.end());
        view.attach(launcher);
        launcher.start(dir, args);
    }
    std::string value(const char* id) const { return launcher.model.value(id); }
    // Presses Enter on the key cap of a control and then the key.
    std::string bind(const char* id, const std::vector<ui::KeyInput>& pressed) {
        launcher.set(id, "");
        view.show("controls", id);
        ui::KeyInput enter;
        enter.key = ui::Key::Enter;
        view.key(enter);
        for (const ui::KeyInput& input : pressed) view.key(input);
        return value(id);
    }
};

ui::KeyInput key(const char* name, int code, bool shift = false) {
    ui::KeyInput input;
    input.name = name;
    input.code = code;
    input.shift = shift;
    return input;
}

// Switches of the game without a control: what a developer or a script needs for one start. Through the launcher they
// go as -set -<switch>=<value>.
const std::vector<std::string> command_line_only{"-start",
                                                 "-autopilot",
                                                 "-timefactor",
                                                 "-story",
                                                 "-mission",
                                                 "-showcase-record",
                                                 "-showcase-speed",
                                                 "-showcase-nomusic",
                                                 "-system",
                                                 "-at",
                                                 "-ship",
                                                 "-shot",
                                                 "-benchmark",
                                                 "-after",
                                                 "-skipintro",
                                                 "-renderer",
                                                 "-help"};

}  // namespace

RE_TEST(launcher_every_switch_has_a_control_or_is_for_the_command_line) {
    std::vector<std::string> switches = quoted_after(source("app/options.cpp"), "Switch{\"");
    check(switches.size() >= 12, "switches found in app/options.cpp");
    Rig rig;
    for (const Control& control : rig.launcher.model.controls())
        check(!control.has_arg || std::count(switches.begin(), switches.end(), control.arg.name),
              "the game knows " + control.arg.name);
    // -check prints a report nobody would see after Play: it is the button that shows it.
    check(rig.launcher.model.find("check") != nullptr, "the check of the installation");
    switches.erase(std::remove(switches.begin(), switches.end(), "-check"), switches.end());
    for (const std::string& name : command_line_only)
        check(std::count(switches.begin(), switches.end(), name) == 1, "listed, but the game does not know " + name);
    std::vector<std::string> uncovered = rig.launcher.model.uncovered_switches(switches);
    for (const std::string& name : command_line_only)
        check(std::count(uncovered.begin(), uncovered.end(), name) == 1, "listed, but it has a control: " + name);
    for (const std::string& name : uncovered)
        check(std::count(command_line_only.begin(), command_line_only.end(), name) == 1,
              "a control for " + name + ", or put it on the list");
}

RE_TEST(launcher_every_setting_has_a_control) {
    std::vector<std::pair<std::string, std::string>> keys{{"game", "folder"}};
    const std::string settings = source("engine/config/settings.cpp");
    for (const std::string section : {"display", "audio", "game", "controls"}) {
        std::vector<std::string> read = quoted_after(settings, "ini.read(\"" + section + "\", \"");
        for (const std::string& name : quoted_after(settings, "setting_text(ini, \"" + section + "\", \""))
            read.push_back(name);
        check(!read.empty(), "keys of [" + section + "]");
        for (const std::string& name : read) keys.emplace_back(section, name);
    }
    // Named by anvil's constants in settings.cpp, so not found by the quoted words.
    keys.emplace_back("display", re::perf::kLevelKey);
    keys.emplace_back("display", re::perf::kCornerKey);
    for (const fl::KeyRow& row : fl::key_rows()) keys.emplace_back("controls", row.id);
    const Rig rig;
    for (const std::string& name : rig.launcher.model.uncovered_keys("main", keys))
        check(false, "a control for " + name);
}

RE_TEST(launcher_keeps_the_ini_of_the_player) {
    const std::string before =
        "[controls]\r\nfire_2 = Key222\r\n; mine\r\nthruster = none\r\nmap = Banana\r\n[display]\r\nwidth = 1600\r\n"
        "height = 900\r\nrenderer = Banana\r\n[mine]\r\nx=1\r\n";
    Rig rig(before);
    check(rig.value("fire") == "MouseRight,'", "both keys under their names of today: " + rig.value("fire"));
    check(rig.value("thruster").empty() && rig.value("map") == "F6", "none, and the default for what is no key");
    check(rig.value("window_size") == "1600x900" && rig.value("renderer") == "auto", "as the engine reads it");
    check(rig.launcher.save() && content(rig.ini) == before, "nothing changed, nothing written");

    rig.launcher.set("music_volume", "30");
    rig.launcher.set("throttle_up", "Q");
    check(rig.launcher.save(), "save");
    const fl::IniFile after = fl::load_ini(rig.ini);
    check(after.read("audio", "music_volume") == "30", "the volume");
    check(after.read("controls", "throttle_up") == "Q" && after.read("controls", "throttle_up_2") == "none",
          "one key of two");
    check(after.read("controls", "fire_2") == "Key222" && after.read("mine", "x") == "1" &&
              content(rig.ini).find("; mine") != std::string::npos,
          "the rest stays: " + content(rig.ini));
}

RE_TEST(launcher_binds_keys_as_the_game_spells_them) {
    Rig rig;
    constexpr bool kShifted = true;
    check(rig.bind("cruise", {key("Shift", 0x10, kShifted), key("W", 'W', kShifted)}) == "Shift+W",
          "Shift waits for its key");
    ui::KeyInput ctrl_v = key("V", 'V');
    ctrl_v.ctrl = true;
    check(rig.bind("cockpit", {ctrl_v}) == "Ctrl+V", "with Ctrl: " + rig.value("cockpit"));
    ui::KeyInput mouse = key("MouseRight", 0);
    mouse.mouse = true;
    check(rig.bind("goto", {mouse}) == "MouseRight", "the mouse: " + rig.value("goto"));
    check(rig.bind("dock", {key("'", 0xDE)}) == "'", "by the code, not the letter: " + rig.value("dock"));
    const std::string comma = rig.bind("fire", {key(",", 0xBC)});
    check(comma == "Comma", "a comma key can be part of a two-key list");
    rig.launcher.set("fire", comma + ",'");
    check(rig.launcher.save(), "save the new bindings");
    const fl::KeyBindings bindings = fl::read_bindings(fl::load_ini(rig.ini));
    check(bindings.name(fl::KeyAction::Fire) == "Comma" && bindings.matches(fl::KeyAction::Fire, 0xDE, 0),
          "the engine reads both keys");
    for (const fl::KeyRow& row : fl::key_rows()) check(fl::key_from_name(row.fallback) > 0, row.id);
}

// What tools/prove.py and a developer set without a control has to reach the game.
RE_TEST(launcher_passes_a_switch_without_a_control) {
    Rig rig({}, {"-set", "-story=M01a", "-set", "-timefactor=1000", "-set", "-skipintro=0", "-set", "-mission=M09",
                 "-set", "-showcase-record=story.mp4", "-set", "-showcase-nomusic", "-set", "display.renderer=gdi"});
    const std::string command = rig.launcher.command_preview();
    check(command.find(" -story M01a -timefactor 1000 -skipintro 0 -mission M09 -showcase-record story.mp4"
                       " -showcase-nomusic") != std::string::npos,
          "as the game reads them: " + command);
    check(rig.launcher.switches().errors.empty() && rig.value("renderer") == "gdi", "a setting by its section and key");
}

RE_TEST(launcher_shows_cheats_on_page_game) {
    Rig rig("[testing]\r\ncheats = 1\r\n");
    const Control* cheats = rig.launcher.model.find("cheats");
    check(cheats && cheats->page == "game" && cheats->label == "Cheats", "the one check, on page Game");
    check(rig.value("cheats") == "1", "read from the ini");
    check(rig.launcher.save() && content(rig.ini) == "[testing]\r\ncheats = 1\r\n", "and left as it was");
}

RE_TEST(launcher_refuses_what_the_game_would_misread) {
    check(ui::theme_problems(fl::launcher::theme()).empty(), "the colours can be read");
    Rig rig;
    check(rig.launcher.problems(false).empty() && rig.launcher.model.key_conflicts().empty(), "the defaults are fine");
    rig.launcher.set("window_size", "wide");
    check(!rig.launcher.problems(false).empty(), "no window size");
    rig.launcher.model.reset("*");
    rig.launcher.set("dock", "F2");
    check(!rig.launcher.model.key_conflicts().empty(), "F2 is taken by the flight to the target");

    check(!rig.launcher.set("game_dir", rig.dir) || !rig.launcher.folder_state().ok, "no game in an empty folder");
}

// freelancer.ini is in the code page of the system. A folder it cannot name is not stored, but the game gets it.
RE_TEST(report_launcher_hands_over_a_folder_outside_the_code_page) {
    const std::string folder = "Spi\xc3\xa4l \xd0\x96";
    Rig rig("[game]\r\nfolder = old\r\n");
    rig.launcher.set("game_dir", folder);
    check(rig.launcher.save(), "saving does not fail on it");
    const std::vector<std::string> args = rig.launcher.model.arguments();
    check(std::find(args.begin(), args.end(), folder) != args.end(), "-data names it");
    const std::string stored = re::from_ansi(fl::load_ini(rig.ini).read("game", "folder"));
    std::string ansi;
    check(stored == (to_ansi(folder, &ansi) ? folder : ""), "stored whole or not at all: " + stored);
}

RE_TEST_DATA(data_launcher_accepts_the_game_folder) {
    const Rig rig({}, {"-data", game_dir});
    check(rig.launcher.folder_state().ok, rig.launcher.folder_state().text);
}
// The button on page Game runs the game's own check and shows the end of its report.
RE_TEST_DATA(data_launcher_shows_the_check_of_the_installation) {
    fl::launcher::View view{fl::launcher::theme()};
    fl::launcher::Launcher launcher{fl::launcher::info(), view};
    view.attach(launcher);
    launcher.start(parent_dir(FREELANCER_EXE), {"-background", "-data", game_dir});
    Progress quiet;
    launcher.press("check", quiet);
    launcher.finished("check");
    check(launcher.model.value("report").find("data files listed") != std::string::npos,
          launcher.model.value("report"));
}

RE_TEST(launcher_stores_the_performance_display) {
    Rig rig("[display]\r\nperformance_display = Banana\r\n");
    check(rig.value("performance_display") == "off" && rig.value("performance_corner") == "top_right",
          "as the engine reads it");
    rig.launcher.set("performance_display", "detailed");
    rig.launcher.set("performance_corner", "bottom_left");
    check(rig.launcher.save(), "save");
    const fl::Settings s = fl::read_settings(fl::load_ini(rig.ini));
    check(s.performance_display == re::perf::Level::Detailed && s.performance_corner == re::perf::Corner::BottomLeft,
          "the engine reads what the launcher wrote");
}

RE_TEST(launcher_is_a_family_launcher) {
    const Rig rig;
    const std::vector<std::string> pages = standard_problems(rig.launcher.model);
    check(pages.empty(), "pages:" + listed(pages));
    const std::vector<std::string> names = setting_problems(rig.launcher.model);
    check(names.empty(), "settings:" + listed(names));
    for (const char* id : {"music_volume", "sfx_volume"})
        check(rig.launcher.model.find(id) != nullptr, std::string("the shared control ") + id);
}

// The volumes had other names up to release 0.6.0: such a file plays and shows the same, and a save moves them.
RE_TEST(settings_of_0_6_0_show_the_same_values) {
    const std::string old =
        "[game]\r\nskip_intro = 0\r\n[display]\r\nwindow = borderless\r\nwidth = 1600\r\nheight = 900\r\n"
        "renderer = gdi\r\n[audio]\r\nmusic = 40\r\nsound = 85\r\n[controls]\r\nmouse_sensitivity = 60\r\n"
        "[testing]\r\ncheats = 1\r\n";
    const auto same = [](const std::string& text) {
        const fl::Settings s = fl::read_settings(fl::IniFile(text));
        return s.borderless && s.width == 1600 && s.height == 900 && s.gdi && !s.skip_intro && s.cheats &&
               s.music_volume == 40 && s.sound_volume == 85 && s.mouse_sensitivity == 60;
    };
    check(same(old), "the engine reads the old file");
    Rig rig(old);
    const std::pair<const char*, const char*> shown[] = {
        {"window", "borderless"}, {"window_size", "1600x900"}, {"renderer", "gdi"},         {"music_volume", "40"},
        {"sfx_volume", "85"},     {"skip_intro", "0"},         {"mouse_sensitivity", "60"}, {"cheats", "1"}};
    for (const auto& [id, value] : shown) check(rig.value(id) == value, std::string(id) + ": " + rig.value(id));
    check(rig.launcher.save(), "save");
    const std::string saved = content(rig.ini);
    const fl::IniFile after(saved);
    check(after.read("audio", "music_volume") == "40" && after.read("audio", "sfx_volume") == "85" &&
              after.read("audio", "music").empty() && after.read("audio", "sound").empty(),
          "under the names of today: " + saved);
    check(same(saved), "and the same settings: " + saved);
}

RE_TEST(settings_take_a_switch_in_words) {
    const auto read = [](const std::string& word) {
        return fl::read_settings(fl::IniFile("[game]\nskip_intro = " + word + "\n[display]\nhalf_resolution = " + word +
                                             "\n[testing]\ncheats = " + word + "\n"));
    };
    for (const auto& [word, number] : {std::pair{"Yes", "1"}, std::pair{"off", "0"}}) {
        const fl::Settings a = read(word), b = read(number);
        check(a.skip_intro == b.skip_intro && a.half_resolution == b.half_resolution && a.cheats == b.cheats, word);
    }
    check(read("yes").cheats && !read("no").skip_intro, "on and off");
}

namespace {

// The launcher whose game ends at once with `code`, without starting a program.
struct EndingGame : fl::launcher::Launcher {
    using fl::launcher::Launcher::Launcher;
    int code = 0;

protected:
    FolderState check_folder(const std::string&) override { return {true, Severity::Ok, "Ready to play."}; }
    RunResult run_engine(const Run&) override {
        RunResult result;
        result.started = true;
        result.ended = [code = code] { return std::optional<int>(code); };
        return result;
    }
};

struct RecordingView : fl::launcher::View {
    using View::View;
    std::string message_text;

    void offer(Severity severity, const std::string& text, const std::string& action,
               const std::function<void()>& act) override {
        message_text = text + " [" + action + "]";
        View::offer(severity, text, action, act);
    }
};

}  // namespace

// The game ends right after Play: the launcher says so and names the log.
RE_TEST(report_start_failure) {
    set_env("FREELANCER_BACKGROUND", "");  // an unattended launcher does not watch the game; no window is opened
    for (const int code : {1, 0}) {
        const std::string dir = join_path(join_path(executable_dir(), "launcher-start"), std::to_string(code));
        check(write_file(join_path(dir, "freelancer.ini"), ""), "write the ini");
        // The launcher only looks whether the program is there.
        for (const char* name : {"freelancer", "freelancer.exe"}) check(write_file(join_path(dir, name), ""), name);
        RecordingView view{fl::launcher::theme()};
        EndingGame game{fl::launcher::info(), view};
        game.code = code;
        view.attach(game);
        game.start_watch_ms = kStartWatchMs;
        game.start(dir, {"-ini", join_path(dir, "freelancer.ini"), "-data", dir});
        game.texts.language = "en";
        check(game.play(), "the game starts");
        game.tick();
        const std::string log = re::data_file(game.info.id, dir, "freelancer.log");
        const std::string want =
            code == 0 ? ""
                      : "The game ended right after the start. The log says why: " + log + " [Open the log]";
        check(view.message_text == want, "exit code " + std::to_string(code) + ": " + view.message_text);
    }
    set_env("FREELANCER_BACKGROUND", "1");
}
