// The launcher: a control for every switch and every entry of freelancer.ini (playbook section 11), the ini file as the
// engine reads it, and the keys under the names the engine stores. The model runs without a window, on every system.
#include <algorithm>
#include <chrono>
#include <string>
#include <utility>
#include <vector>

#include "config/keys.h"
#include "config/settings.h"
#include "core/files.h"
#include "freelancer.h"
#include "game/story.h"
#include "re/launcher/system.h"
#include "re/test.h"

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

}  // namespace

RE_TEST(launcher_every_switch_has_a_control) {
    std::vector<std::string> switches = quoted_after(source("app/options.cpp"), "Switch{\"");
    check(switches.size() >= 12, "switches found in app/options.cpp");
    Rig rig;
    for (const Control& control : rig.launcher.model.controls())
        check(!control.has_arg || std::count(switches.begin(), switches.end(), control.arg.name),
              "the game knows " + control.arg.name);
    // -check prints a report nobody would see after Play: it is the button that shows it. -help is for a terminal.
    for (const char* without : {"-check", "-help"})
        switches.erase(std::remove(switches.begin(), switches.end(), without), switches.end());
    for (const std::string& name : rig.launcher.model.uncovered_switches(switches))
        check(false, "a control for " + name);
    check(rig.launcher.model.find("check") != nullptr, "the check of the installation");
}

RE_TEST(launcher_every_setting_has_a_control) {
    std::vector<std::pair<std::string, std::string>> keys{{"game", "folder"}};
    const std::string settings = source("engine/config/settings.cpp");
    for (const std::string section : {"display", "audio", "game", "controls"}) {
        const std::vector<std::string> read = quoted_after(settings, "ini.read(\"" + section + "\", \"");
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
    check(rig.value("fire") == "RightMouse,Quote", "both keys under their names of today: " + rig.value("fire"));
    check(rig.value("thruster").empty() && rig.value("map") == "F6", "none, and the default for what is no key");
    check(rig.value("size") == "1600x900" && rig.value("renderer") == "auto", "as the engine reads it");
    check(rig.launcher.save() && content(rig.ini) == before, "nothing changed, nothing written");

    rig.launcher.set("music", "30");
    rig.launcher.set("throttle_up", "Q");
    check(rig.launcher.save(), "save");
    const fl::IniFile after = fl::load_ini(rig.ini);
    check(after.read("audio", "music") == "30", "the volume");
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
    check(rig.bind("goto", {mouse}) == "RightMouse", "the mouse: " + rig.value("goto"));
    check(rig.bind("dock", {key("'", 0xDE)}) == "Quote", "by the code, not the letter: " + rig.value("dock"));
    for (const fl::KeyRow& row : fl::key_rows()) check(fl::key_from_name(row.fallback) > 0, row.id);
}

RE_TEST(launcher_passes_the_switches_of_one_start) {
    Rig rig({}, {"-set", "-story=M01a", "-set", "-timefactor=1000", "-set", "-skipintro=0", "-set",
                 "display.renderer=gdi"});
    const std::vector<std::string> args = rig.launcher.model.arguments();
    check(args == std::vector<std::string>{"-timefactor", "1000", "-story", "M01a", "-skipintro", "0"},
          "as tools/prove.py starts it: " + rig.launcher.command_preview());
    check(rig.value("renderer") == "gdi", "a setting by its section and key");
}

RE_TEST(launcher_shows_cheats_on_page_game) {
    Rig rig("[testing]\r\ncheats = 1\r\n");
    const Control* cheats = rig.launcher.model.find("cheats");
    check(cheats && cheats->page == "game" && cheats->label == "Cheats", "the one check, on page Game");
    check(rig.value("cheats") == "1", "read from the ini");
    check(rig.launcher.save() && content(rig.ini) == "[testing]\r\ncheats = 1\r\n", "and left as it was");
}

RE_TEST(launcher_starts_in_a_mission) {
    Rig rig({}, {"-set", "-mission=M09"});
    check(rig.launcher.model.arguments() == std::vector<std::string>{"-mission", "M09"},
          "as the game reads it: " + rig.launcher.command_preview());
    // Every mission of the story, in its order, behind the entry for none.
    const std::vector<Choice>& choices = rig.launcher.model.find("-mission")->choices;
    std::string expected = "M01a";
    for (size_t i = 1; i < choices.size(); ++i, expected = fl::next_mission(expected))
        check(choices[i].value == expected, "the entry for " + expected + ": " + choices[i].value);
    check(expected.empty(), "none is missing");
}

RE_TEST(launcher_passes_the_switches_of_a_video) {
    Rig rig({}, {"-set", "-showcase-record=story.mp4", "-set", "-showcase-speed=13", "-set", "-showcase-nomusic=1"});
    const std::vector<std::string> args = rig.launcher.model.arguments();
    check(
        args == std::vector<std::string>{"-showcase-record", "story.mp4", "-showcase-speed", "13", "-showcase-nomusic"},
        "as the game reads them: " + rig.launcher.command_preview());
}

RE_TEST(launcher_refuses_what_the_game_would_misread) {
    check(ui::theme_problems(fl::launcher::theme()).empty(), "the colours can be read");
    Rig rig;
    check(rig.launcher.problems(false).empty() && rig.launcher.model.key_conflicts().empty(), "the defaults are fine");
    rig.launcher.set("size", "wide");
    check(!rig.launcher.problems(false).empty(), "no window size");
    rig.launcher.model.reset("*");
    rig.launcher.set("dock", "F2");
    check(!rig.launcher.model.key_conflicts().empty(), "F2 is taken by the flight to the target");

    check(!rig.launcher.set("game_dir", rig.dir) || !rig.launcher.folder_state().ok, "no game in an empty folder");
}

RE_TEST_DATA(data_launcher_accepts_the_game_folder) {
    const Rig rig({}, {"-data", game_dir});
    check(rig.launcher.folder_state().ok, rig.launcher.folder_state().text);
}
// The button of the workshop runs the game's own check and shows the end of its report.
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
