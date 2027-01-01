// From the start of the program to the game: the films of [Startup], the main menu of the original and the options.
// Knows no window: keys and the mouse come in, a scene comes out. "New game" starts the first story mission.
#pragma once
#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "config/keys.h"
#include "config/settings.h"
#include "data/install.h"
#include "data/save_slots.h"
#include "data/scenery.h"
#include "data/texts.h"
#include "game/credits.h"
#include "game/flight_sound.h"
#include "game/voyage.h"
#include "re/menu.h"
#include "ui/painter.h"
#include "video/movie.h"

namespace fl {

enum class Screen { Film, Menu, Options, Space, Quit, Credits, Saves, Pause, Confirm };

// Where and how a flight begins when the command line asks for one (launcher tab Developer).
struct FlightStart {
    std::string place;      // a base or an object, "" for Planet Manhattan
    std::string autopilot;  // a base to fly to, "" for none
    int time_factor = 1;
    // Begins this story mission instead, for the story pilot: silent radio, the keys as without an ini.
    std::string mission;
    // Begins this story mission for the player, with the ship and the money of the way there (game/story_kit.h).
    std::string from_mission;
};

struct MenuItem {
    Screen leads_to = Screen::Menu;
    std::string label;
    bool enabled = false;
    float left = 0, top = 0, right = 0, bottom = 0;  // shares of the picture
};

// What the screen behind "load game" shows.
struct SaveList {
    std::vector<SaveSlot> slots;      // the autosave first, then the newest
    std::vector<std::string> places;  // the name of the base, one per slot
    int row = 0;
    bool asks = false;  // Delete was pressed once for this row
};

// The rows of the F10 menu without the teleporter, which needs the game data.
std::vector<re::menu::Entry> option_rows();

// A part of that screen the mouse can point at, in shares of the picture.
struct SaveButton {
    enum class Kind { Row, Back, Previous, Next };
    Kind kind = Kind::Row;
    int row = 0;  // of SaveList::slots, for a row
    float left = 0, top = 0, right = 0, bottom = 0;
};

class FrontEnd {
public:
    // The mixer and the ini must live as long as the front end.
    FrontEnd(const Install& install, IniFile& ini, Mixer& mixer, TextSource texts);

    // Virtual key codes of Windows, mouse positions in pixels of the last picture.
    // Goes to the menu without the remaining films, whatever the ini says (-skipintro).
    void skip_films();
    // Starts the films even if the ini skips them (-skipintro 0).
    void play_films();
    // Leaves films and menu behind. Throws std::runtime_error for an unknown place, base or
    // mission.
    void fly(const FlightStart& start);
    // Where the games are kept: `autosave.fl` of it is written on landing and launching, "load game" lists them all.
    void set_save_folder(const std::string& folder);
    // false: the options never open (a run nobody watches).
    void allow_menu(bool on) { menu_allowed_ = on; }
    // true: other ships fly around in the flights that begin from now on (Voyage::populate).
    void allow_traffic(bool on) { traffic_allowed_ = on; }
    void key(int code);
    void release(int code);
    void button_up();
    void blur();  // the window lost the keyboard: nothing is held any more
    void move(int x, int y);
    void click(int x, int y);
    bool request_quit();  // false while the player decides whether to lose progress

    // Advances by `seconds` and gives the picture for this size.
    Scene frame(double seconds, int width, int height);

    Screen screen() const { return screen_; }
    const Settings& settings() const { return settings_; }
    bool settings_changed() const { return changed_; }  // the ini should be written
    // Counts up when pictures of earlier scenes are gone: a renderer then forgets its textures.
    int generation() const { return generation_ + (voyage_ ? voyage_->generation() : 0); }
    const std::vector<MenuItem>& items() const;
    const re::menu::Menu& options() const { return *options_; }
    int selected() const { return selected_; }
    const SaveList& save_list() const { return saves_; }
    std::vector<SaveButton> save_buttons() const;              // of the page the list is on
    Voyage* voyage() { return voyage_.get(); }                 // nullptr before the first flight
    const Credits* credits() const { return credits_.get(); }  // only while they roll

private:
    static constexpr int kLoadItem = 1;  // "load game" in the main menu
    enum class Leave { Title, NewGame, Load, Quit };

    void build_menu();
    void pause();
    void refresh_pause();
    void activate_pause();
    void request_leave(Leave action);
    void perform_leave(Leave action);
    std::string progress(const PlayerState& player) const;
    void remember_save(const std::string& file, const PlayerState& player);
    const char* leave_question() const;
    void draw_pause(Painter& painter) const;
    void build_options();
    void show_options();  // loads the values and opens the menu
    // The teleporter of the options (front_teleport.cpp).
    void fill_teleporter();
    void teleporter_to_here();
    void teleporter_entries(std::vector<re::menu::Entry>& entries) const;
    bool teleporter_changed(const std::string& id, int value);
    void settle_menu();
    PlayerState carried() const;
    void jump(bool to_mission);
    void take_over(const std::string& mission, int time_factor);  // FlightStart::from_mission
    void load_assets(const Install& install);
    void start_film();
    Scene flight(double seconds, float aspect);
    void roll_credits();
    void end_credits();  // back to the game, which has waited
    void new_game();
    // The tab Saves of the options and the list of saves (front_saves.cpp).
    void enable_save_rows();
    bool can_save_by_hand() const;
    void save_by_hand();
    bool archive_autosave();
    std::string save_row_label() const;
    std::vector<SaveSlot> offered_saves() const;
    void autosave(const PlayerState& player);
    void load_game();  // opens the list
    void load_save();  // the chosen one
    void delete_chosen();
    void fill_save_list();
    void choose_save(int row);
    void saves_key(int code);
    void saves_move(int x, int y);
    void saves_click(int x, int y);
    const SaveButton* save_button_at(int x, int y, const std::vector<SaveButton>& buttons) const;
    void draw_saves(Painter& painter) const;
    void use_volumes(Voyage& voyage) const;  // those of the settings, for its story
    // Takes the screen with a flight; one that does not keep writes no saved game.
    void start(std::unique_ptr<Voyage> voyage, bool keeps = true);
    void end_film();
    void advance_film(double seconds);
    void enter(Screen screen);
    void activate();
    void open_options();
    void select(int item);
    void menu_key(int code);
    void screen_key(int code, bool menu);
    void space_key(int code, bool menu);
    void pause_key(int code, bool menu);
    void options_key(int code);
    void options_changed();
    void click_options(int x, int y);           // a click on the settings screen
    void key_changed(const char* id, int key);  // a key of the settings screen was set
    void reset_keys();
    bool capture_key(int code);  // true if a key to be bound took it
    void use_controls();         // tells the flight
    void next_performance_level();
    int item_at(int x, int y) const;
    void draw_menu(Painter& painter) const;
    void draw_options(Painter& painter);
    void sound(const std::shared_ptr<const Clip>& clip);

    Install install_;
    Texts names_;
    bool german_ = false;
    std::unique_ptr<Voyage> voyage_;
    std::unique_ptr<FlightSound> flight_sound_;  // with the voyage
    std::string save_folder_;
    SaveList saves_;
    IniFile& ini_;
    Settings settings_;
    KeyBindings keys_;   // of the ini, as the options last showed them
    int modifiers_ = 0;  // kKeyShift and kKeyControl while held
    Mixer& mixer_;
    TextCache texts_;
    bool changed_ = false;
    int generation_ = 0;

    Screen screen_ = Screen::Menu;
    Screen behind_options_ = Screen::Menu;
    Screen behind_saves_ = Screen::Menu;
    Screen behind_confirmation_ = Screen::Menu;
    Leave pending_leave_ = Leave::Quit;
    std::vector<std::string> films_;  // full paths
    std::unique_ptr<Movie> movie_;
    double film_time_ = 0;
    double film_sound_ = 0;  // seconds of it handed to the mixer
    Image film_picture_;
    int film_voice_ = 0;

    Scenery scenery_;
    size_t focus_ = 0;
    double time_ = 0;  // of the camera circling the planet
    Image logo_;
    std::vector<MenuItem> items_;
    std::vector<MenuItem> pause_items_, confirmation_items_;
    int selected_ = 0;

    bool menu_allowed_ = true, traffic_allowed_ = false;
    std::vector<std::string> teleport_missions_, teleport_systems_, teleport_places_;
    std::vector<const char*> mission_choices_, system_choices_, place_choices_;  // re::menu keeps pointers
    std::map<std::string, std::string> teleport_labels_;
    int teleport_kit_ = 0, teleport_mission_ = 0, teleport_system_ = 0, teleport_place_ = 0;
    bool teleport_stale_ = false;  // the menu shows the places of another system
    std::string menu_action_;      // the row that was pressed, done once the menu is free again

    enum class HandSave { None, Done, Failed };
    HandSave hand_save_ = HandSave::None;  // since the menu was opened
    bool keeps_ = false;                   // the flight writes saved games
    bool preserve_autosave_ = true;
    std::string saved_file_, saved_progress_;

    std::array<std::string, 3> tabs_;  // the original's words for the tabs Game, Picture and Sound
    std::unique_ptr<re::menu::Menu> options_;
    re::menu::Canvas canvas_;  // set while the options are drawn; the mouse needs its text widths

    std::shared_ptr<const Clip> music_, rollover_, confirm_;
    int music_voice_ = 0;
    std::unique_ptr<Credits> credits_;
    int width_ = 1280, height_ = 720;
};

}  // namespace fl
