// Reputation: what a kill does to the standing with made-up factions, then what the files say, then a kill in a flight.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>

#include "core/text.h"
#include "data/dealer.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/reputation.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/fleet.h"
#include "game/skirmish.h"
#include "game/story_kit.h"
#include "game/voyage.h"
#include "re/test.h"

using re::test::check;

namespace {
constexpr bool kEnglish = false;

bool nearby(float a, float b) {
    return std::fabs(a - b) < 1e-4f;
}

// A kills cost 0.1 at A, half of it also at B (friends), and C (an enemy of A) likes it by half.
fl::FactionBook made_up() {
    fl::FactionBook book;
    fl::Faction a, b, c;
    a.nickname = "a_grp";
    a.events = {{"object_destruction", -0.1f}, {"random_mission_success", 0.2f}};
    a.empathy = {{"b_grp", 0.5f}, {"c_grp", -0.5f}, {"a_grp", 1.0f}};
    a.toward = {{"a_grp", 0.9f}, {"c_grp", -0.65f}};
    b.nickname = "b_grp";
    c.nickname = "c_grp";
    book.groups = {{"a_grp", a}, {"b_grp", b}, {"c_grp", c}};
    return book;
}

}  // namespace

RE_TEST(reputation_kill_moves_the_group_and_those_who_feel_with_it) {
    const fl::FactionBook book = made_up();
    fl::Reputation rep = fl::start_reputation(book, "A_GRP");
    check(nearby(rep.of("a_grp"), 0.9f) && nearby(rep.of("c_grp"), -0.65f) && rep.of("b_grp") == 0,
          "the start is a group's row");
    check(rep.attitude("a_grp") == fl::Attitude::Friendly && rep.attitude("c_grp") == fl::Attitude::Hostile &&
              rep.attitude("b_grp") == fl::Attitude::Neutral,
          "friendly, hostile and neutral");
    check(fl::happen(book, rep, "a_grp", fl::kKill), "a kill of a known group counts");
    check(nearby(rep.of("a_grp"), 0.8f) && nearby(rep.of("b_grp"), -0.05f) && nearby(rep.of("c_grp"), -0.6f),
          "A loses 0.1, B 0.05, and C gains 0.05");
    check(rep.attitude("c_grp") == fl::Attitude::Hostile, "-0.6 is still hostile");
    fl::happen(book, rep, "a_grp", fl::kMissionDone);
    check(nearby(rep.of("a_grp"), 1.0f), "a done mission raises it, at most to 1");
    for (int i = 0; i < 40; ++i) fl::happen(book, rep, "a_grp", fl::kKill);
    check(nearby(rep.of("a_grp"), -1.0f) && rep.of("b_grp") >= -1 && rep.of("c_grp") <= 1,
          "standings stay within -1 and 1");
    const std::map<std::string, float> before = rep.standing;
    check(!fl::happen(book, rep, "nobody", fl::kKill) && !fl::happen(book, rep, "a_grp", "no_such_event") &&
              rep.standing == before,
          "an unknown group or event changes nothing");
    check(fl::attitude_of(-0.59f) == fl::Attitude::Neutral && fl::attitude_of(-0.6f) == fl::Attitude::Hostile &&
              fl::attitude_of(0.6f) == fl::Attitude::Friendly,
          "the thresholds are -0.6 and 0.6");
}

RE_TEST_DATA(data_factions_of_the_files) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::FactionBook book = fl::load_factions(install);
    check(book.groups.size() == 55, "55 groups in faction_prop.ini");
    int events = 0, rates = 0, rows = 0, kills_cost = 0, unlawful = 0;
    for (const auto& entry : book.groups) {
        const fl::Faction& group = entry.second;
        events += group.events.size() == 4;
        rates += group.empathy.size() == 54;
        rows += group.toward.size() == 55;
        const auto kill = group.events.find(fl::kKill);
        kills_cost += kill != group.events.end() && kill->second < 0;
        unlawful += !group.lawful;
    }
    re::test::progress("faction_empathy_rows", rates, 55);
    check(events == 55, "each group has four events (kill, mission done, failed, aborted)");
    check(rates == 55, "and 54 empathy rates, one for each other group");
    check(rows == 55, "initialworld.ini gives every group a row of 55 feelings");
    check(kills_cost == 55, "a kill costs standing in every group");
    check(unlawful == 25, "25 unlawful, 30 lawful groups");
    check(book.ship_group.size() >= 395, "ships of groups: faction_prop.ini names about 400 NPC ships");
    check(book.groups.at("li_n_grp").toward.at("fc_lr_grp") < -0.6f,
          "Liberty's navy and the pirates dislike each other");
    check(book.group_of_loadout("fc_lr_pi_fighter_loadout01") == "fc_lr_grp", "a pirate loadout has its group");
    check(book.group_of_loadout("li_p_li_fighter_loadout01") == "li_p_grp", "so has a police one");
    check(book.group_of_loadout("no_such_loadout").empty(), "an unknown loadout has none");
    std::printf("     %zu loadouts have a group\n", book.loadout_group.size());
    check(book.loadout_group.size() > 100, "over a hundred loadouts have a group");
    // The start: a Liberty citizen, friends with Liberty, an enemy of the pirates; a pirate kill moves it by the file's
    // number.
    fl::Reputation rep = fl::start_reputation(book, "li_n_grp");
    check(rep.attitude("li_p_grp") == fl::Attitude::Friendly && rep.attitude("fc_lr_grp") == fl::Attitude::Hostile,
          "friends with Liberty's police, enemies of the pirates");
    const float own = rep.of("fc_lr_grp"), kill = book.groups.at("fc_lr_grp").events.at(fl::kKill);
    fl::happen(book, rep, "fc_lr_grp", fl::kKill);
    check(nearby(rep.of("fc_lr_grp"), own + kill), "the pirates' own standing moves by the file's number");
    int moved = 0;
    for (const auto& rate : book.groups.at("fc_lr_grp").empathy) {
        const float expect =
            std::max(-1.0f, std::min(1.0f, book.groups.at("li_n_grp").toward.at(rate.first) + kill * rate.second));
        moved += nearby(rep.of(rate.first), expect) || rate.first == "fc_lr_grp";
    }
    check(moved == 54, "and every other group's by its empathy rate");
}

// The numbers of content.dll 0x06ec9530.
RE_TEST(standing_words_of_the_mission_files) {
    const auto of = [](const char* word) {
        fl::IniValue value;
        value.text = word;
        float standing = 9;
        return fl::standing_of(value, standing) ? standing : 9;
    };
    check(of("REP_HOSTILE_MAXIMUM") == -1 && of("REP_HOSTILE_THRESHOLD") == -0.6f, "hostile");
    check(of("REP_NEUTRAL_HOSTILE") == -0.2f && of("rep_neutral") == 0 && of("REP_NEUTRAL_FRIENDLY") == 0.2f,
          "neutral");
    check(of("REP_FRIEND_THRESHOLD") == 0.6f && of("REP_FRIEND_MAXIMUM") == 1, "friendly");
    check(of("-0.65") == -0.65f && of("REP_NONSENSE") == 9, "a number is one, another word is refused");
}

// SetRep holds at once and stays when the next mission follows without a free flight: M10 sets a word at its beginning
// and a number at its end, then M11 begins.
RE_TEST_DATA(data_standings_last_from_mission_to_mission) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    fl::PlayerState saved;
    voyage.on_save([&](const fl::PlayerState& state) { saved = state; });
    const auto standing = [&](const char* group) { return voyage.skirmish().reputation().of(group); };
    voyage.skirmish().reputation().standing["fc_bd_grp"] = 0;
    voyage.begin_mission("M10", nullptr);
    voyage.advance(1);
    check(standing("fc_bd_grp") == 0.6f, "REP_FRIEND_THRESHOLD, while the mission runs");
    voyage.resume_mission("M10", "mission_completed", nullptr);
    voyage.launch("Li04_01_base");
    check(standing("fc_n_grp") != -0.9f, "not yet");
    voyage.land("Li04_06_base");
    for (int i = 0; i < 100 && voyage.story()->name() != "M11"; ++i) voyage.advance(0.1);
    check(voyage.story()->name() == "M11", "M11 follows at once");
    check(standing("fc_n_grp") == -0.9f && standing("fc_bd_grp") == 0.6f, "with the standings of M10");
    check(saved.reputation["fc_n_grp"] == -0.9f, "which are in the save");
}

// EXE/NewPlayer.FL gives its own standings, not those of a citizen of Liberty: they are in place from the first
// moment and go into the first save.
RE_TEST_DATA(data_new_game_has_the_standings_of_the_file) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const std::map<std::string, float> file = fl::load_new_player(install).reputation;
    check(file.size() > 40 && nearby(file.at("li_n_grp"), 0.91f) && nearby(file.at("fc_ou_grp"), -0.65f),
          std::to_string(file.size()) + " standings, the Navy and the Outcasts among them");
    fl::Voyage voyage(install, texts, kEnglish);
    check(voyage.skirmish().reputation().standing == file, "the new game has them");
    fl::PlayerState saved;
    voyage.on_save([&](const fl::PlayerState& state) { saved = state; });
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    check(saved.reputation == file, "and saves them");
}

// A ship of a mission belongs to the faction its script names, not to the one its loadout suggests: the escort of M11
// flies a loadout of a gang that shoots at a new player, and turned on the player with the first kill.
RE_TEST_DATA(data_mission_ship_has_the_faction_of_the_script) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");
    fl::Skirmish& fight = voyage.skirmish();
    fight.join(voyage.space());
    fl::MissionNpc npc;
    npc.ship = "pi_fighter";
    npc.loadout = "fc_lr_pi_fighter_loadout01";
    npc.affiliation = "fc_or_grp";
    fl::MissionSpawn spawn;
    spawn.nickname = "escort";
    spawn.npc = &npc;
    const fl::FormationShapes shapes;
    fl::Fleet fleet(voyage.space(), fight, shapes);
    fleet.add(spawn, voyage.space().ship());
    check(fight.group_of(fleet.id("escort")) == "fc_or_grp", "the script's faction");
    check(fight.attitude(fleet.id("escort")) == fl::Attitude::Neutral, "which has nothing against a new player");
    // Late in the story the standing of an ally's faction is far down from the kills on the way. The ally stays one.
    fight.reputation().standing["fc_or_grp"] = -1;
    fl::ShipState ahead = voyage.space().ship();
    ahead.velocity = voyage.space().ship().velocity = {};
    ahead.throttle = voyage.space().ship().throttle = 0;
    ahead.position = ahead.position + fl::forward_of(ahead) * 500;
    const int pirate = fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", fl::kNeutral, ahead);
    fight.battle().heal(pirate, -1);
    constexpr bool kHostile = true;
    fight.battle().set_hostile(fight.player(), pirate, kHostile);
    fight.select_enemy();
    fight.hunt(true);
    for (int i = 0; i < 1200 && fight.battle().find(pirate)->alive; ++i) voyage.advance(0.1);
    fight.hunt(false);
    check(!fight.battle().find(pirate)->alive, "the pirate is shot down");
    check(!fight.battle().hostile(fleet.id("escort"), fight.player()), "and the escort does not turn on the player");
}

// A kill in a flight: a pirate at -0.59 is shot down by the player, which takes the group to -0.62, and its colleague,
// who was left neutral, turns on the player.
RE_TEST_DATA(data_voyage_kill_turns_the_group_hostile) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    fl::Skirmish& fight = voyage.skirmish();
    fight.join(voyage.space());
    check(fight.reputation().attitude("fc_lr_grp") == fl::Attitude::Hostile, "the pirates are hostile at the start");
    fight.reputation().standing["fc_lr_grp"] = -0.59f;
    fl::ShipState ahead = voyage.space().ship();
    ahead.velocity = {};
    ahead.throttle = 0;
    voyage.space().ship().velocity = {};
    voyage.space().ship().throttle = 0;
    const fl::Vec3 nose = fl::forward_of(ahead);
    ahead.position = ahead.position + nose * 500;
    const int victim = fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", fl::kNeutral, ahead);
    ahead.position = ahead.position + fl::Vec3{300, 0, 0};
    const int witness = fight.add("pi_fighter", "fc_lr_pi_fighter_loadout01", fl::kNeutral, ahead);
    fight.battle().heal(victim, -1);
    check(fight.group_of(victim) == "fc_lr_grp" && fight.attitude(witness) == fl::Attitude::Neutral,
          "both are pirates, and at -0.59 not hostile");
    check(!fight.battle().hostile(witness, fight.player()), "and not hostile to the player");
    // The player picks on the one ahead (its own view of it); the colleague is left alone.
    fight.battle().set_hostile(fight.player(), victim, true);
    fight.select_enemy();
    check(fight.target() == victim, "the pirate ahead is chosen");
    fight.hunt(true);
    for (int i = 0; i < 1200 && fight.battle().find(victim)->alive; ++i) voyage.advance(0.1);
    fight.hunt(false);
    const fl::Fighter* seen = fight.battle().find(victim);
    std::printf("     victim hull %.1f shield %.1f, shots %zu, distance %.0f\n", seen->hull, seen->shield,
                fight.battle().shots().size(), fl::length(seen->ship.position - voyage.space().ship().position));
    check(!fight.battle().find(victim)->alive, "the player shoots the pirate down");
    const float standing = fight.reputation().of("fc_lr_grp");
    const float cost = fight.factions().find("fc_lr_grp")->events.at(fl::kKill);
    std::printf("     pirate standing %.4f (kill costs %.4f)\n", standing, -cost);
    check(nearby(standing, -0.59f + cost), "the standing fell by the file's number");
    check(fight.attitude(witness) == fl::Attitude::Hostile, "so the pirates are hostile again");
    check(fight.battle().hostile(witness, fight.player()) && fight.battle().hostile(fight.player(), witness),
          "and the colleague counts the player as an enemy, and the player it");
}

// The base of the standings -0.6 and lower refuses, also the autopilot; gates stay open, and so does everything while
// a mission of the story runs.
RE_TEST_DATA(data_hostile_base_refuses_and_neutral_one_admits) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kEnglish);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    fl::Space& space = voyage.space();
    const int dock = space.sector().find_base("Li01_01_Base");
    const std::string faction = space.sector().things[static_cast<size_t>(dock)].object.faction;
    const auto asks = [&](int thing, float standing) {
        voyage.skirmish().reputation().standing[faction] = standing;
        for (int i = 0; i < 15; ++i) voyage.advance(0.1);  // the standings are looked at once a second
        space.select(thing);
        space.order(fl::Order::Dock);
        const bool taken = space.current_order() == fl::Order::Dock;
        space.order(fl::Order::None);
        return taken;
    };
    check(!asks(dock, -0.6f), "hostile: refused");
    check(asks(dock, -0.59f), "neutral: admitted");
    int gate = -1;
    for (size_t i = 0; i < space.sector().things.size(); ++i)
        if (!space.sector().things[i].object.goto_system.empty()) gate = static_cast<int>(i);
    check(gate >= 0, "New York has a gate or hole");
    for (const fl::Thing& thing : space.sector().things)
        if (!thing.object.goto_system.empty() && !thing.object.faction.empty())
            voyage.skirmish().reputation().standing[thing.object.faction] = -1;
    check(asks(gate, -1), "a gate takes everybody");
    voyage.skirmish().reputation().standing[faction] = -1;
    voyage.fly_to("Li01_01_Base");
    for (int i = 0; i < 30; ++i) voyage.advance(0.1);
    check(space.current_order() == fl::Order::None && !voyage.cancel(), "the autopilot gives up");
    voyage.begin_mission("M02", nullptr);
    voyage.launch("Li01_01_Base");
    for (int i = 0; i < 80; ++i) voyage.advance(0.1);
    check(asks(voyage.space().sector().find_base("Li01_01_Base"), -1), "not during a mission of the story");
}

// The refusal must not lock the player out of the story: where it waits for money, the base the story pilot works from
// (data_playthrough) takes the player with the standings the missions before leave behind. So does the last start after
// the story.
RE_TEST_DATA(data_bases_between_missions_stay_open) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    fl::Voyage voyage(install, texts, kEnglish);
    const fl::PlayerState new_game = voyage.carried();
    const auto admits = [&](const fl::PlayerState& player, const char* base, const std::string& when) {
        voyage.set_player(player);
        voyage.launch(base);
        for (int i = 0; i < 80; ++i) voyage.advance(0.1);
        fl::Space& space = voyage.space();
        space.select(space.sector().find_base(base));
        space.order(fl::Order::Dock);
        check(space.current_order() == fl::Order::Dock, std::string(base) + " admits " + when);
        space.order(fl::Order::None);
    };
    constexpr std::pair<const char*, const char*> kBetween[] = {
        {"M02", "Li01_02_Base"}, {"M03", "Li01_03_base"}, {"M04", "Li02_02_base"}, {"M05", "Br04_01_base"},
        {"M06", "Br04_01_base"}, {"M08", "Ku03_01_Base"}, {"M09", "Ku06_01_Base"}};
    for (const auto& [next, base] : kBetween)
        admits(fl::story_kit(install, new_game, catalog, next), base, std::string("before ") + next);
    fl::PlayerState after = fl::story_kit(install, new_game, catalog, "M13");
    fl::mission_standings(after, fl::load_mission(install, "M13"));
    after.done.emplace_back("M13");
    admits(after, "St01_01_Base", "after the story");
}
