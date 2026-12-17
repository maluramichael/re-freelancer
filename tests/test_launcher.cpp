// The launcher offers every switch of the program and every entry of freelancer.ini (playbook section 11).
#include <algorithm>
#include <string>
#include <vector>

#include "config/launcher_model.h"
#include "config/settings.h"
#include "core/files.h"
#include "re/test.h"
#ifdef _WIN32
#include <windows.h>

#include <shellapi.h>
#endif

namespace {

using re::test::check;

std::string source(const char* file) {
    std::string path = __FILE__;
    path.erase(path.find_last_of("\\/"));
    const fl::Bytes bytes = fl::read_file(path + "/../" + file);
    return std::string(bytes.begin(), bytes.end());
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

}  // namespace

RE_TEST(launcher_covers_every_switch_and_setting) {
    const std::vector<std::string> switches = quoted_after(source("app/main.cpp"), "name == \"");
    check(switches.size() >= 7, "switches found in app/main.cpp");
    for (const std::string& name : switches)
        check(std::any_of(fl::launcher_fields().begin(), fl::launcher_fields().end(),
                          [&](const fl::LauncherField& f) { return f.flag && name == f.flag; }),
              "a control for " + name);

    // Every key settings.cpp reads.
    const std::string settings = source("engine/config/settings.cpp");
    for (const std::string section : {"display", "audio", "game", "controls"}) {
        const std::vector<std::string> keys = quoted_after(settings, "ini.read(\"" + section + "\", \"");
        check(!keys.empty(), "keys of [" + section + "]");
        for (const std::string& key : keys)
            check(std::any_of(
                      fl::launcher_fields().begin(), fl::launcher_fields().end(),
                      [&](const fl::LauncherField& f) { return f.section && section == f.section && key == f.key; }),
                  "a control for " + section + "." + key);
    }
}

#ifdef _WIN32
// Windows splits the command line back into what was typed, spaces, quotes and backslashes included.
RE_TEST(launcher_arguments_survive_the_command_line) {
    std::vector<std::string> values(fl::launcher_fields().size());
    values[0] = "C:\\Games\\Free \"lancer\"\\";
    values.back() = "1";  // check installation
    const std::string line = "x" + fl::engine_arguments(values);
    const std::wstring wide(line.begin(), line.end());
    int count = 0;
    wchar_t** arguments = CommandLineToArgvW(wide.c_str(), &count);
    std::vector<std::string> back;
    for (int i = 1; arguments && i < count; ++i) {
        std::string narrow;  // only ASCII went in
        for (const wchar_t* c = arguments[i]; *c; ++c) narrow += static_cast<char>(*c);
        back.push_back(narrow);
    }
    LocalFree(static_cast<void*>(arguments));
    check(back == std::vector<std::string>{"-data", values[0], "-check"}, "the same arguments: " + line);
}
#endif
