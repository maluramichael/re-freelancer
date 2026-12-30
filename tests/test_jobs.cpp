// The job board: the rules with made-up tables, the offers of the game's own bases, and jobs flown to their end.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "core/archive.h"
#include "core/text.h"
#include "data/install.h"
#include "data/jobs.h"
#include "data/reputation.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/job_offer.h"
#include "game/nav_map.h"
#include "game/outfit.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "story_test.h"

using re::test::check;

namespace {

constexpr bool kGerman = false;

// Two ranks, a group that flies the first of them, and a tree with a fight for the easy half and a kill for the rest.
fl::JobBook made_up() {
    fl::JobBook book;
    book.pay = {{0.0f, 100.0f}, {1.0f, 200.0f}, {3.0f, 1000.0f}};
    book.formation_cost = {{0.1f, 0.2f, 0.4f, 0.8f}, {1, 2, 4, 8}};
    book.story = {0.1f, 0.2f, 5};
    fl::JobGroup foe;
    foe.lawful = false;
    foe.fighters = {{"ship", "loadout", "pilot", {1}}};
    book.groups = {{"us", {}}, {"them", foe}};
    book.nodes[2].children = {3, 4};
    book.nodes[2].decision = "assassinate_ship";
    book.nodes[3].low = 1;
    book.nodes[3].weight = 1;
    book.nodes[4].high = 1;
    book.nodes[4].flag = "pk_all_ships";
    book.nodes[4].weight = 1;
    return book;
}

struct Board {
    const fl::Install& install;
    const fl::Texts& texts;
    fl::JobBook book = fl::load_job_book(install);
    fl::FactionBook factions = fl::load_factions(install);
    fl::Reputation reputation = fl::start_reputation(factions, "li_n_grp");
    std::map<std::string, fl::Base> bases = fl::load_bases(install);

    std::vector<fl::JobOffer> offers(const std::string& name, const std::vector<std::string>& done,
                                     std::uint32_t seed) const {
        const fl::Base& base = bases.at(fl::lower(name));
        const fl::JobPlaces places = fl::load_job_places(install, texts, base.system);
        const fl::JobAsk ask{
            book, places, factions, reputation, texts, name, base.system, base.name, fl::story_difficulty(book, done)};
        return fl::make_offers(ask, fl::load_job_board(install, name), seed);
    }
};

}  // namespace

RE_TEST(job_pay_and_difficulty_follow_their_curves) {
    const fl::JobBook book = made_up();
    check(fl::on_curve(book.pay, -1) == 100 && fl::on_curve(book.pay, 0.5f) == 150 &&
              fl::on_curve(book.pay, 2) == 600 && fl::on_curve(book.pay, 9) == 1000,
          "straight between the points, flat outside");
    fl::Dice dice(7);
    for (int i = 0; i < 200; ++i) {
        const float hard = fl::roll_difficulty(0.1f, 0, 0.2f, dice);
        check(hard >= 0 && hard <= 0.2f, "inside the band of the base");
        const float reach = fl::roll_difficulty(1, 0, 100, dice);
        check(reach > 0.38f && reach < 2.57f, "not far from what suits the player");
    }
    check(fl::roll_difficulty(0.1f, 5, 9, dice) < 0, "a base far too hard offers nothing");
    check(fl::shown_difficulty(0.01f) == 1 && fl::shown_difficulty(0.900376f) == 13 && fl::shown_difficulty(100) == 43,
          "the number on the board");
}

RE_TEST(job_waves_cost_what_the_table_says) {
    const fl::JobBook book = made_up();
    fl::Dice dice(3);
    const fl::JobWave wave = fl::roll_wave(book, "them", 0.39f, dice);
    check(wave.rank == 1 && wave.count == 3, "the number of ships nearest to the difficulty");
    check(fl::roll_wave(book, "them", 3, dice).count == 0, "the group does not fly the rank for it");
    check(fl::roll_wave(book, "them", 0.05f, dice).count == 0, "less than one ship");
    check(fl::roll_wave(book, "nobody", 0.4f, dice).count == 0, "an unknown group");
}

RE_TEST(job_offers_come_from_who_likes_the_player) {
    const fl::JobBook book = made_up();
    fl::JobPlaces places;
    fl::JobZone zone;
    zone.nickname = "zone";
    zone.kind = "open";
    zone.middle = {1000, 0, 0};
    zone.radius = 10000;
    zone.lawful = false;
    places.zones.push_back(zone);
    fl::FactionBook factions;
    factions.groups["us"].toward = {{"them", -0.65f}, {"us", 0.9f}};
    factions.groups["them"].toward = {{"us", -0.65f}};
    fl::Reputation reputation;
    const fl::Texts texts;
    const fl::JobAsk ask{book, places, factions, reputation, texts, "base", "system", 0, 0.5f};
    const fl::JobBoardData board{3, 3, {{"us", 1, 0, 1}}};
    const std::vector<fl::JobOffer> offers = fl::make_offers(ask, board, 5);
    check(offers.size() == 3, "three offers");
    for (const fl::JobOffer& offer : offers)
        check(offer.group == "us" && offer.hostile == "them" && offer.kind == fl::JobKind::Ships && offer.pay > 100 &&
                  offer.pay < 200 && offer.has("pk_all_ships"),
              "against the enemy, in the easy half, paid by the curve");
    const std::vector<fl::JobOffer> again = fl::make_offers(ask, board, 5);
    check(again.size() == 3 && again[0].seed == offers[0].seed && again[2].pay == offers[2].pay,
          "the same seed, the same board");
    reputation.standing["us"] = -0.3f;
    check(fl::make_offers(ask, board, 5).empty(), "nothing for somebody they do not like");
    fl::Archive out;
    fl::JobOffer kept = offers[0], back;
    kept.io(out);
    fl::Archive in(fl::ByteView{out.bytes().data(), out.bytes().size()});
    back.io(in);
    check(in.at_end() && back.pay == kept.pay && back.flags == kept.flags && back.place.x == 1000, "written and read");
}

RE_TEST_DATA(data_job_groups_keep_their_fighters) {
    const fl::JobBook book = fl::load_job_book(fl::open_install(game_dir));
    size_t groups = 0, ships = 0;
    for (const auto& group : book.groups) {
        groups += group.second.fighters.empty() ? 0 : 1;
        ships += group.second.fighters.size();
    }
    const fl::JobGroup* navy = book.group("li_n_grp");
    check(navy && !navy->fighters.empty(), "the Liberty Navy flies fighters");
    if (!navy || navy->fighters.empty()) return;
    const fl::JobShip& first = navy->fighters.front();
    check(groups == 44 && ships == 353, "as many groups and fighters as npcships.ini and faction_prop.ini give");
    check(first.arch == "li_elite" && first.loadout == "li_n_li_elite_loadout01" && first.pilot == "pilot_military_med",
          "the navy's first fighter");
}

RE_TEST_DATA(data_job_boards_offer_jobs) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const Board board{install, texts};
    check(board.book.nodes.size() > 200 && board.book.solars.size() > 100 && board.book.loot.size() > 50 &&
              board.book.pay.size() == 23 && board.book.story.size() == 9,
          "the tables are read");
    std::vector<std::string> all;
    for (const char* name :
         {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06", "M07", "M08", "M09", "M10", "M11", "M12", "M13"})
        all.emplace_back(name);
    int kinds[3] = {}, loot = 0;
    for (const char* base :
         {"Li01_01_Base", "Li02_01_Base", "Br01_01_Base", "Ku01_01_Base", "Rh01_01_Base", "Iw01_02_Base"}) {
        for (std::uint32_t seed = 1; seed <= 8; ++seed) {
            const std::vector<fl::JobOffer> offers = board.offers(base, all, seed);
            check(!offers.empty(), std::string(base) + " offers jobs after the story");
            for (const fl::JobOffer& offer : offers) {
                ++kinds[static_cast<int>(offer.kind)];
                loot += offer.loot.empty() ? 0 : 1;
                check(offer.pay >= 1800 && !offer.headline.empty() && !offer.text.empty() && !offer.reward.empty() &&
                          !offer.failure.empty(),
                      "pay and words");
                check((offer.text + offer.headline + offer.reward).find('%') == std::string::npos,
                      "all filled in: " + offer.text);
                if (seed == 1)
                    std::printf("     %s %s -> %s, D %.3f, %d cr, %zu solars, loot %s\n     %s\n     %s\n", base,
                                offer.group.c_str(), offer.hostile.c_str(), offer.difficulty, offer.pay,
                                offer.solars.size(), offer.loot.c_str(), offer.headline.c_str(), offer.text.c_str());
            }
        }
    }
    std::printf("     %d solars, %d bounties, %d fights, %d with loot\n", kinds[0], kinds[1], kinds[2], loot);
    check(kinds[0] && kinds[1] && kinds[2] && loot, "all kinds of job turn up");
}

namespace {

std::vector<std::string> whole_story() {
    std::vector<std::string> all;
    for (std::string name = "M01a"; !name.empty(); name = fl::next_mission(name)) all.push_back(name);
    return all;
}

// In the bar of Manhattan after the story, in a ship that wins.
void go_to_bar(const fl::Install& install, const fl::Texts& texts, fl::Voyage& voyage,
               const std::string& base = "Li01_01_Base") {
    fltest::buy_ship(install, texts, voyage, fl::kHawk);
    fl::PlayerState player = voyage.player();
    player.done = whole_story();
    voyage.set_player(player);
    voyage.launch(base);
    voyage.land(base);
    voyage.enter_room("Bar");
}

// Flies a job with what a player has: F2 to the waypoint, the guns, the tractor beam, the autopilot home.
void fly_job(fl::Voyage& voyage, double longest) {
    constexpr int kTractor = 'B';
    if (!voyage.docked().empty()) voyage.press(re::kVkReturn);
    if (!voyage.docked().empty()) voyage.fly_to(voyage.docked());
    double pressed = 0, since = 0;
    std::string said;
    for (double time = 0; time < longest && voyage.job(); time += 0.1) {
        const fl::Job::Phase phase = voyage.job()->phase();
        if (voyage.job()->objective() != said) {
            said = voyage.job()->objective();
            std::printf("     %.0f s: %s\n", time, said.c_str());
            since = time;
        }
        if (std::fmod(time - since + 0.05, 8) < 0.1 && time - since > 1 && time - since < 50)
            fltest::picture_of(voyage, "job-" + voyage.job()->offer().zone + "-" +
                                           std::to_string(static_cast<int>(phase)) + "-" +
                                           std::to_string(static_cast<int>(time - since)));
        const bool back = phase == fl::Job::Phase::Return;
        voyage.skirmish().hunt(!back);
        if (back && time - pressed > 5) {
            pressed = time;
            voyage.fly_to(voyage.job()->offer().base);
        }
        if (!back && time - pressed > 1) {
            pressed = time;
            if (!voyage.skirmish().fighting() && voyage.space().current_order() == fl::Order::None) {
                voyage.space().select(voyage.space().sector().find(fl::kWaypoint));
                voyage.press(re::kVkF2);
                voyage.release(re::kVkF2);
            }
            if (phase == fl::Job::Phase::Loot) voyage.press(kTractor);
        }
        voyage.advance(0.1);
    }
}

// Takes the first offer that `wanted` likes, landing again until there is one.
template <class Wanted>
bool take_offer(fl::Voyage& voyage, Wanted wanted) {
    for (int landing = 0; landing < 60; ++landing) {
        fl::JobBoard* board = voyage.board();
        for (size_t i = 0; board && i < board->offers().size(); ++i) {
            if (!wanted(board->offers()[i])) continue;
            board->choose(static_cast<int>(i));
            fltest::picture_of(voyage, "board-" + voyage.docked() + "-" + board->offers()[i].zone);
            voyage.press(re::kVkSpace);
            return voyage.job() != nullptr;
        }
        voyage.pay(1);  // the boards differ by what the player has
        voyage.land(std::string(voyage.docked()));
        voyage.enter_room("Bar");
    }
    return false;
}

template <class Wanted>
void work(const std::string& game_dir, const std::string& base, Wanted wanted) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    go_to_bar(install, texts, voyage, base);
    const bool taken = take_offer(voyage, wanted);
    check(taken, "an offer of the kind is on the board and is taken");
    if (!taken) return;
    const fl::JobOffer offer = voyage.job()->offer();
    std::printf("     %s\n     %s, %zu solars, %s\n", offer.text.c_str(), offer.hostile.c_str(), offer.solars.size(),
                offer.zone.c_str());
    const int money = voyage.player().money;
    const float standing = voyage.skirmish().reputation().of(offer.group);
    fly_job(voyage, 1500);
    check(!voyage.job() && voyage.losses() == 0, "flown to its end");
    check(voyage.player().money == money + offer.pay, "paid what the board said: " + voyage.notice());
    check(voyage.skirmish().reputation().of(offer.group) >= standing, "the client thinks better of the player");
}

}  // namespace

RE_TEST_DATA(data_job_kill_all_ships) {
    work(game_dir, "Li01_01_Base", [](const fl::JobOffer& offer) { return offer.kind == fl::JobKind::Ships; });
}

RE_TEST_DATA(data_job_bounty) {
    work(game_dir, "Li01_01_Base", [](const fl::JobOffer& offer) {
        return offer.kind == fl::JobKind::Assassinate && offer.loot.empty() && offer.has("target_spawns_at_pre_battle");
    });
}

RE_TEST_DATA(data_job_bring_back_the_cargo) {
    work(game_dir, "Li01_01_Base", [](const fl::JobOffer& offer) { return offer.has("bring_back_loot"); });
}

RE_TEST_DATA(data_job_destroy_a_station) {
    work(game_dir, "Ku01_01_Base", [](const fl::JobOffer& offer) {
        return offer.kind == fl::JobKind::Solars && offer.has("pk_big_solar") && !offer.solars.empty() &&
               offer.solars.front().pilot.rfind("pilot_rm_solar_", 0) == 0;  // somebody mans its turrets
    });
}

RE_TEST_DATA(data_job_refused_aborted_and_saved) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    go_to_bar(install, texts, voyage);
    fl::PlayerState file;
    voyage.on_save([&](const fl::PlayerState& state) { file = state; });
    check(voyage.board() && voyage.board()->offers().size() >= 2, "a board with offers");
    check(voyage.accept_job(), "one is taken");
    const fl::JobOffer offer = voyage.job()->offer();
    check(!voyage.accept_job() && voyage.notice() == texts.name(1840), "a second one is refused in the game's words");
    const std::string text = fl::player_text(file);
    const fl::PlayerState loaded = fl::parse_player(fl::Bytes(text.begin(), text.end()));
    fl::Voyage again(install, texts, kGerman);
    again.set_player(loaded);
    again.launch(loaded.base);
    again.land(loaded.base);
    check(again.job() && again.job()->offer().text == offer.text && again.job()->offer().pay == offer.pay,
          "the job is there after a load");
    check(std::fabs(again.skirmish().reputation().of("fc_x_grp") - voyage.skirmish().reputation().of("fc_x_grp")) <
                  1e-4f &&
              !loaded.reputation.empty(),
          "and the reputation");
    const float before = voyage.skirmish().reputation().of(offer.group);
    voyage.abort_job();
    check(!voyage.job() && file.job.empty(), "given back, the save has none");
    check(voyage.skirmish().reputation().of(offer.group) <= before, "the client does not like that");
}

RE_TEST_DATA(data_job_lost_with_the_ship) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    go_to_bar(install, texts, voyage);
    check(voyage.accept_job(), "taken");
    const fl::JobOffer offer = voyage.job()->offer();
    const int money = voyage.player().money;
    const float before = voyage.skirmish().reputation().of(offer.group);
    voyage.press(re::kVkReturn);
    for (int i = 0; i < 20; ++i) voyage.advance(0.1);
    check(voyage.docked().empty() && voyage.space().sector().find(fl::kWaypoint) >= 0, "in space with a waypoint");
    voyage.skirmish().join(voyage.space());
    fltest::lose_ship(voyage);
    check(!voyage.job() && voyage.notice() == offer.failure, "the job is lost: " + voyage.notice());
    check(voyage.player().money == money && voyage.skirmish().reputation().of(offer.group) <= before, "and unpaid");
    check(voyage.space().sector().find(fl::kWaypoint) < 0, "the waypoint is gone");
}

// Kits are bought, used up for good, and a lost ship comes back with the autosave of its launch.
RE_TEST_DATA(data_kits_are_used_up_and_a_loss_loads_the_launch) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    fl::PlayerState player = voyage.player();
    player.done = whole_story();
    player.money = 10000;
    voyage.set_player(player);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    const std::vector<fl::GearOffer> offers = fl::load_gear_offers(install, catalog, "Li01_01_Base");
    fl::PlayerState shopper = player;
    shopper.cargo.erase("ge_s_repair_01");  // a new pilot comes with the ten the ship carries
    check(fl::buy_gear(shopper, catalog, offers, {"ge_s_repair_01", 5}) == fl::Refusal::None, "kits are for sale");
    check(shopper.money == 10000 - 5 * 200, "at 200 a piece");
    voyage.set_player(shopper);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.press(re::kVkReturn);
    for (int i = 0; i < 20; ++i) voyage.advance(0.1);
    voyage.skirmish().join(voyage.space());
    const int ship = voyage.skirmish().player();
    const auto held = [&] { return voyage.player().cargo.at("ge_s_repair_01"); };
    voyage.skirmish().battle().heal(ship, -0.5f);
    voyage.press('G');
    const int left = held();
    check(left < 5 && voyage.skirmish().kits().repairs == left, "used kits leave the hold");
    voyage.land("Li01_01_Base");
    check(held() == left && voyage.skirmish().kits().repairs == left, "a base does not fill them up");
    voyage.press(re::kVkReturn);
    for (int i = 0; i < 20; ++i) voyage.advance(0.1);
    voyage.skirmish().join(voyage.space());
    voyage.skirmish().battle().heal(voyage.skirmish().player(), -0.5f);
    voyage.press('G');
    check(held() < left, "used again");
    fltest::lose_ship(voyage);
    check(held() == left, "the loss goes back to the launch");
    voyage.press(re::kVkReturn);
    for (int i = 0; i < 20; ++i) voyage.advance(0.1);
    voyage.skirmish().join(voyage.space());
    check(voyage.skirmish().kits().repairs == left, "and so does the ship");
}

// Behind the last mission: the story is gone, the save goes on without one, bases, bar and board are open.
RE_TEST_DATA(data_free_play_after_the_story) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    fl::PlayerState player = voyage.player();
    player.done = whole_story();
    player.done.pop_back();
    voyage.set_player(player);
    fl::PlayerState file;
    voyage.on_save([&](const fl::PlayerState& state) { file = state; });
    // The last scene of M13: into the bar of Manhattan, the film, and out of it.
    voyage.resume_mission("M13", "enter_bar", nullptr);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.enter_room("Bar");
    check(!voyage.accept_job(), "no job beside a mission of the story");
    const int money = voyage.player().money;
    for (int i = 0; i < 6000 && voyage.story(); ++i) {
        if (voyage.story()->paused()) voyage.press(re::kVkReturn);
        if (i % 50 == 49) voyage.enter_room(i % 100 == 99 ? "Bar" : "Cityscape");
        voyage.advance(0.1);
    }
    check(voyage.player().money == money + 20000, "the pay of the end");
    check(!voyage.story(), "the story is over");
    check(file.done.size() == whole_story().size() && file.mission.empty() && file.state.empty(), "and saved as done");
    check(std::fabs(voyage.skirmish().reputation().of("li_n_grp") - 0.91f) < 1e-4f &&
              voyage.skirmish().reputation().of("rh_n_grp") == 0,
          "the groups feel as the last mission says");
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    fl::Voyage again(install, texts, kGerman);
    const std::string text = fl::player_text(file);
    again.set_player(fl::parse_player(fl::Bytes(text.begin(), text.end())));
    again.launch(file.base);
    again.land(file.base);
    again.enter_room("Bar");
    check(again.board() && !again.board()->offers().empty() && again.accept_job(), "loaded, a job can be taken");
}

RE_TEST(story_worth_counts_ship_equipment_and_wares) {
    fl::Catalog catalog;
    catalog.hulls["ship"].price = 1000;
    catalog.gear["gun"].price = 200;
    catalog.gear["water"].price = 30;
    catalog.gear["water"].stacks = true;
    fl::PlayerState player;
    player.money = 500;
    player.ship = "ship";
    player.equipment = {{"gun", "hpweapon01"}, {"unknown", ""}};
    player.cargo = {{"gun", 2}, {"water", 3}};
    check(fl::player_worth(player, catalog) == 500 + 800 + 3 * 60 + 90, "money, hull, equipment and wares");
    player.worth_due = 9000;
    const std::string text = fl::player_text(player);
    check(fl::parse_player(fl::Bytes(text.begin(), text.end())).worth_due == 9000, "what waits is in the save");
}

// Between two missions: the board is open, and the next one begins once the player is worth enough and has no job.
RE_TEST_DATA(data_story_waits_for_money) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    fl::PlayerState player = voyage.player();
    player.done = {"M01a", "M01b"};
    voyage.set_player(player);
    player.worth_due = voyage.worth() + 3500;
    voyage.set_player(player);
    fl::PlayerState file;
    voyage.on_save([&](const fl::PlayerState& state) { file = state; });
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.enter_room("Bar");
    voyage.advance(0.1);
    check(!voyage.story() && file.worth_due == player.worth_due && file.mission.empty(), "it waits, and is saved so");
    check(voyage.accept_job(), "a job is taken");
    voyage.pay(3500);
    voyage.advance(0.1);
    check(!voyage.story(), "not beside a job");
    const std::string text = fl::player_text(file);
    fl::Voyage again(install, texts, kGerman);
    again.load(fl::parse_player(fl::Bytes(text.begin(), text.end())), nullptr);
    check(!again.story() && again.job() && again.player().worth_due == player.worth_due, "loaded, it still waits");
    voyage.abort_job();
    voyage.advance(0.1);
    check(voyage.story() && voyage.story()->name() == "M02", "then M02 begins");
    check(voyage.player().worth_due == 0 && voyage.player().rank == 3 && file.mission == "M02", "and is saved");
}

// The third mission as the second: not one credit early.
RE_TEST_DATA(data_story_third_mission_waits_for_its_worth) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    fl::PlayerState player = voyage.player();
    player.done = {"M01a", "M01b", "M02"};
    voyage.set_player(player);
    player.worth_due = voyage.worth() + fl::worth_before("M03");
    voyage.set_player(player);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.pay(fl::worth_before("M03") - 1);
    voyage.advance(0.1);
    check(!voyage.story(), "one credit short");
    voyage.pay(1);
    voyage.advance(0.1);
    check(voyage.story() && voyage.story()->name() == "M03", "then M03 begins");
}

// After the story the rank follows the worth, by the table of the game, and never falls.
RE_TEST_DATA(data_story_rank_in_free_play_follows_the_worth) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    check(fl::rank_for_worth(catalog, 125225) == 16 && fl::rank_for_worth(catalog, 149153) == 17 &&
              fl::rank_for_worth(catalog, 177493) == 19,
          "the steps of PTough.ini");
    fl::Voyage voyage(install, texts, kGerman);
    fl::PlayerState player = voyage.player();
    player.done = whole_story();
    player.rank = fl::rank_in_mission("");
    voyage.set_player(player);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.advance(0.1);
    check(voyage.player().rank == 18, "a new ship is worth less, the rank stays");
    voyage.pay(1000000);
    voyage.advance(0.1);
    check(voyage.player().rank == fl::rank_for_worth(catalog, voyage.worth()) && voyage.player().rank > 30,
          "rich, so of a high rank");
}

// The same way as a jump gate: chosen, F3, and out of the hole that belongs to it.
RE_TEST_DATA(data_jump_hole_leads_to_its_system) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_to_Li03_hole");
    const int hole = voyage.space().sector().find("Li01_to_Li03_hole");
    check(hole >= 0 && fl::place_kind(voyage.space().sector().things[static_cast<size_t>(hole)]) == fl::PlaceKind::Hole,
          "a jump hole, not a gate");
    voyage.space().select(hole);
    voyage.press(re::kVkF3);
    for (int i = 0; i < 1200 && fl::same_name(voyage.space().sector().system, "Li01"); ++i) voyage.advance(0.1);
    check(fl::same_name(voyage.space().sector().system, "Li03"), "through it into " + voyage.space().sector().system);
    const int out = voyage.space().sector().find("Li03_to_Li01_hole");
    check(out >= 0 && fl::length(voyage.space().sector().things[static_cast<size_t>(out)].object.position -
                                 voyage.space().ship().position) < 5000,
          "out of the hole on the other side");
}
