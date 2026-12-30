// The mission runner on a mission of our own, written as text INI. Needs no game data.
#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "data/mission.h"
#include "game/mission.h"
#include "re/test.h"

namespace {

using re::test::check;
using Type = fl::MissionEvent::Type;

constexpr char kErrand[] = R"(
[Mission]
reward = 100
[NPC]
nickname = courier
affiliation = guild
npc_ship_arch = small_ship
[MsnShip]
nickname = friend
NPC = courier
position = 0, 0, 0
[MsnShip]
nickname = thief1
NPC = courier
label = thieves
[MsnShip]
nickname = thief2
NPC = courier
label = thieves
[MsnFormation]
nickname = gang
formation = wedge
position = 500, 0, 0
ship = thief1
ship = thief2
[MsnSolar]
nickname = depot
archetype = crate_store
position = 9000, 0, 0
[ObjList]
nickname = run_away
GotoVec = goto, 100, 200, 300, 50, true
GotoShip = goto_cruise, Player, 750, true
StayInRange = friend, 900
StayInRange = 1, 2, 3, 400
Delay = 4
[Dialog]
nickname = chat
line = friend, Player, line_one
line = friend, Player, line_two, 2
[NNObjective]
nickname = find_depot
state = HIDDEN
type = navmarker, Home, 7, 8, 9000, 0, 0
[Trigger]
nickname = begin
InitState = ACTIVE
Cnd_True = no_params
Act_SpawnShip = friend, run_away
Act_SpawnSolar = depot
Act_SetVibe = friend, Player, REP_FRIEND_MAXIMUM
Act_SetVibeLblToShip = thieves, Player, REP_HOSTILE_MAXIMUM
Act_StartDialog = chat
Act_ActTrig = talked
[Trigger]
nickname = talked
Cnd_CommComplete = line_two
Act_SetNNObj = find_depot
Act_PlayerCanDock = false, depot
Act_PlayMusic = calm, none, none, cue, 2.5, true
Act_NagDistLeaving = friend, Player, 500
Act_ActTrig = arrive
Act_ActTrig = dawdle
[Trigger]
nickname = dawdle
Cnd_DistShip = outside, Player, depot, 100, 30, TICK_AWAY
Act_ChangeState = FAIL, 11
[Trigger]
nickname = arrive
Cnd_DistVec = inside, Player, 9000, 0, 0, 200
Act_DeactTrig = dawdle
Act_SpawnFormation = gang
Act_GiveObjList = thieves, run_away
Act_ActTrig = first_down
Act_ActTrig = all_down
Act_ActTrig = scratched
[Trigger]
nickname = scratched
Cnd_ProjHit = depot, 3, thieves
Act_AdjHealth = depot, -0.5
Act_ActTrig = weak
[Trigger]
nickname = weak
Cnd_HealthDec = depot, 0.6
Act_SendComm = friend, Player, line_weak
[Trigger]
nickname = first_down
Cnd_Destroyed = thieves, 1, EXPLODE
Act_ActTrig = still_waiting
[Trigger]
nickname = still_waiting
Cnd_WatchTrigger = all_down, ON
Act_SendComm = friend, Player, line_one_left
[Trigger]
nickname = all_down
Cnd_Destroyed = thieves, -1
Act_Destroy = friend, SILENT
Act_ActTrig = pause
[Trigger]
nickname = pause
Cnd_Timer = 3
Act_ChangeState = SUCCEED
)";

struct Notebook : fl::MissionWorld {
    std::map<std::string, fl::Vec3> places = {{"Player", {0, 0, 0}}};
    std::map<std::string, float> healths;
    std::map<std::string, float> attitudes;  // "of>toward"
    std::map<std::string, size_t> orders;
    std::vector<std::string> said, gone, objectives, acts;
    std::vector<fl::MissionPermit> permits;
    std::vector<fl::MissionSpawn> spawns;
    std::vector<fl::MissionAct> music;

    void spawn(const fl::MissionSpawn& spawn) override {
        spawns.push_back(spawn);
        places[spawn.nickname] = spawn.place.position;
    }
    void remove(const std::string& name, fl::MissionRemoval) override {
        gone.push_back(name);
        places.erase(name);
    }
    void give_orders(const std::string& ship, const fl::MissionOrderList& list) override {
        orders[ship] += list.orders.size();
    }
    void place(const std::string& ship, const fl::MissionPlace& place) override { places[ship] = place.position; }
    void set_attitude(const std::string& of, const std::string& toward, float attitude) override {
        attitudes[of + ">" + toward] = attitude;
    }
    bool position(const std::string& name, fl::Vec3& out) const override {
        const auto found = places.find(name);
        if (found == places.end()) return false;
        out = found->second;
        return true;
    }
    float health(const std::string& name) const override {
        const auto found = healths.find(name);
        return found == healths.end() ? 1.0f : found->second;
    }
    void say(const fl::MissionComm& comm) override { said.push_back(comm.line); }
    void show_objective(const fl::MissionObjective& objective, fl::MissionObjectiveShown) override {
        objectives.push_back(objective.nickname);
    }
    void permit(const fl::MissionPermit& permit) override { permits.push_back(permit); }
    bool act(const fl::MissionAct& act) override {
        if (act.kind == fl::MissionActKind::AdjHealth)
            healths[act.target] = health(act.target) + fl::number(act.args[0]);
        acts.push_back(act.target);
        if (act.kind == fl::MissionActKind::Music) music.push_back(act);
        return act.kind != fl::MissionActKind::NagLeaving;  // nobody nags in this world
    }
    bool heard(const std::string& line) const { return std::find(said.begin(), said.end(), line) != said.end(); }
};

fl::Mission mission_of(const std::string& text) {
    return fl::parse_mission(fl::parse_ini(fl::Bytes(text.begin(), text.end())));
}

void seconds(fl::MissionRunner& runner, int count) {
    for (int i = 0; i < count * 10; ++i) runner.step(0.1);
}

void done(fl::MissionRunner& runner, const std::string& line) {
    runner.post({Type::CommDone, line, "", ""});
    runner.step(0.1);
}

}  // namespace

RE_TEST(mission_text_is_parsed) {
    const fl::Mission mission = mission_of(kErrand);
    check(mission.unknown.empty() && fl::mission_unhandled(mission).empty(), "nothing left over");
    check(mission.reward == 100 && mission.triggers.size() == 10 && mission.ships.size() == 3, "counts");
    const fl::MissionOrderList* list = fl::find_named(mission.order_lists, "RUN_AWAY");
    check(list && list->orders.size() == 5, "five orders, found ignoring case");
    if (!list || list->orders.size() != 5) return;
    check(list->orders[0].points.size() == 1 && list->orders[0].points[0].z == 300 && list->orders[0].range == 50,
          "goto a point");
    check(list->orders[1].target == "Player" && list->orders[1].range == 750, "goto a ship");
    check(list->orders[2].target == "friend" && list->orders[2].range == 900, "stay near a ship");
    check(list->orders[3].points.size() == 1 && list->orders[3].range == 400, "stay near a point");
}

RE_TEST(mission_play_music_reaches_the_world) {
    Notebook world;
    fl::MissionRunner runner(mission_of(kErrand), world);
    runner.step(0.1);
    done(runner, "line_one");
    seconds(runner, 3);
    check(world.music.empty(), "not before its trigger fires");
    done(runner, "line_two");
    check(world.music.size() == 1, "once");
    if (world.music.size() != 1) return;
    const std::vector<fl::IniValue>& args = world.music[0].args;
    check(args.size() == 6 && args[0].text == "calm" && args[3].text == "cue" && fl::number(args[4]) == 2.5f,
          "with all it says");
    check(!runner.not_done().count("Act_PlayMusic"), "and is not listed as left undone");
}

RE_TEST(mission_runs_from_the_start_to_success) {
    Notebook world;
    fl::MissionRunner runner(mission_of(kErrand), world);
    runner.step(0.1);
    check(world.spawns.size() == 2 && world.orders.empty(), "a ship and a solar; orders come with the spawn");
    check(!world.spawns.empty() && world.spawns[0].orders && world.spawns[0].npc, "with orders and pilot");
    check(world.attitudes["friend>Player"] == 1.0f && world.attitudes["thief2>Player"] == -1.0f,
          "attitudes, also for ships not there yet");
    check(world.said == std::vector<std::string>{"line_one"}, "the dialog starts with its first line");
    done(runner, "line_one");
    seconds(runner, 1);
    check(world.said.size() == 1, "the second line waits its two seconds");
    seconds(runner, 2);
    check(world.heard("line_two"), "then it comes");
    done(runner, "line_two");
    check(world.objectives == std::vector<std::string>{"find_depot"}, "objective");
    check(world.permits.size() == 1 && !world.permits[0].allowed && world.permits[0].except.size() == 1, "docking");
    check(runner.not_done() == std::set<std::string>{"Act_NagDistLeaving"}, "what the world turns down is listed");

    seconds(runner, 20);
    world.places["Player"] = {9000, 0, 100};
    seconds(runner, 30);
    check(runner.outcome() == fl::MissionOutcome::Running, "arriving stops the clock against dawdling");
    check(world.spawns.size() == 4 && world.spawns[3].formation && world.spawns[3].slot == 1, "the formation");
    check(world.orders["thief1"] == 5 && world.orders["thief2"] == 5, "orders reach all ships of a label");

    for (int i = 0; i < 3; ++i) runner.post({Type::Hit, "depot", "thief1", ""});
    seconds(runner, 1);
    check(world.heard("line_weak"), "three hits, half the health, the warning");

    runner.post({Type::Destroyed, "thief1", "Player", ""});
    seconds(runner, 1);
    check(world.heard("line_one_left"), "one down while the other trigger still waits");
    runner.post({Type::Destroyed, "thief2", "Player", ""});
    seconds(runner, 1);
    check(world.gone == std::vector<std::string>{"friend"}, "Destroy takes the ship out");
    check(runner.outcome() == fl::MissionOutcome::Running, "the last timer still runs");
    seconds(runner, 3);
    check(runner.outcome() == fl::MissionOutcome::Succeeded, "succeeded");
    check(runner.unknown().empty(), "nothing unknown");
}

RE_TEST(mission_fails_resumes_and_lists_what_it_does_not_know) {
    Notebook world;
    fl::MissionRunner runner(mission_of(kErrand), world);
    check(!runner.resume("no_such_trigger") && runner.resume("talked"), "resume at a saved trigger");
    world.places["depot"] = {9000, 0, 0};
    done(runner, "line_two");
    seconds(runner, 40);
    check(runner.outcome() == fl::MissionOutcome::Failed && runner.outcome_ids() == 11, "too long outside");

    const fl::Mission leash = mission_of(R"(
[Trigger]
nickname = leash
InitState = ACTIVE
Cnd_DistShip = outside, Player, depot, 100, 30
Act_ChangeState = FAIL, 12
)");
    fl::MissionRunner held(leash, world);
    seconds(held, 20);
    check(held.outcome() == fl::MissionOutcome::Running, "seconds without TICK_AWAY count too");
    seconds(held, 15);
    check(held.outcome_ids() == 12, "outside for thirty seconds");

    const char* const strange = R"(
[Trigger]
nickname = odd
InitState = ACTIVE
Cnd_True = no_params
Act_Teleport = friend
Act_ActTrig = never
[Trigger]
nickname = never
Cnd_MoonIsFull = yes
Act_ChangeState = SUCCEED
[ObjList]
nickname = odd_orders
Dance = twice
[Gadget]
nickname = thing
)";
    const fl::Mission mission = mission_of(strange);
    const std::set<std::string> listed = fl::mission_unhandled(mission);
    check(listed == std::set<std::string>{"Act_Teleport", "Cnd_MoonIsFull", "[Gadget]", "order Dance"},
          "all four kinds of the unknown are listed");
    Notebook other;
    fl::MissionRunner odd(mission, other);
    seconds(odd, 1);
    check(odd.outcome() == fl::MissionOutcome::Running, "an unknown condition never holds");
    check(odd.unknown().count("Act_Teleport") == 1 && odd.unknown().count("Cnd_MoonIsFull") == 1, "listed at run");
}

namespace {

constexpr char kTrip[] = R"(
[Trigger]
nickname = begin
InitState = ACTIVE
Cnd_True = no_params
Act_ActTrig = left
Act_ActTrig = arrived
Act_ActTrig = jumped
Act_ActTrig = no_job
Act_ActTrig = has_job
[Trigger]
nickname = left
Cnd_PlayerLaunch = no_params
Act_ActTrig = from_elsewhere
[Trigger]
nickname = from_elsewhere
Cnd_SystemEnter = Li02, Li09
Act_ChangeState = FAIL, 1
[Trigger]
nickname = arrived
Cnd_SystemEnter = Li02, Li01
Act_ActTrig = end
[Trigger]
nickname = jumped
Cnd_JumpInComplete = Li02
Act_ActTrig = end
[Trigger]
nickname = no_job
Cnd_HasMsn = no
Act_ActTrig = end
[Trigger]
nickname = has_job
Cnd_HasMsn = yes
Act_ChangeState = FAIL, 2
[Trigger]
nickname = end
Cnd_WatchTrigger = jumped, COMPLETE
Cnd_WatchTrigger = arrived, COMPLETE
Cnd_WatchTrigger = no_job, COMPLETE
Act_ChangeState = SUCCEED
)";

}  // namespace

RE_TEST(mission_log_entry_leaves_the_objective_of_its_trigger) {
    const fl::Mission mission = mission_of(R"(
[Mission]
[NNObjective]
nickname = shield
[NNObjective]
nickname = shield_log
[NNObjective]
nickname = blank
[Trigger]
nickname = both
InitState = ACTIVE
Cnd_True = no_params
Act_SetNNObj = shield
Act_SetNNObj = shield_log, OBJECTIVE_HISTORY
[Trigger]
nickname = later
InitState = ACTIVE
Cnd_Timer = 1
Act_SetNNObj = blank, OBJECTIVE_HISTORY
)");
    Notebook world;
    fl::MissionRunner runner(mission, world);
    runner.step(0.1);
    check(world.objectives == std::vector<std::string>{"shield"}, "the entry is not shown over the objective");
    seconds(runner, 2);
    check(world.objectives == std::vector<std::string>{"shield", "blank"}, "on its own it reaches the world");
}

RE_TEST(mission_waits_for_a_launch_a_jump_and_a_job) {
    const fl::Mission mission = mission_of(kTrip);
    check(fl::mission_unhandled(mission).empty(), "all of it is known");
    Notebook world;
    fl::MissionRunner runner(mission, world);
    runner.step(0.1);
    check(runner.outcome() == fl::MissionOutcome::Running, "waits for the trip");
    runner.post({Type::PlayerLaunched, "", "", ""});
    runner.post({Type::PlayerSystemEnter, "Li02", "Li01", ""});
    runner.post({Type::JumpDone, "Li02", "", ""});
    runner.step(0.1);
    runner.step(0.1);
    check(runner.outcome() == fl::MissionOutcome::Succeeded, "launch, jump and no job: succeeded, not failed");
}

namespace {

// Three ships, and one trigger per kind of loss that says its line when it fires.
std::string losses(const std::string& more) {
    const std::string text = R"(
[Mission]
[NPC]
nickname = npc
[MsnShip]
nickname = one
NPC = npc
label = wing
[MsnShip]
nickname = two
NPC = npc
label = wing
[MsnShip]
nickname = three
NPC = npc
label = wing
[Trigger]
nickname = begin
InitState = ACTIVE
Cnd_True = no_params
Act_SpawnShip = one
Act_SpawnShip = two
Act_SpawnShip = three
)";
    return text + more;
}

std::string on_loss(const std::string& line, const std::string& values) {
    return "[Trigger]\nnickname = " + line + "\nInitState = ACTIVE\nCnd_Destroyed = " + values +
           "\nAct_SendComm = one, Player, " + line + "\n";
}

}  // namespace

RE_TEST(mission_counts_the_kind_of_loss_a_trigger_asks_for) {
    const std::string text = losses(on_loss("explode", "wing, 1, EXPLODE") + on_loss("silent", "wing, 1, silent") +
                                    on_loss("all", "wing, 2, ALL") + on_loss("space", "wing, 2, ALL_IGNORE_LANDING") +
                                    on_loss("plain", "wing, 2") + on_loss("hunter", "wing, 1, ALL, Player"));
    Notebook world;
    fl::MissionRunner runner(mission_of(text), world);
    runner.step(0.1);
    runner.post({Type::Destroyed, "one", "", fl::kSilentLoss});
    runner.step(0.1);
    check(world.said == std::vector<std::string>{"silent"}, "a ship that vanished is no explosion");
    runner.post({Type::Destroyed, "two", "Player", ""});
    runner.step(0.1);
    check(world.heard("explode") && world.heard("hunter"), "an explosion, by the player");
    check(world.heard("all") && world.heard("space") && world.heard("plain"), "both kinds count for the others");

    Notebook base;
    base.places.erase("Player");
    fl::MissionRunner landed(mission_of(text), base);
    landed.step(0.1);
    for (const char* ship : {"one", "two"}) landed.post({Type::Destroyed, ship, "", fl::kSilentLoss});
    landed.step(0.1);
    check(base.heard("all") && base.heard("silent"), "on a base ALL and SILENT count");
    check(!base.heard("space") && !base.heard("plain"), "ALL_IGNORE_LANDING does not, nor a line without a kind");
}

RE_TEST(mission_waits_for_the_last_loss_of_the_kind) {
    const std::string text = losses(on_loss("explode", "wing, -1, EXPLODE") + on_loss("plain", "wing") +
                                    "[Trigger]\nnickname = late\nInitState = ACTIVE\nCnd_Timer = 2\n"
                                    "Act_ActTrig = after\n[Trigger]\nnickname = after\n"
                                    "Cnd_Destroyed = wing, -1\nAct_SendComm = one, Player, after\n");
    Notebook world;
    fl::MissionRunner runner(mission_of(text), world);
    runner.step(0.1);
    runner.post({Type::Destroyed, "one", "", ""});
    runner.post({Type::Destroyed, "two", "", ""});
    runner.step(0.1);
    check(world.said.empty(), "one is left");
    runner.post({Type::Destroyed, "three", "", fl::kSilentLoss});
    runner.step(0.1);
    check(world.said == std::vector<std::string>{"plain"}, "the last one did not explode");
    seconds(runner, 3);
    check(!world.heard("after"), "losses before the trigger waited do not count");

    Notebook other;
    fl::MissionRunner destroyed(mission_of(text + "[Trigger]\nnickname = away\nInitState = ACTIVE\nCnd_Timer = 1\n"
                                                  "Act_Destroy = wing, SILENT\n"),
                                other);
    seconds(destroyed, 2);
    check(other.said == std::vector<std::string>{"plain"}, "Act_Destroy SILENT is such a loss too");
}

RE_TEST(mission_clock_runs_on_a_base) {
    Notebook world;
    world.places.erase("Player");
    fl::MissionRunner runner(mission_of("[Trigger]\nnickname = wait\nInitState = ACTIVE\nCnd_Timer = 3\n"
                                        "Act_ChangeState = SUCCEED\n"),
                             world);
    seconds(runner, 2);
    check(runner.outcome() == fl::MissionOutcome::Running, "three seconds are not over");
    seconds(runner, 2);
    check(runner.outcome() == fl::MissionOutcome::Succeeded, "the time passes there as well");
}
