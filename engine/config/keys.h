// The keys of the flight: what the player holds or presses becomes an action through these bindings, which
// freelancer.ini keeps in [controls]. The actions and their defaults are what the flight used before (their names
// follow the original's KeyMap.ini where it has one); the table is also what the settings screen and the launcher list.
#pragma once
#include <array>
#include <set>
#include <string>
#include <vector>

#include "config/settings.h"

namespace fl {

enum class KeyAction {
    ThrottleUp,
    ThrottleDown,
    StrafeLeft,
    StrafeRight,
    Thruster,
    Reverse,
    Cruise,
    EngineKill,
    Fire,
    NextTarget,
    PrevTarget,
    NextEnemy,
    RepairHealth,
    RepairShield,
    Missile,
    Torpedo,
    Mine,
    Countermeasure,
    TractorAll,
    TractorNearest,
    Goto,
    Dock,
    FormUp,
    ChooseShip,
    MouseFlight,
    Map,
    Inventory,
    Standings,
    Cockpit,
    Menu  // opens the options
};

// A key and its modifiers in one number: the virtual key code of Windows in the low byte, then these bits. 0 is none.
constexpr int kKeyShift = 0x100, kKeyControl = 0x200, kKeyCode = 0xFF, kKeyModifiers = 0x300;

// One slot of an action: some actions have a second key.
struct KeyRow {
    const char* id;  // the key in [controls]
    const char* english;
    const char* german;
    KeyAction action;
    const char* fallback;  // the default, as written in the ini
    const char* tab;       // which page of the settings screen
    bool relayed;          // the code behind it is answered by Skirmish and Story, which know only their own default
};

const std::vector<KeyRow>& key_rows();

// "Shift+W", "F2", "MouseRight", "none"; a key without a name is written in hexadecimal.
std::string key_name(int key);
// -1 if the text is no key. Case does not matter.
int key_from_name(const std::string& name);

class KeyBindings {
public:
    KeyBindings();  // the defaults

    int key(size_t row) const { return keys_[row]; }
    void set(size_t row, int key) { keys_[row] = key; }
    // The action's first key that is set, "none" if there is none.
    std::string name(KeyAction action) const;

    // Does this code, pressed with these modifiers (kKeyShift, kKeyControl), do the action? A key bound with a
    // modifier wins over the same key without one.
    bool matches(KeyAction action, int code, int modifiers) const;
    // Is a key of the action held? `down` are the virtual key codes held, the modifiers among them.
    bool held(KeyAction action, const std::set<int>& down) const;
    static int modifiers(const std::set<int>& down);
    // What Skirmish and Story are to be told for a key: the default key of the action it is bound to (code and
    // modifier bits), 0 if the key is the default of an action that has been given another key, else the key itself.
    int relay(int code, int modifiers) const;

private:
    std::array<int, 40> keys_{};  // at least one per row
};

// Unreadable or missing entries keep the default; "none" unbinds.
KeyBindings read_bindings(const IniFile& ini);

}  // namespace fl
