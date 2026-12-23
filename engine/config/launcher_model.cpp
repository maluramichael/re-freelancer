#include "config/launcher_model.h"

#include "config/keys.h"

namespace fl {

namespace {

std::vector<LauncherField> make_fields() {
    std::vector<LauncherField> fields = {
        {"Game", "Game folder", FieldKind::Text, nullptr, nullptr, "-data", nullptr, ""},
        {"Game", "Skip intro films", FieldKind::Check, "game", "skip_intro", "-skipintro", nullptr, "1"},
        {"Graphics", "Window", FieldKind::Choice, "display", "window", nullptr, "windowed|borderless", "windowed"},
        {"Graphics", "Width", FieldKind::Number, "display", "width", nullptr, nullptr, "1280"},
        {"Graphics", "Height", FieldKind::Number, "display", "height", nullptr, nullptr, "720"},
        {"Graphics", "Renderer", FieldKind::Choice, "display", "renderer", "-renderer", "auto|gdi", "auto"},
        {"Sound", "Music (0 to 100)", FieldKind::Number, "audio", "music", nullptr, nullptr, "70"},
        {"Sound", "Sounds (0 to 100)", FieldKind::Number, "audio", "sound", nullptr, nullptr, "100"},
        {"Controls", "Mouse sensitivity (10 to 100)", FieldKind::Number, "controls", "mouse_sensitivity", nullptr,
         nullptr, "50"},
    };
    // One field per key of the bindings, written as its name ("Shift+W", "F2", "none").
    for (const KeyRow& row : key_rows())
        fields.push_back(
            {"Controls", row.english, FieldKind::Text, "controls", row.id, nullptr, nullptr, row.fallback});
    const std::vector<LauncherField> developer = {
        {"Developer", "Start at (base or object)", FieldKind::Text, nullptr, nullptr, "-start", nullptr, ""},
        {"Developer", "Autopilot to base", FieldKind::Text, nullptr, nullptr, "-autopilot", nullptr, ""},
        {"Developer", "Time factor", FieldKind::Number, nullptr, nullptr, "-timefactor", nullptr, ""},
        {"Developer", "Picture after seconds", FieldKind::Number, nullptr, nullptr, "-after", nullptr, ""},
        {"Developer", "Autopilot plays to mission", FieldKind::Text, nullptr, nullptr, "-story", nullptr, ""},
        {"Developer", "Show system", FieldKind::Text, nullptr, nullptr, "-system", nullptr, ""},
        {"Developer", "Look at object", FieldKind::Text, nullptr, nullptr, "-at", nullptr, ""},
        {"Developer", "Show ship", FieldKind::Text, nullptr, nullptr, "-ship", nullptr, ""},
        {"Developer", "Write picture to", FieldKind::Text, nullptr, nullptr, "-shot", nullptr, ""},
        {"Developer", "Check installation", FieldKind::Check, nullptr, nullptr, "-check", nullptr, "0"},
    };
    fields.insert(fields.end(), developer.begin(), developer.end());
    return fields;
}

}  // namespace

const std::vector<LauncherField>& launcher_fields() {
    static const std::vector<LauncherField> fields = make_fields();
    return fields;
}

std::string field_text(const LauncherField& field, const std::string& stored) {
    if (stored.empty()) return field.fallback;
    const bool is_key = field.kind == FieldKind::Text && field.section && std::string(field.section) == "controls";
    const int key = is_key ? key_from_name(stored) : -1;
    return key < 0 ? stored : key_name(key);
}

std::string quote_argument(const std::string& value) {
    std::string out = "\"";
    size_t backslashes = 0;
    for (const char c : value) {
        if (c == '\\') {
            ++backslashes;
            continue;
        }
        // Backslashes count double only in front of a quote.
        out.append(c == '"' ? backslashes * 2 + 1 : backslashes, '\\');
        backslashes = 0;
        out += c;
    }
    out.append(backslashes * 2, '\\');
    return out + "\"";
}

std::string engine_arguments(const std::vector<std::string>& values) {
    std::string out;
    const std::vector<LauncherField>& fields = launcher_fields();
    for (size_t i = 0; i < fields.size() && i < values.size(); ++i) {
        const LauncherField& field = fields[i];
        if (!field.flag || field.section) continue;  // the program reads the ini itself
        if (field.kind == FieldKind::Check) {
            if (values[i] == "1") out += std::string(" ") + field.flag;
        } else if (!values[i].empty()) {
            out += std::string(" ") + field.flag + " " + quote_argument(values[i]);
        }
    }
    return out;
}

}  // namespace fl
