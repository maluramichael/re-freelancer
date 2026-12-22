// The bindings of the keys: names, the ini, which key does what, and the flight reading them. The settings screen is
// in test_front_end.cpp.
#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "config/keys.h"
#include "config/launcher_model.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/flight_sound.h"
#include "game/voyage.h"
#include "re/test.h"

namespace {

using re::test::check;

constexpr int kShift = 0x10, kControl = 0x11;

size_t row_of(const std::string& id) {
    const std::vector<fl::KeyRow>& rows = fl::key_rows();
    return static_cast<size_t>(std::find_if(rows.begin(), rows.end(), [&](const fl::KeyRow& r) { return id == r.id; }) -
                               rows.begin());
}

}  // namespace

RE_TEST(key_names_come_back_as_codes) {
    for (const int key : std::vector<int>{'W', 0x71, 0x09, 0x20, 0x02, 0xDE, '7', 0x68, 0x26, 'V' | fl::kKeyControl,
                                          'W' | fl::kKeyShift, 'X' | fl::kKeyShift | fl::kKeyControl})
        check(fl::key_from_name(fl::key_name(key)) == key, "the name of a key reads back: " + fl::key_name(key));
    check(fl::key_from_name("shift+w") == ('W' | fl::kKeyShift), "case does not matter");
    check(fl::key_from_name("none") == 0 && fl::key_name(0) == "none", "none is no key");
    check(fl::key_from_name("Shift+") < 0 && fl::key_from_name("Banana") < 0 && fl::key_from_name("") < 0, "no key");
}

RE_TEST(the_second_fire_key_has_a_name_and_old_settings_keep_it) {
    check(fl::key_name(0xDE) == "Quote", "a name instead of the code");
    check(fl::key_from_name("Quote") == 0xDE && fl::key_from_name("Key222") == 0xDE, "both texts are the key");
    for (const fl::LauncherField& field : fl::launcher_fields())
        if (field.key && std::string(field.key) == "fire_2")
            check(fl::field_text(field, "Key222") == "Quote" && fl::field_text(field, "") == "Quote" &&
                      fl::field_text(field, "Banana") == "Banana",
                  "the launcher shows the name");
}

RE_TEST(bindings_default_to_the_keys_the_flight_had) {
    const fl::KeyBindings keys;
    check(keys.key(row_of("throttle_up")) == 'W' && keys.key(row_of("throttle_up_2")) == 0x26, "W and Up are throttle");
    check(keys.key(row_of("cruise")) == ('W' | fl::kKeyShift), "Shift+W is the cruise");
    check(keys.key(row_of("goto")) == 0x71 && keys.key(row_of("dock")) == 0x72, "F2 and F3");
    check(keys.key(row_of("fire")) == 0x02 && keys.key(row_of("fire_2")) == 0xDE, "both fire keys");
    check(keys.name(fl::KeyAction::Cockpit) == "Ctrl+V", "the name for the screen");
    for (const fl::KeyRow& row : fl::key_rows())
        check(fl::key_from_name(row.fallback) > 0, std::string("a default that is a key: ") + row.id);
}

RE_TEST(bindings_come_from_the_ini) {
    const fl::IniFile ini("[controls]\r\nthrottle_up = q\r\nthruster = none\r\nreverse = Banana\r\nmap = Shift+F5\r\n");
    const fl::KeyBindings keys = fl::read_bindings(ini);
    check(keys.key(row_of("throttle_up")) == 'Q', "a key is read");
    check(keys.key(row_of("thruster")) == 0, "none unbinds");
    check(keys.key(row_of("reverse")) == 'X', "a text that is no key keeps the default");
    check(keys.key(row_of("map")) == (0x74 | fl::kKeyShift), "a modifier");
    check(keys.key(row_of("dock")) == 0x72, "what the ini does not say keeps the default");
    check(fl::read_settings(fl::IniFile("[controls]\r\nmouse_sensitivity = 80\r\n")).mouse_sensitivity == 80 &&
              fl::read_settings(fl::IniFile("[controls]\r\nmouse_sensitivity = 5\r\n")).mouse_sensitivity == 50,
          "the mouse sensitivity, 50 when it is out of range");
}

RE_TEST(a_key_with_a_modifier_beats_the_same_key_without) {
    const fl::KeyBindings keys;
    const std::set<int> w{'W'}, shift_w{'W', kShift}, up_shift{0x26, kShift};
    check(keys.held(fl::KeyAction::ThrottleUp, w) && !keys.held(fl::KeyAction::Cruise, w), "W is throttle");
    check(!keys.held(fl::KeyAction::ThrottleUp, shift_w), "with Shift, W is not throttle");
    check(keys.matches(fl::KeyAction::Cruise, 'W', fl::kKeyShift), "but the cruise");
    check(keys.held(fl::KeyAction::ThrottleUp, up_shift), "a key nothing else claims works with Shift too");
    check(keys.matches(fl::KeyAction::NextTarget, 'T', 0) &&
              !keys.matches(fl::KeyAction::NextTarget, 'T', fl::kKeyShift) &&
              keys.matches(fl::KeyAction::PrevTarget, 'T', fl::kKeyShift),
          "T and Shift+T");
    check(!keys.matches(fl::KeyAction::Cockpit, 'V', 0) && keys.matches(fl::KeyAction::Cockpit, 'V', fl::kKeyControl),
          "Ctrl+V needs Ctrl");
    check(fl::KeyBindings::modifiers({kShift, kControl, 'A'}) == (fl::kKeyShift | fl::kKeyControl), "held modifiers");
}

RE_TEST(skirmish_and_story_are_told_their_own_key) {
    fl::KeyBindings keys;
    check(keys.relay('G', 0) == 'G' && keys.relay(0x0D, 0) == 0x0D && keys.relay('K', 0) == 'K', "defaults pass");
    keys.set(row_of("repair_health"), 'K');
    check(keys.relay('K', 0) == 'G', "the new key is the repair kit");
    check(keys.relay('G', 0) == 0, "the old key is no more");
    check(keys.relay('R', 0) == 'R', "the others stay");
}

RE_TEST(a_key_with_a_modifier_is_told_with_it) {
    fl::KeyBindings keys;
    check(keys.relay('Q', 0) == 'Q', "the missile");
    check(keys.relay('Q', fl::kKeyShift) == ('Q' | fl::kKeyShift), "the torpedo");
    keys.set(row_of("missile"), 'M');
    check(keys.relay('M', 0) == 'Q' && keys.relay('Q', 0) == 0, "a missile on another key");
    check(keys.relay('Q', fl::kKeyShift) == ('Q' | fl::kKeyShift), "the torpedo stays");
}

RE_TEST(the_launcher_has_a_control_for_every_key) {
    for (const fl::KeyRow& row : fl::key_rows())
        check(std::any_of(fl::launcher_fields().begin(), fl::launcher_fields().end(),
                          [&](const fl::LauncherField& f) {
                              return f.section && std::string(f.section) == "controls" &&
                                     std::string(f.key) == row.id && std::string(f.fallback) == row.fallback;
                          }),
              std::string("a control for ") + row.id);
}

// The flight reads the bindings: a key given to the engine switch works, the old one does nothing.
RE_TEST_DATA(data_flight_follows_the_bindings) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    fl::KeyBindings keys;
    keys.set(row_of("engine_kill"), 'K');
    keys.set(row_of("thruster"), 'B');
    voyage.set_controls(keys, 50);
    voyage.press('Z');
    voyage.advance(0.1);
    check(!fl::observe(voyage).drifting && !voyage.thrusting(), "the old key does nothing");
    voyage.press('K');
    voyage.advance(0.1);
    check(fl::observe(voyage).drifting, "the new key switches the engine off");
    voyage.press(0x09);
    check(!voyage.thrusting(), "Tab is no longer the thruster");
    voyage.press('B');
    check(voyage.thrusting(), "B is");
}
