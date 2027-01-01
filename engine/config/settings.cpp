#include "config/settings.h"

#include <cstdlib>

#include "core/files.h"
#include "core/text.h"
#include "re/settings_keys.h"

namespace fl {
namespace {

std::string trim(const std::string& text) {
    const size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

int number_or(const std::string& text, int fallback, int low, int high) {
    char* end = nullptr;
    const long value = std::strtol(text.c_str(), &end, 10);
    return text.empty() || *end || value < low || value > high ? fallback : static_cast<int>(value);
}

// Up to release 0.6.0 and a while after it the two volumes had these names.
constexpr const char* kOldNames[][2] = {{"music_volume", "music"}, {"sfx_volume", "sound"}};
constexpr const char* kSwitches[] = {"skip_intro", "cheats", "half_resolution"};

}  // namespace

std::string setting_text(const IniFile& ini, const std::string& section, const std::string& key) {
    std::string text = ini.read(section, key);
    for (const auto& names : kOldNames)
        if (text.empty() && key == names[0]) text = ini.read(section, names[1]);
    for (const char* name : kSwitches) {
        if (key != name) continue;
        if (const auto on = re::settings::parse_switch(text)) return *on ? "1" : "0";
    }
    return text;
}

IniFile::IniFile(const std::string& text) {
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines_.push_back(line);
        at = end + 1;
    }
}

size_t IniFile::find(const std::string& section, const std::string& key, bool& found) const {
    found = false;
    bool inside = false;
    size_t place = std::string::npos;  // behind the last entry of the section
    for (size_t i = 0; i < lines_.size(); ++i) {
        const std::string line = trim(lines_[i]);
        if (!line.empty() && line.front() == '[') {
            inside = same_name(line, "[" + section + "]");
            if (inside) place = i + 1;
            continue;
        }
        if (!inside || line.empty()) continue;
        place = i + 1;
        const size_t equals = line.find('=');
        if (equals != std::string::npos && same_name(trim(line.substr(0, equals)), key)) {
            found = true;
            return i;
        }
    }
    return place;
}

std::string IniFile::read(const std::string& section, const std::string& key) const {
    bool found = false;
    const size_t at = find(section, key, found);
    return found ? trim(lines_[at].substr(lines_[at].find('=') + 1)) : "";
}

void IniFile::write(const std::string& section, const std::string& key, const std::string& value) {
    bool found = false;
    size_t at = find(section, key, found);
    if (found) {
        lines_[at] = key + " = " + value;
        return;
    }
    if (at == std::string::npos) {
        lines_.push_back("[" + section + "]");
        at = lines_.size();
    }
    lines_.insert(lines_.begin() + static_cast<std::ptrdiff_t>(at), key + " = " + value);
}

std::string IniFile::text() const {
    std::string out;
    for (const std::string& line : lines_) out += line + "\r\n";
    return out;
}

Settings read_settings(const IniFile& ini) {
    Settings s;
    s.borderless = same_name(ini.read("display", "window"), "borderless");
    s.width = number_or(ini.read("display", "width"), s.width, 320, 16384);
    s.height = number_or(ini.read("display", "height"), s.height, 200, 16384);
    s.gdi = same_name(ini.read("display", "renderer"), "gdi");
    s.half_resolution = number_or(setting_text(ini, "display", "half_resolution"), 0, 0, 1) != 0;
    s.performance_display = re::perf::level_from(ini.read("display", re::perf::kLevelKey));
    s.performance_corner = re::perf::corner_from(ini.read("display", re::perf::kCornerKey));
    s.music_volume = number_or(setting_text(ini, "audio", "music_volume"), s.music_volume, 0, 100);
    s.sound_volume = number_or(setting_text(ini, "audio", "sfx_volume"), s.sound_volume, 0, 100);
    s.skip_intro = number_or(setting_text(ini, "game", "skip_intro"), 1, 0, 1) != 0;
    s.mouse_sensitivity = number_or(ini.read("controls", "mouse_sensitivity"), s.mouse_sensitivity, 10, 100);
    s.cheats = number_or(setting_text(ini, "testing", "cheats"), 0, 0, 1) != 0;
    return s;
}

IniFile load_ini(const std::string& path) {
    try {
        const Bytes bytes = read_file(path);
        return IniFile(std::string(bytes.begin(), bytes.end()));
    } catch (const std::exception&) {
        return IniFile();  // no file yet: the defaults
    }
}

bool save_ini(const std::string& path, const IniFile& ini) {
    const std::string text = ini.text();
    return write_file(path, text.data(), text.size());
}

}  // namespace fl
