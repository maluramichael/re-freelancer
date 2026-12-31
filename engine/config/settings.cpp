#include "config/settings.h"

#include <cstdlib>

#include "core/files.h"
#include "core/text.h"

namespace fl {
namespace {

int number_or(const std::string& text, int fallback, int low, int high) {
    char* end = nullptr;
    const long value = std::strtol(text.c_str(), &end, 10);
    return text.empty() || *end || value < low || value > high ? fallback : static_cast<int>(value);
}

}  // namespace

Settings read_settings(const re::IniFile& ini) {
    const auto read = [&](const char* section, const char* key) { return ini.get(section, key).value_or(""); };
    Settings s;
    s.borderless = same_name(read("display", "window"), "borderless");
    s.width = number_or(read("display", "width"), s.width, 320, 16384);
    s.height = number_or(read("display", "height"), s.height, 200, 16384);
    s.gdi = same_name(read("display", "renderer"), "gdi");
    s.half_resolution = number_or(read("display", "half_resolution"), 0, 0, 1) != 0;
    s.performance_display = re::perf::level_from(read("display", re::perf::kLevelKey));
    s.performance_corner = re::perf::corner_from(read("display", re::perf::kCornerKey));
    s.music_volume = number_or(read("audio", "music"), s.music_volume, 0, 100);
    s.sound_volume = number_or(read("audio", "sound"), s.sound_volume, 0, 100);
    s.skip_intro = number_or(read("game", "skip_intro"), 1, 0, 1) != 0;
    s.mouse_sensitivity = number_or(read("controls", "mouse_sensitivity"), s.mouse_sensitivity, 10, 100);
    s.cheats = number_or(read("testing", "cheats"), 0, 0, 1) != 0;
    return s;
}

re::IniFile new_ini(const std::string& text) {
    re::IniRules rules;
    rules.keep_quotes = true;
    rules.line_end = "\r\n";
    constexpr bool kAnsi = true;
    re::IniFile ini(kAnsi, rules);
    ini.parse(text);
    return ini;
}

re::IniFile load_ini(const std::string& path) {
    re::IniFile ini = new_ini();
    ini.load(path);  // no file yet: the defaults
    return ini;
}

bool save_ini(const std::string& path, const re::IniFile& ini) {
    return ini.save(path);
}

}  // namespace fl
