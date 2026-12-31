// The flight as a screen: what the player holds becomes controls, the space runs in ticks, the HUD shows what matters.
// The autopilot and the developer tools (time factor, snapshot, start anywhere) sit here too.
#pragma once
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>

#include "config/keys.h"
#include "data/install.h"
#include "data/save.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/cargo_bay.h"
#include "game/dealer.h"
#include "game/flight_view.h"
#include "game/hold_list.h"
#include "game/job.h"
#include "game/job_board.h"
#include "game/jump_tunnel.h"
#include "game/nav_map.h"
#include "game/pilot.h"
#include "game/population.h"
#include "game/room_sound.h"
#include "game/skirmish.h"
#include "game/space.h"
#include "game/space_effects.h"
#include "game/space_sound.h"
#include "game/standing_list.h"
#include "game/story.h"
#include "game/talk.h"
#include "game/trade.h"
#include "game/visit.h"
#include "ui/painter.h"

namespace fl {

class Voyage {
public:
    Voyage(const Install& install, const Texts& texts, bool german);  // texts outlives the voyage

    // Starts a story mission where it begins. Without a mixer (nullptr) its radio is silent.
    // Throws std::runtime_error if the mission or its system cannot be read.
    void begin_mission(const std::string& name, Mixer* mixer);
    // Goes on with a saved game: `state` is the whole mission as it was at the save point `trigger` (a Save act named
    // it). Without a state that fits, the mission begins again and waits at that trigger; without a trigger, or one the
    // mission does not have, it begins from the start. Throws like begin_mission.
    void resume_mission(const std::string& name, const std::string& trigger, Mixer* mixer, const Bytes& state = {});
    // When a mission has succeeded the next one begins where the player is. Before some the player flies free, with
    // the job board open, until they are worth player().worth_due (worth_before, game/story.h).
    void follow_on();
    int worth();                            // money, ship and goods as the story counts them
    int losses() const { return losses_; }  // how often the player's ship was destroyed
    // Of the radio, the scenes and their music, for the mission under way and those that follow.
    void set_volume(float sound, float music);
    // What the rooms of the bases, space, and the missions to come are heard with; nullptr changes nothing that sounds.
    void hear_with(Mixer* mixer);
    const RoomSound* room_sound() const { return room_sound_.get(); }  // nullptr without a mixer
    const SpaceSound* space_sound() const { return space_sound_.get(); }
    // true once after the last mission of the story has been won: the credits are due.
    bool take_credits() { return std::exchange(credits_due_, {}); }
    Story* story() { return story_.get(); }  // nullptr without a mission
    const Story* story() const { return story_.get(); }
    Visit* visit() { return visit_.get(); }  // while docked
    const FlightView& view() const { return view_; }
    const SpaceEffects& effects() const { return effects_; }
    void enter_room(const std::string& room);
    void pay(int credits) { player_.money += credits; }

    // Starts at the dock of a base, or in front of an object; its system is `in`, else the one its nickname begins
    // with. Throws std::runtime_error if there is no such place.
    void launch(const std::string& place, const std::string& in = {});
    // Stands on a base of the system one is in, in the room one lands in.
    void land(const std::string& base, LandingPlan plan = {});
    std::string landing_system(const std::string& base) const;  // empty when the current sector suffices
    // On a base the mouse chooses and takes its buttons; `share` of the picture from the top left.
    void hover(Point share);
    void pick(Point share);  // also on the open map
    // In flight a click on the contact list of the HUD; false if it was none, so that the mouse fires.
    bool click_hud(Point share);
    const NavMap& map() const { return map_; }
    bool window_open() const { return map_.open() || hold_list_.open() || standings_.open(); }
    // Throws this much of the hold out, as far as it is there; returns how many, none on a base or a trade lane.
    int jettison(const std::string& item, int count);
    const CargoBay& bay() const { return bay_; }
    std::vector<std::string> take_bay_sounds() { return bay_.take_sounds(); }
    bool cockpit() const { return view_.inside(); }
    // Counts up when the pictures of a room are gone.
    int generation() const { return pictures_; }
    void pictures_changed() { ++pictures_; }
    // Whether the scenes of the story on a base are played; without it, as at the start, they are over at once.
    void show_films(bool shown) { films_ = shown; }
    bool shows_films() const { return films_; }
    // What plays in the room one stands in and looks with its own camera: a film of the story, or what the room plays
    // as one comes in. nullptr without.
    SceneView* film() const;
    // How far the bars of a camera of the mission are in the picture, 0..1. While they are, there is no HUD.
    float letterbox() const { return letterbox_; }
    // For the story pilot: its mouse steers and shoots while such a camera looks, and no landing or launch plays.
    void fly_through_cameras() { hands_free_ = false; }
    const PlayerState& player() const { return player_; }
    // The player with all they have now: the hold with what is on its way out, and the standings of the fight.
    PlayerState carried() const;
    PlayerState saved() const;  // what a saved game holds: also the mission under way, its save point, state and job
    // A saved game: the ship is fitted as the save says (as the first mission has it if the save does not say).
    void set_player(PlayerState player);
    // Goes on with a saved game: at the save point of its mission, else on the base of the save. A mission without a
    // save point begins again, where it begins if it does not show the way there. Throws like resume_mission.
    void load(const PlayerState& player, Mixer* mixer);
    // The ship of the player as the flight and the fight have it; call after the equipment or the ship changed.
    void refit();
    void park_ship();  // the ship as it is now into the rooms of the base
    void take_standings();
    Dealer* dealer() { return dealer_.get(); }  // of this room of the base, nullptr if it has none
    Trade* trade() { return trade_.get(); }     // the same for the trader
    // The job board of the bar one is in, nullptr elsewhere or if the base has none.
    JobBoard* board() { return board_.get(); }
    const Job* job() const { return job_.get(); }  // the one taken, nullptr without
    // Takes the chosen offer of the board; one at a time and none beside a mission of the story.
    bool accept_job();
    void abort_job();
    const std::string& notice() const { return notice_; }  // the last word about a job

    // The flight, the fight and the player, written or read back (a save point of the mission). Read, it saves.
    void io(Archive& a);
    // Called with the state to keep whenever one lands, takes off, at a save point of the mission and when it ends.
    void on_save(std::function<void(const PlayerState&)> save) { save_ = std::move(save); }
    void save() const;
    // The keys and the mouse as the player set them (defaults without a call).
    void set_controls(const KeyBindings& keys, int mouse_sensitivity);
    // Lets the autopilot fly to a base.
    void fly_to(const std::string& base);

    void press(int code);  // Windows virtual key codes
    void release(int code);
    void release_all();
    // The mouse from the middle of the picture, -1..1 up and down.
    void point(float x, float y);
    void button(bool down);
    // Escape: stops an order or the autopilot. false if there was nothing to stop.
    bool cancel();

    void advance(double seconds);
    Scene show(float aspect, Culling culling = Culling::Frustum);
    // With it (the app), the game waits in the tunnel after a jump, as the gate's effect says; else it jumps at once.
    void play_passages(bool on) { passages_ = on; }
    double passage_left() const { return passage_left_; }
    void populate(bool on);                 // other ships fly around outside the missions; off without a call
    void draw_hud(Painter& painter) const;  // voyage_hud.cpp

    void set_time_factor(int factor) { factor_ = factor > 0 ? factor : 1; }
    // After every tick of advance(), with its game seconds: a recording draws there and must change nothing.
    void on_time(std::function<void(double)> passed) { passed_ = std::move(passed); }
    Space& space() { return space_; }
    Skirmish& skirmish() { return skirmish_; }                       // ships, shots and damage
    const Population* traffic() const { return population_.get(); }  // nullptr while off
    const std::string& docked() const { return docked_; }            // the base, "" in flight
    // For the sounds: the thruster key, and what is chosen on a base (button, person, ware).
    bool thrusting() const { return !space_.launching_or_docking() && keys_.held(KeyAction::Thruster, held_); }
    std::array<int, 3> choice() const;  // voyage_counter.cpp

private:
    static constexpr double kMessageSeconds = 6;  // how long a line of message_ stands

    Controls controls() const;
    bool looks_away() const;  // a camera of the mission is what the player sees
    Trigger trigger() const;
    void destroyed();       // the player's ship is gone
    void autosave_point();  // what a loss goes back to
    // The keys of the fight; the repair kits and shield batteries they use leave the hold.
    void fight_key(int code, bool shift);
    void flight_key(int code, int relayed);  // relayed: the default key of what was pressed, as keys_.relay gives it
    void use_up(ItemKind kind, int count);
    void enter_save_system(const std::string& trigger);
    void tick();
    // voyage_cargo.cpp
    void collect_loot();
    int hold();
    const Catalog& catalog();
    void tick_fight(const Trigger& trigger);  // what is fired in it leaves the hold
    void list_hold();                         // reads the lines of the open list again
    void toggle_hold_list();
    void list_standings();         // voyage_standings.cpp: reads the lines of the open list again
    bool standings_key(int code);  // opens, closes and moves it
    void tick_bay();
    void shut_bay();  // what has not left yet stays aboard
    void hear(const SpaceEvent& event);
    void enter_passage();
    void undock();
    void base_key(int code);  // on a base: the trader, the people, the rooms
    bool view_key(int code);  // map and cockpit; true if the map took the key
    void step(Visit::Step step);
    void open_counter();  // the list of the room: the trader's wares, the people of the bar, the dealers' goods
    void open_dealer(Dealer::Kind kind);
    void close_counter();
    void offer_repair();  // the button of a room that repairs, while the hull is damaged
    void repair();        // the player pays for it
    void open_board();
    void open_bar();      // its guests to talk to and its job board
    void act_on_board();  // what the player wanted on it
    const JobBook& job_book();
    void tick_job();
    void refuse_docks();  // voyage_docks.cpp
    void tick_population();
    void clear_population();
    void settle_job();  // a finished one is paid, a lost one costs standing
    void load_job(const Bytes& saved);
    void tick_entrance();
    void end_entrance();                                           // its scene is over
    bool skip_film();                                              // of film(); false if none plays
    void sound_surroundings(double seconds);                       // the room one stands in, or the music of space
    Scene show_room(Visit& visit, float aspect, Culling culling);  // with the scenes that run or play there
    void leave_story();                                            // the mission under way is over
    void start_story(const std::string& mission);                  // where the player is
    // The mission that waits, once the player is worth enough and has no job; after the story the rank.
    void go_on_with_story();
    void notify(const std::string& text);
    // voyage_hud.cpp
    void draw_room_hud(Painter& painter) const;
    void draw_notice(Painter& painter) const;
    void draw_waiting(Painter& painter, float top) const;  // what the story waits for
    void draw_target(Painter& painter) const;
    void draw_status(Painter& painter) const;
    std::string key_hint() const;
    void note_outcome();  // a finished mission pays its reward and goes into the save, once
    std::string place_name(const std::string& base) const;
    const char* word(const char* english, const char* german) const { return german_ ? german : english; }

    Install install_;
    const Texts& texts_;
    bool german_;
    std::map<std::string, Base> bases_;
    Space space_;
    FlightView view_;
    AttachmentLibrary attachments_{install_};
    GateTunnel passage_;
    std::string passage_effect_;
    JumpTunnel tunnel_;
    NavMap map_{texts_, german_};
    HoldList hold_list_{german_};
    std::vector<HoldList::Line> hold_lines_;
    StandingList standings_{german_};
    CargoBay bay_;
    Skirmish skirmish_;
    SpaceEffects effects_{install_, skirmish_.library()};
    int hold_ = -1;  // of the player's ship, read when first needed
    std::unique_ptr<Pilot> pilot_;
    KeyBindings keys_;
    float mouse_reach_ = 0.6f;  // this far from the middle the ship turns at full rate
    std::set<int> held_;
    Controls once_;  // switches pressed since the last tick
    float pointer_x_ = 0, pointer_y_ = 0;
    bool mouse_flight_ = false, button_ = false;
    std::string docked_;
    std::unique_ptr<Visit> visit_;           // while docked
    std::unique_ptr<Trade> trade_;           // while in the trader's room
    std::unique_ptr<Talk> talk_;             // while in the bar
    std::unique_ptr<Catalog> catalog_;       // what the dealers know, read with the first of them
    std::unique_ptr<Dealer> dealer_;         // while in the room of the equipment or the ships
    std::string fitted_;                     // the ship as the flight has it now, see refit()
    std::string view_ship_ = "ge_fighter";   // the model the chase camera shows
    std::unique_ptr<Story> story_;           // the mission under way
    Mixer* mixer_ = nullptr;                 // and what the next one is heard with
    std::unique_ptr<RoomSound> room_sound_;  // with the first mixer
    std::unique_ptr<SpaceSound> space_sound_;
    float volume_ = 1, music_volume_ = 1;
    int to_go_ = 0;                      // of the worth the next mission waits for
    std::unique_ptr<JobBook> job_book_;  // read with the first board
    std::unique_ptr<JobBoard> board_;    // while in the bar
    std::vector<JobOffer> offers_;       // of the base one is on
    bool offers_made_ = false;
    std::unique_ptr<Job> job_;
    std::unique_ptr<Population> population_;  // nullptr while off
    std::string docks_system_;                // whose docks Space refuses at the moment, "" for none
    double docks_due_ = 0;                    // in the time of space_
    std::string notice_;
    double notice_until_ = 0, clock_ = 0;     // seconds, on a base as well
    PlayerState player_;                      // reputation and job stay empty here, see save()
    std::unique_ptr<PlayerState> autosaved_;  // the player of the last launch or jump
    std::function<void(const PlayerState&)> save_;
    std::function<void(double)> passed_;
    int pictures_ = 0;
    bool films_ = false, passages_ = false;
    bool hands_free_ = true;  // a camera of the mission takes the mouse away
    float letterbox_ = 0;
    bool credits_due_ = false;
    double passage_left_ = 0, passage_time_ = 0;  // in the tunnel
    double room_time_ = 0;                        // seconds of motion of the people in a room
    int losses_ = 0;
    std::string message_;
    double message_until_ = 0;
    double pending_ = 0;  // time not yet simulated
    int factor_ = 1;
    FlightSnapshot snapshot_;
};

}  // namespace fl
