// Runs a story mission: triggers wait for their conditions and then carry out their actions on a MissionWorld.
// What the words mean is partly assumed (docs/formate.md); anything not known is listed, never passed off as done.
#pragma once
#include <deque>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "data/mission.h"
#include "game/mission_world.h"

namespace fl {

class Archive;

enum class MissionOutcome { Running, Succeeded, Failed };

// Conditions, actions and orders of a mission that the runner cannot carry out, plus what its parser did not read.
std::set<std::string> mission_unhandled(const Mission& mission);

class MissionRunner {
public:
    // Triggers with InitState ACTIVE wait from the start.
    MissionRunner(Mission mission, MissionWorld& world);

    static bool knows_action(const std::string& name);

    // Something happened; it takes effect in the next step. May be called from inside a MissionWorld call.
    void post(MissionEvent event);
    void step(double seconds);
    // For a loaded game: only this trigger waits (the one a Save act named). false if there is none.
    bool resume(const std::string& trigger);
    // After a save point is read back with io(): a countdown (a timer that ends in the mission's failure) that the
    // save point's trigger arms starts anew, every other one stops.
    void reset_countdowns(const std::string& trigger);
    // How far the mission is, written or read back. Read throws std::runtime_error if it does not fit this mission.
    void io(Archive& a);

    MissionOutcome outcome() const { return outcome_; }
    int outcome_ids() const { return outcome_ids_; }  // the text that says why
    const Mission& mission() const { return mission_; }
    // The triggers waiting now, for logs and tests.
    std::vector<const MissionTrigger*> waiting() const;
    // The ships behind a name: a ship or solar itself, a formation, a label.
    std::vector<std::string> members(const std::string& name) const;
    // Met while running: words not known.
    const std::set<std::string>& unknown() const { return unknown_; }
    // Triggers that actions name and the mission file does not have (the story missions have a few).
    const std::set<std::string>& dangling() const { return dangling_; }
    // Acts the world turned down.
    const std::set<std::string>& not_done() const { return not_done_; }

private:
    enum class State { Idle, Waiting, Fired };
    // One condition of a waiting trigger: what it has counted so far.
    struct Watch {
        int count = 0;
        double held_since = -1;  // a distance that holds, since when; -1: it does not
        bool happened = false;   // its event came; Destroyed: the last one was lost
        void io(Archive& a);
    };
    struct Trigger {
        State state = State::Idle;
        double since = 0;
        long long fired_step = -1;
        std::vector<Watch> watches;
        void io(Archive& a);
    };
    struct Talk {
        const MissionDialog* dialog = nullptr;
        size_t line = 0;
        double ready = 0;  // when the line may be said
        bool speaking = false;
    };
    struct Life {
        bool alive = false;
        void io(Archive& a);
    };

    // A member that carries out one action.
    using Handler = void (MissionRunner::*)(const MissionCall&);
    static Handler handler_of(const std::string& name);  // nullptr for the ones that go to MissionWorld::act

    void build_groups();
    void add_to_group(const std::string& group, const std::string& ship);
    int trigger_index(const std::string& name) const;
    void arm(size_t at);
    std::vector<size_t> armed_by(size_t at) const;  // what its ActTrig acts name
    std::vector<bool> countdowns() const;
    void settle();
    bool ready(size_t at);
    void fire(size_t at);

    bool met(const MissionCall& condition, size_t at, Watch& watch);
    bool timer_met(const MissionCall& condition, size_t at) const;
    bool watch_met(const MissionCall& condition) const;
    bool any_left(const std::string& name) const;
    bool loss_counts(const MissionCall& condition, const MissionEvent& loss) const;
    bool distance_met(const MissionCall& condition, const std::string& system, Watch& watch) const;
    bool near_any(const MissionCall& condition) const;
    bool health_met(const MissionCall& condition) const;
    bool circle_met(const MissionCall& condition) const;
    bool vibe_met(const MissionCall& condition);
    bool tether_met(const MissionCall& condition, Watch& watch) const;
    void apply(const MissionEvent& event);
    void count(const MissionCall& condition, const MissionEvent& event, Watch& watch);
    bool matches(const MissionCall& condition, const MissionEvent& event) const;
    bool contains(const std::string& group, const std::string& name) const;

    void run(const MissionCall& action);
    void send_act(const MissionAct& act, const std::string& name);
    void activate(const MissionCall& action);
    void deactivate(const MissionCall& action);
    void finish(const MissionCall& action);
    void start_dialog(const MissionCall& action);
    void talk();
    void line_done(const std::string& line);
    void spawn_ship(const MissionCall& action);
    void spawn_formation(const MissionCall& action);
    void spawn_solar(const MissionCall& action);
    bool ship_spawn(const std::string& name, MissionSpawn& spawn);
    const MissionOrderList* order_list(const std::string& name);
    void spawn(const MissionSpawn& spawn);
    void destroy(const MissionCall& action);
    void give_orders(const MissionCall& action);
    void relocate(const MissionCall& action);
    void move_player(const MissionCall& action);
    void initial_player_place(const MissionCall& action);
    void set_attitudes(const MissionCall& action);
    void give_behavior(const MissionCall& action);
    void send_comm(const MissionCall& action);
    void ether_comm(const MissionCall& action);
    void show_objective(const MissionCall& action);
    void permit(MissionPermit::What what, const MissionCall& action);
    void permit_docking(const MissionCall& action);
    void permit_lanes(const MissionCall& action);

    Mission mission_;
    MissionWorld& world_;
    std::vector<Trigger> triggers_;
    std::map<std::string, std::vector<std::string>> groups_;  // formation and label to ships, lower-case keys
    std::map<std::string, Life> ships_;                       // every ship ever spawned, lower-case keys
    std::vector<Talk> talks_;
    std::deque<MissionEvent> events_;
    std::set<std::string> in_lane_;  // ships in a trade lane, lower case
    std::set<std::string> unknown_;
    std::set<std::string> dangling_;
    std::set<std::string> not_done_;
    std::map<std::pair<std::string, std::string>, float> vibes_;  // of, toward (lower-case): what the mission set
    MissionOutcome outcome_ = MissionOutcome::Running;
    int outcome_ids_ = 0;
    double time_ = 0;
    long long step_ = 0;
    bool showed_objective_ = false;  // the trigger that runs has made an objective current
};

}  // namespace fl
