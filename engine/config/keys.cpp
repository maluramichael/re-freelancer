#include "config/keys.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

constexpr int kShiftCode = 0x10, kControlCode = 0x11;

// The defaults are the keys the flight had before there were bindings.
const std::vector<KeyRow> all_rows = {
    {"throttle_up", "Throttle up", "Schub erhöhen", KeyAction::ThrottleUp, "W", "keys_flight", false},
    {"throttle_up_2", "Throttle up (second key)", "Schub erhöhen (zweite)", KeyAction::ThrottleUp, "Up", "keys_flight",
     false},
    {"throttle_down", "Throttle down", "Schub verringern", KeyAction::ThrottleDown, "S", "keys_flight", false},
    {"throttle_down_2", "Throttle down (second key)", "Schub verringern (zweite)", KeyAction::ThrottleDown, "Down",
     "keys_flight", false},
    {"strafe_left", "Slide left", "Seitlich links", KeyAction::StrafeLeft, "A", "keys_flight", false},
    {"strafe_left_2", "Slide left (second key)", "Seitlich links (zweite)", KeyAction::StrafeLeft, "Left",
     "keys_flight", false},
    {"strafe_right", "Slide right", "Seitlich rechts", KeyAction::StrafeRight, "D", "keys_flight", false},
    {"strafe_right_2", "Slide right (second key)", "Seitlich rechts (zweite)", KeyAction::StrafeRight, "Right",
     "keys_flight", false},
    {"thruster", "Thruster", "Nachbrenner", KeyAction::Thruster, "Tab", "keys_flight", false},
    {"reverse", "Reverse", "Rückwärts", KeyAction::Reverse, "X", "keys_flight", false},
    {"cruise", "Cruise drive", "Reiseantrieb", KeyAction::Cruise, "Shift+W", "keys_flight", false},
    {"engine_kill", "Engine off", "Antrieb aus", KeyAction::EngineKill, "Z", "keys_flight", false},
    {"fire", "Fire", "Feuer", KeyAction::Fire, "RightMouse", "keys_combat", false},
    {"fire_2", "Fire (second key)", "Feuer (zweite)", KeyAction::Fire, "Quote", "keys_combat", false},
    {"next_target", "Next target", "Nächstes Ziel", KeyAction::NextTarget, "T", "keys_combat", false},
    {"prev_target", "Previous target", "Voriges Ziel", KeyAction::PrevTarget, "Shift+T", "keys_combat", false},
    {"next_enemy", "Next enemy", "Nächster Gegner", KeyAction::NextEnemy, "R", "keys_combat", true},
    {"repair_health", "Repair kit", "Reparaturset", KeyAction::RepairHealth, "G", "keys_combat", true},
    {"repair_shield", "Shield battery", "Schildbatterie", KeyAction::RepairShield, "F", "keys_combat", true},
    {"missile", "Missile", "Rakete", KeyAction::Missile, "Q", "keys_combat", true},
    {"torpedo", "Torpedo", "Torpedo", KeyAction::Torpedo, "Shift+Q", "keys_combat", true},
    {"mine", "Mine", "Mine", KeyAction::Mine, "E", "keys_combat", true},
    {"countermeasure", "Countermeasure", "Täuschkörper", KeyAction::Countermeasure, "C", "keys_combat", true},
    {"tractor_all", "Tractor beam, all crates", "Traktorstrahl, alle Kisten", KeyAction::TractorAll, "B", "keys_combat",
     true},
    {"tractor_nearest", "Tractor beam, nearest crate", "Traktorstrahl, nächste Kiste", KeyAction::TractorNearest,
     "Shift+B", "keys_combat", true},
    {"goto", "Fly to target", "Zum Ziel fliegen", KeyAction::Goto, "F2", "keys_other", false},
    {"dock", "Dock", "Andocken", KeyAction::Dock, "F3", "keys_other", false},
    {"form_up", "Formation", "Formation", KeyAction::FormUp, "F4", "keys_other", true},
    {"choose_ship", "Choose ship", "Schiff wählen", KeyAction::ChooseShip, "Y", "keys_other", true},
    {"mouse_flight", "Mouse flight", "Maussteuerung", KeyAction::MouseFlight, "Space", "keys_other", false},
    {"map", "Map", "Karte", KeyAction::Map, "F6", "keys_other", false},
    {"inventory", "Hold", "Laderaum", KeyAction::Inventory, "F7", "keys_other", false},
    {"standings", "Standings", "Ansehen", KeyAction::Standings, "F8", "keys_other", false},
    {"cockpit", "Cockpit view", "Cockpitsicht", KeyAction::Cockpit, "Ctrl+V", "keys_other", false},
    {"menu", "Options menu", "Optionsmenü", KeyAction::Menu, "F10", "keys_other", false},
};

struct NamedKey {
    int code;
    const char* name;
};
constexpr NamedKey kNamed[] = {
    {0x01, "LeftMouse"}, {0x02, "RightMouse"}, {0x04, "MiddleMouse"}, {0x08, "Backspace"}, {0x09, "Tab"},
    {0x0D, "Enter"},     {0x13, "Pause"},      {0x1B, "Esc"},         {0x20, "Space"},     {0x21, "PageUp"},
    {0x22, "PageDown"},  {0x23, "End"},        {0x24, "Home"},        {0x25, "Left"},      {0x26, "Up"},
    {0x27, "Right"},     {0x28, "Down"},       {0x2D, "Insert"},      {0x2E, "Delete"},    {0x6A, "Num*"},
    {0x6B, "Num+"},      {0x6D, "Num-"},       {0x6E, "Num."},        {0x6F, "Num/"},      {0xDE, "Quote"}};

std::string code_name(int code) {
    for (const NamedKey& key : kNamed)
        if (key.code == code) return key.name;
    if ((code >= '0' && code <= '9') || (code >= 'A' && code <= 'Z')) return std::string(1, static_cast<char>(code));
    if (code >= 0x70 && code <= 0x87) return "F" + std::to_string(code - 0x6F);
    if (code >= 0x60 && code <= 0x69) return "Num" + std::to_string(code - 0x60);
    return "Key" + std::to_string(code);
}

int code_from_name(const std::string& name) {
    for (const NamedKey& key : kNamed)
        if (same_name(name, key.name)) return key.code;
    if (name.size() == 1 && std::isalnum(static_cast<unsigned char>(name[0])))
        return std::toupper(static_cast<unsigned char>(name[0]));
    const std::string low = lower(name);
    const auto number = [&](const char* prefix, int low_limit, int high_limit) {
        const size_t length = std::char_traits<char>::length(prefix);
        if (low.compare(0, length, prefix) != 0 || low.size() == length || low.size() > length + 3) return -1;
        if (!std::all_of(low.begin() + static_cast<std::ptrdiff_t>(length), low.end(),
                         [](char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }))
            return -1;
        const int value = std::stoi(low.substr(length));
        return value >= low_limit && value <= high_limit ? value : -1;
    };
    if (const int f = number("f", 1, 24); f > 0) return 0x6F + f;
    if (const int n = number("num", 0, 9); n >= 0) return 0x60 + n;
    return number("key", 1, 254);
}

}  // namespace

const std::vector<KeyRow>& key_rows() {
    return all_rows;
}

std::string key_name(int key) {
    if (!(key & kKeyCode)) return "none";
    return std::string(key & kKeyControl ? "Ctrl+" : "") + (key & kKeyShift ? "Shift+" : "") +
           code_name(key & kKeyCode);
}

int key_from_name(const std::string& name) {
    int modifiers = 0;
    std::string rest = name;
    for (bool again = true; again;) {
        again = false;
        const std::string low = lower(rest);
        if (low.compare(0, 6, "shift+") == 0 && low.size() > 6) modifiers |= kKeyShift, rest.erase(0, 6), again = true;
        if (low.compare(0, 5, "ctrl+") == 0 && low.size() > 5) modifiers |= kKeyControl, rest.erase(0, 5), again = true;
    }
    if (same_name(rest, "none")) return modifiers ? -1 : 0;
    const int code = code_from_name(rest);
    return code < 0 ? -1 : (code | modifiers);
}

KeyBindings::KeyBindings() {
    for (size_t i = 0; i < all_rows.size(); ++i) keys_[i] = key_from_name(all_rows[i].fallback);
}

std::string KeyBindings::name(KeyAction action) const {
    for (size_t i = 0; i < all_rows.size(); ++i)
        if (all_rows[i].action == action && keys_[i]) return key_name(keys_[i]);
    return "none";
}

int KeyBindings::modifiers(const std::set<int>& down) {
    return (down.count(kShiftCode) ? kKeyShift : 0) | (down.count(kControlCode) ? kKeyControl : 0);
}

// The binding must need no modifier that is not held, and no other key on the same code may need more of those that
// are held (W is throttle, Shift+W is cruise: with Shift held it is only the cruise).
bool KeyBindings::matches(KeyAction action, int code, int held_modifiers) const {
    for (size_t i = 0; i < all_rows.size(); ++i) {
        const int need = keys_[i] & kKeyModifiers;
        if (all_rows[i].action != action || (keys_[i] & kKeyCode) != code || (need & ~held_modifiers)) continue;
        bool beaten = false;
        for (size_t j = 0; j < all_rows.size(); ++j) {
            const int other = keys_[j] & kKeyModifiers;
            beaten = beaten || ((keys_[j] & kKeyCode) == code && other != need && (other & need) == need &&
                                !(other & ~held_modifiers));
        }
        if (!beaten) return true;
    }
    return false;
}

bool KeyBindings::held(KeyAction action, const std::set<int>& down) const {
    const int held_modifiers = modifiers(down);
    for (size_t i = 0; i < all_rows.size(); ++i)
        if (all_rows[i].action == action && (keys_[i] & kKeyCode) && down.count(keys_[i] & kKeyCode) &&
            matches(action, keys_[i] & kKeyCode, held_modifiers))
            return true;
    return false;
}

int KeyBindings::relay(int code, int held_modifiers) const {
    const KeyBindings defaults;
    for (size_t i = 0; i < all_rows.size(); ++i)
        if (all_rows[i].relayed && matches(all_rows[i].action, code, held_modifiers)) return defaults.key(i);
    for (size_t i = 0; i < all_rows.size(); ++i)
        if (all_rows[i].relayed && (defaults.key(i) & kKeyCode) == code && keys_[i] != defaults.key(i)) return 0;
    return code;
}

KeyBindings read_bindings(const re::IniFile& ini) {
    KeyBindings keys;
    for (size_t i = 0; i < all_rows.size(); ++i) {
        const std::string text = ini.get("controls", all_rows[i].id).value_or("");
        const int key = text.empty() ? -1 : key_from_name(text);
        if (key >= 0) keys.set(i, key);
    }
    return keys;
}

}  // namespace fl
