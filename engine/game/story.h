// A story mission inside a flight: runs its triggers, carries out what they ask for on the flight, the fight, the bases
// and the radio, and tells the runner what happens there. The frame is in story.cpp, what the mission asks for in
// story_world.cpp, the bases, dialogs and keys in story_base.cpp, the screen in story_hud.cpp.
#pragma once
#include <deque>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/fuses.h"
#include "data/install.h"
#include "data/texts.h"
#include "data/voices.h"
#include "game/comm.h"
#include "game/fleet.h"
#include "game/flight_view.h"
#include "game/formation_way.h"
#include "game/landing_load.h"
#include "game/mission.h"
#include "game/scene_sound.h"
#include "game/scene_view.h"
#include "game/space_sound.h"
#include "ui/painter.h"

namespace fl {

class Archive;
class Voyage;

// The story missions in the order the game plays them; "" after the last.
std::string next_mission(const std::string& name);
// The rank a player has while that mission runs, the highest one of the story for "" (it is over). The original raises
// the rank by one at fixed steps of the story (content.dll 0x06f47a30, docs/original.md).
int rank_in_mission(const std::string& name);
// What the player has to gain in worth after the mission before, until the original offers this one; 0: it follows at
// once (content.dll 0x06ea5e10, docs/original.md).
int worth_before(const std::string& mission);

// A dialog window over the game; it stands still while one is open.
struct StoryPopup {
    std::string title, body;
};

// "missions\\m01a\\x.ini" as some mission files write it.
std::string plain_path(const std::string& path);

class Story : public MissionWorld {
public:
    // `voyage` owns this, `texts` must outlive it; without a mixer (nullptr) nothing is heard.
    // Throws std::runtime_error if the mission cannot be read.
    Story(Voyage& voyage, const Install& install, const Texts& texts, const std::string& mission, Mixer* mixer);
    const std::string& name() const { return name_; }
    const std::string& saved() const { return saved_; }  // the trigger of the last Save act, "" before the first
    // The whole mission as it was at the last Save act, as bytes for the save file; empty without one.
    const Bytes& state() const { return back_; }
    // Puts such a state back. false, and nothing changed, if it is not a whole state of this mission at `trigger`
    // written by this version. Throws std::runtime_error if it does not fit the mission's files: then half is read.
    bool load(const Bytes& state, const std::string& trigger);
    // For a save without a state: only that trigger waits, the ships and windows are gone.
    // false if the mission has no such trigger.
    bool restore(const std::string& trigger);
    std::string system_of(const std::string& trigger) const;  // where a trigger waits, "" if it does not say
    std::string start_system() const;  // where the player is when it begins, "" if the mission does not say
    std::string offer_system() const;  // to which it shows the way from the start on, "" if it shows none
    // The base the player begins on when the mission's first wait is for a base or a room, "" if it begins in space.
    // `room` is the room that wait names, "" if it names none.
    std::string start_base(std::string& room) const;
    // Makes the base a mission solar stands for a place to dock at and to launch from (the Osiris), if the mission has
    // one for it in this system.
    void open_dock(const std::string& base);
    Mixer* mixer() const { return mixer_; }
    float volume() const { return volume_; }
    // The mission is over for the game: its ships go and what it forbade is allowed again.
    void finish();
    void set_german(bool german) { german_ = german; }
    float music_volume() const { return music_volume_; }
    // What the scene that plays says about the music and the ambience of the room, nullptr without one.
    const RoomLevels* room_levels() const { return film_sound_ ? &film_sound_->room_levels() : nullptr; }
    const MissionMusic& music() const { return music_; }  // what it asks for in space
    void end_music() { music_ = {}; }                     // the system has its own back
    // 0..1: of the radio and the scenes, and of the music in the scenes.
    void set_volume(float sound, float music) {
        volume_ = sound;
        music_volume_ = music;
    }

    void take_over(Helm& helm);          // before the flight's tick: the player's formation
    void hear(const SpaceEvent& event);  // after it
    void tick();                         // one kTick, in flight and on bases
    // The player's ship is gone; true: the mission goes back to its save point, before the first one to its beginning.
    bool lost();
    // true if the whole mission of the last Save act (or of its beginning) is there to go back to; false after a load
    // from a save without a state.
    bool kept() const { return !back_.empty(); }

    bool paused() const { return !popups_.empty() || offering_ >= 0; }
    // paused, and nothing plays behind the window that could go on
    bool halted() const { return paused() && (offering_ < 0 || !film_); }
    bool press(int code);                    // true if the mission took the key
    bool click(Point share);                 // true if it took the click
    bool cancel();                           // Escape: closes a window
    void choose(const std::string& person);  // talks to somebody in the room
    // The player came into `system` (before the battle is cleared): who the mission waits for comes along.
    void leave_system(const std::string& system);
    std::vector<const MissionTrigger*> waiting_for_arrival(const std::string& system) const;
    bool saved_on_base() const;
    void draw(Painter& painter, const FlightView& view) const;
    // Only the window that halts the mission, if one is open.
    void draw_pause(Painter& painter) const {
        if (paused()) draw_window(painter);
    }

    // What the player can see.
    const std::string& objective() const { return objective_; }            // its nickname, "" before the first
    const std::string& objective_text() const { return objective_text_; }  // as the player reads it
    const MissionObjective* objective_data() const {
        return objective_ == path_.nickname ? &path_ : find_named(runner_.mission().objectives, objective_);
    }
    // The scene that plays in the room right now, nullptr for none. While it plays the mission stands still, and any
    // key or click skips it, except behind the window of an offer: there the keys answer the offer.
    SceneView* film() const { return film_.get(); }
    bool skip_film();  // false if none plays
    // The room script whose scene plays and under which of its names (action, offer, decision, accept, reject); only
    // while film() is one.
    const std::string& film_file() const { return scenes_[filmed_].file; }
    const std::string& film_part() const { return part_; }
    // The scripts that run beside the player (Act_AddAmbient). Appends those of this room; the scene points into
    // them.
    void draw_ambient(Scene& scene);
    // The one of that script while it plays, else nullptr.
    bool ambient_here() const;  // one belongs to the room the player stands in
    const SceneView* ambient(const std::string& file) const;
    // What the mission looks through in place of the flight's own camera (Act_CallThorn, Act_StaticCam); false:
    // nothing. It runs whether anybody watches or not, and the player cannot be hurt meanwhile.
    bool camera(StageCamera& out) const;
    bool skip_camera();                                          // false if the flight's own camera looks already
    const std::string& picked() const { return picked_; }        // the ship chosen
    const std::string& formation() const { return formation_; }  // the ship the player flies with
    std::vector<std::string> characters() const;                 // to talk to in this room
    const MissionRunner& runner() const { return runner_; }
    const Fleet& fleet() const { return fleet_; }
    const std::map<std::string, Vec3>& loot() const { return loot_; }  // lying about, by name in lower case

    void spawn(const MissionSpawn& spawn) override;
    void remove(const std::string& name, MissionRemoval removal) override;
    void give_orders(const std::string& ship, const MissionOrderList& orders) override;
    void place(const std::string& ship, const MissionPlace& place) override;
    void set_attitude(const std::string& of, const std::string& toward, float attitude) override;
    bool position(const std::string& name, Vec3& out) const override;
    bool player_in(const std::string& system) const override;
    float health(const std::string& name) const override;
    void say(const MissionComm& comm) override;
    void show_objective(const MissionObjective& objective, MissionObjectiveShown shown) override;
    void permit(const MissionPermit& permit) override;
    bool act(const MissionAct& act) override;

private:
    // A room script that is to be played.
    struct RoomScene {
        std::string file, base, room, relocate, start;
        std::string relocate_base;  // relocate_player names a base after the room: the scene ends on that base
        bool offer = false;
        bool autoplay = false;
        std::vector<std::string> people;  // [Char] npc: who is there to talk to
        void io(Archive& a);
    };

    // A script that runs beside the player in one room, until the mission takes it away.
    struct Ambient {
        std::string file, base, room;
        std::unique_ptr<SceneView> view;  // while the player stands there
        std::unique_ptr<SceneSound> sound;
        double length = 0;    // seconds until everything in it is over
        bool broken = false;  // it cannot be read
        void io(Archive& a);
    };

    void preload_landing();
    void keep();  // the mission as it is now is what a loss goes back to and what the save file holds
    // What tick() and the player can change; keep the list in step with the members.
    void io(Archive& a, std::uint32_t version);
    ShipState placed(const MissionSpawn& spawn) const;
    bool ship_act(const MissionAct& act);
    void protect(const MissionAct& act);
    bool orient(const MissionAct& act);
    bool light_fuse(const MissionAct& act);
    bool player_act(const MissionAct& act);
    bool maneuver_act(const MissionAct& act);
    bool path_act(const MissionAct& act);
    bool set_standing(const MissionAct& act);
    bool loot_act(const MissionAct& act);
    bool camera_act(const MissionAct& act);
    void play_camera(const MissionAct& act);
    bool anchor_of(const std::string& name, Mat4& out) const;  // where the object a camera script hangs on is
    void step_camera();
    void end_camera();
    void take_loot();
    // Index of the room script the person stands for that waits to be asked (no autoplay), -1 for none.
    int scene_of(const std::string& person) const;
    bool waited_for(const std::string& person) const;  // a trigger waits for a talk with them here
    void add_scene(const std::string& file);
    void remove_scene(const std::string& file);
    bool repeatable(const std::string& file) const;  // the mission adds it as "AddRTC = file, repeatable"
    void retire(size_t at);                          // played or answered: gone, unless it is repeatable
    void add_ambient(const std::string& file, const std::string& room, const std::string& base);
    void remove_ambient(const std::string& file);
    bool here(const Ambient& ambient) const;  // the player stands in its room
    void start(Ambient& ambient);
    void stop(Ambient& ambient);
    void step_ambient();
    void open_popup(int title, int body);
    void close_popup();
    void answer(bool accept);
    void play_scenes();
    // Plays the script the room script names under `part` (action, offer, decision, accept, reject); false if it names
    // none or it cannot be played.
    bool start_film(size_t at, const std::string& part);
    void end_film();
    void film_over();                       // it has run out or was skipped
    void make_offer(size_t at);             // the film of the offer, then the window
    void open_window(size_t at);            // Accept or Decline, the film of the decision behind it
    void conclude(size_t at, bool accept);  // the offer is answered
    bool window_waits() const;              // the window of an offer has only just opened and takes no answer yet
    void finish_scene(size_t at);
    void relocate_player(const RoomScene& scene);
    void watch_place();  // bases and rooms entered and left
    void place_docks();
    void hear_battle();
    void form_up();
    void break_formation();
    void pick_next();
    void post(MissionEvent::Type type, const std::string& a = "", const std::string& b = "", const std::string& c = "");
    const char* word(const char* english, const char* german) const { return german_ ? german : english; }
    void draw_ships(Painter& painter, const FlightView& view) const;
    void draw_window(Painter& painter) const;

    Voyage& voyage_;
    std::string name_;
    Install install_;
    const Texts& texts_;
    bool german_ = false;
    float volume_ = 1, music_volume_ = 1;
    Mixer* mixer_;
    Voices voices_;
    Comm comm_;
    FormationShapes shapes_;
    Fleet fleet_;
    Fuses fuses_;
    std::map<std::string, Vec3> solars_;  // by name in lower case
    // Solars with a base: the player can dock there. Put into the sector when it is the system they are in.
    struct Dock {
        std::string name, system, base;
        Vec3 place;
        void io(Archive& a);
    };
    std::vector<Dock> docks_;
    std::map<std::string, Vec3> loot_;    // what lies in space and can be picked up
    std::set<std::string> cargo_;         // what the player picked up, lower case
    std::map<std::string, Vec3> wrecks_;  // where ships blew up, by name in lower case
    std::vector<RoomScene> scenes_;
    // Since the player came into the room: the repeatable scripts that have played, and whether an offer was declined.
    // Neither one may start by itself again, nor the second offer the mission adds after a "no", before the next visit.
    // Not in io(): read back, they may play again.
    std::set<std::string> played_;
    bool refused_ = false;
    std::vector<Ambient> ambient_;
    MissionMusic music_;
    std::unique_ptr<SceneView> film_;  // not in io(): read back, the scene begins again
    std::unique_ptr<SceneSound> film_sound_;
    size_t filmed_ = 0;      // the scene it belongs to
    std::string part_;       // which of its scripts plays
    bool accepted_ = false;  // the answer whose film plays
    // The camera of the mission in flight, a script or one that stands; not in io(): a loss or a load ends it.
    std::unique_ptr<SceneRun> shot_;
    std::string shot_on_;  // whom the script hangs on
    std::unique_ptr<StageCamera> still_;
    std::deque<StoryPopup> popups_;
    int offering_ = -1;  // index of the scene whose offer is open
    std::string objective_, objective_text_;
    std::string picked_, formation_;
    std::vector<std::string> brought_;  // the ships that came through a gate with the player, for the arrival event
    FormationWay formation_way_;        // not saved: it is found anew
    bool leader_rode_ = false;
    MissionObjective path_;  // set by NNPath
    std::string saved_;      // the trigger to go back to
    Bytes back_;             // the mission as it was when it saved
    bool keep_due_ = false;  // it saved in this tick
    LandingLoad landing_load_;
    std::string land_;  // the base the mission puts the player on
    std::string docked_, room_;
    bool started_ = false;
    MissionRunner runner_;  // last: it works on the rest
};

}  // namespace fl
