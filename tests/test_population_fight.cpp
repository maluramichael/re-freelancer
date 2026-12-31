// The ships around the player outside the missions fight by the standings of their factions.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/reputation.h"
#include "data/texts.h"
#include "game/population.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_test.h"

namespace {

using re::test::check;

constexpr bool kGerman = false;
constexpr const char* kRogues = "fc_lr_grp";
constexpr fl::Vec3 kJerseyDebris{-44666, 0, -60261};  // Li01: rogues, xenos, junkers and bounty hunters

// A new game with traffic, launched from Manhattan. The player's hull holds, whoever shoots at it.
struct Patrol {
    fl::Install install;
    fl::Texts texts;
    fl::Voyage voyage;

    explicit Patrol(const std::string& game_dir)
        : install(fl::open_install(game_dir)), texts(fl::load_texts(install)), voyage(install, texts, kGerman) {
        voyage.launch("Li01_01_Base");
        voyage.populate(true);
        fly(10);
        voyage.space().hold();
        stand_at(voyage.space().ship().position);
    }

    fl::Skirmish& fight() { return voyage.skirmish(); }
    int player() { return fight().player(); }

    void fly(double seconds) {
        const int steps = static_cast<int>(std::lround(seconds * 10));
        for (int i = 0; i < steps; ++i) {
            voyage.advance(0.1);
            if (player()) fight().battle().protect(player(), 1);
        }
    }

    void stand_at(fl::Vec3 at) {
        fl::ShipState ship = voyage.space().ship();
        ship.position = at;
        ship.velocity = {};
        ship.throttle = 0;
        voyage.space().put(ship);
    }

    std::map<int, const fl::Fighter*> others() {
        std::map<int, const fl::Fighter*> ships;
        for (const auto& entry : fight().battle().fighters())
            if (entry.first != player() && entry.second.alive) ships[entry.first] = &entry.second;
        return ships;
    }

    // Flies until a ship of a group with this attitude is there, 0 if none comes.
    int wait_for(fl::Attitude attitude) {
        for (int second = 0; second < 600; ++second) {
            for (const auto& ship : others())
                if (fight().attitude(ship.first) == attitude) return ship.first;
            fly(1);
        }
        return 0;
    }

    // The autopilot goes for this ship, whatever it thinks of the player, until `done`; the ship is as good as dead.
    template <class Done>
    bool attack(int victim, Done done) {
        fight().hunt(true);
        for (int step = 0; step < 3000 && !done(); ++step) {
            const fl::Fighter* ship = fight().battle().find(victim);
            if (!ship) break;
            if (fl::length(ship->ship.position - voyage.space().ship().position) > 800)
                stand_at(ship->ship.position + fl::Vec3{0, 0, 500});
            fight().battle().set_hostile(player(), victim, true);
            fight().battle().heal(victim, -1);
            fly(0.1);
        }
        fight().hunt(false);
        return done();
    }
};

RE_TEST_DATA(data_population_pirates_attack_and_police_does_not) {
    Patrol patrol(game_dir);
    std::set<std::string> met, attackers;
    bool as_the_standing_says = true, hit = false;
    const auto watch = [&](int seconds) {
        for (int second = 0; second < seconds; ++second) {
            patrol.fly(1);
            for (const auto& ship : patrol.others()) {
                const std::string group = patrol.fight().group_of(ship.first);
                met.insert(group);
                const bool hostile = patrol.fight().battle().hostile(ship.first, patrol.player());
                as_the_standing_says =
                    as_the_standing_says && hostile == (patrol.fight().attitude(ship.first) == fl::Attitude::Hostile);
                const fl::Orders& orders = ship.second->orders;
                if (orders.task == fl::Task::Attack && orders.other == patrol.player()) attackers.insert(group);
            }
            const fl::Fighter* own = patrol.fight().battle().find(patrol.player());
            hit = hit || (own && own->shield < own->spec.shield.capacity);
        }
    };
    watch(120);
    check(met.count("li_n_grp") + met.count("li_p_grp") > 0, "navy or police near Manhattan");
    check(attackers.empty() && !hit, "nobody there attacks a new player");
    patrol.stand_at(kJerseyDebris);
    watch(180);
    std::string names;
    for (const std::string& group : attackers) names += " " + group;
    std::printf("     met %zu groups, attacked by%s\n", met.size(), names.c_str());
    check(attackers.count(kRogues) > 0 && hit, "the rogues of the debris field do, and hit");
    check(std::none_of(attackers.begin(), attackers.end(),
                       [&](const std::string& group) {
                           return patrol.fight().reputation().attitude(group) != fl::Attitude::Hostile;
                       }),
          "nobody else does");
    check(as_the_standing_says, "every ship stands to the player as its faction");
    fltest::picture_of(patrol.voyage, "traffic-attacks");
}

RE_TEST_DATA(data_population_turns_after_a_hit) {
    Patrol patrol(game_dir);
    const int victim = patrol.wait_for(fl::Attitude::Friendly);
    check(victim != 0, "a friend near Manhattan");
    if (!victim) return;
    fl::Skirmish& fight = patrol.fight();
    const auto hostile = [&](int ship) { return fight.battle().hostile(ship, patrol.player()); };
    check(!hostile(victim), "it leaves the player alone");
    const std::map<std::string, float> before = fight.reputation().standing;
    check(patrol.attack(victim, [&] { return hostile(victim) || !fight.battle().find(victim); }), "a hit turns it");
    patrol.fly(3);
    size_t turned = 0, calm = 0;
    for (const auto& ship : patrol.others())
        if (fight.attitude(ship.first) != fl::Attitude::Hostile) ++(hostile(ship.first) ? turned : calm);
    std::printf("     %zu ships turned, %zu did not\n", turned, calm);
    check(turned > 0, "for longer than the next look at the standing");
    if (fight.battle().find(victim)) check(fight.reputation().standing == before, "a hit alone costs no standing");
}

// What two hostile wings do to each other in the debris field, in words that are the same for the same fight.
std::string wing_fight(const std::string& game_dir) {
    Patrol patrol(game_dir);
    patrol.fight().reputation().standing.clear();  // the player is nobody's enemy and only looks on
    patrol.stand_at(kJerseyDebris);
    std::string story;
    size_t lines = 0;
    std::set<int> hurt;
    for (int second = 0; second < 600 && lines < 6; ++second) {
        patrol.fly(1);
        const auto ships = patrol.others();
        for (const auto& ship : ships) {
            const fl::Orders& orders = ship.second->orders;
            if (orders.task != fl::Task::Attack || !ships.count(orders.other)) continue;
            const fl::Fighter& target = *ships.at(orders.other);
            const float left = target.hull + target.shield;
            if (left >= target.spec.hull + target.spec.shield.capacity || !hurt.insert(orders.other).second) continue;
            const std::string one = patrol.fight().group_of(ship.first), other = patrol.fight().group_of(orders.other);
            const fl::Faction* faction = patrol.fight().factions().find(one);
            check(faction && faction->toward.at(other) <= -0.6f, one + " hates " + other);
            story += std::to_string(second) + " s: " + one + " hurts " + other + " to " + std::to_string(left) + "; ";
            ++lines;
        }
    }
    return story;
}

RE_TEST_DATA(data_population_two_enemy_wings_fight) {
    const std::string story = wing_fight(game_dir);
    std::printf("     %s\n", story.c_str());
    check(!story.empty(), "two wings that hate each other fight");
    check(story == wing_fight(game_dir), "the same way in the same flight");
}

RE_TEST_DATA(data_population_kill_moves_the_standing) {
    Patrol patrol(game_dir);
    fl::Skirmish& fight = patrol.fight();
    fight.reputation().standing[kRogues] = -0.59f;
    patrol.stand_at(kJerseyDebris);
    int victim = 0;
    for (int second = 0; second < 600 && !victim; ++second) {
        patrol.fly(1);
        for (const auto& ship : patrol.others())
            if (fight.group_of(ship.first) == kRogues) victim = ship.first;
    }
    check(victim != 0 && !fight.battle().hostile(victim, patrol.player()),
          "at -0.59 the rogues leave the player alone");
    if (!victim) return;
    fl::Reputation expected = fight.reputation();
    fl::happen(fight.factions(), expected, kRogues, fl::kKill);
    const std::map<std::string, float> before = fight.reputation().standing;
    check(patrol.attack(victim, [&] { return fight.reputation().standing != before; }), "the player destroys one");
    check(fight.reputation().standing == expected.standing, "by what the files say, for its friends and enemies too");
    std::printf("     rogues %.3f\n", fight.reputation().of(kRogues));
    check(fight.reputation().attitude(kRogues) == fl::Attitude::Hostile, "now they are enemies");
    const int next = patrol.wait_for(fl::Attitude::Hostile);
    patrol.fly(1.1);
    check(next && (!fight.battle().find(next) || fight.battle().hostile(next, patrol.player())),
          "and the next one attacks");
}

// A freighter that leads does not stop to fight: it flew out of sight, and its fighters vanished in the middle of it.
RE_TEST_DATA(data_population_nobody_vanishes_from_a_fight) {
    Patrol patrol(game_dir);
    patrol.stand_at(kJerseyDebris);
    std::map<int, bool> fighting;  // close to the player and unhurt, a second ago
    size_t vanished = 0, seen = 0;
    for (int second = 0; second < 300; ++second) {
        patrol.fly(1);
        const auto ships = patrol.others();
        for (const auto& before : fighting) vanished += before.second && !ships.count(before.first);
        fighting.clear();
        for (const auto& ship : ships) {
            const fl::Fighter& own = *ship.second;
            const float away = fl::length(own.ship.position - patrol.voyage.space().ship().position);
            fighting[ship.first] =
                own.orders.task == fl::Task::Attack && away < 1500 && own.hull >= own.spec.hull && own.shield > 0;
            seen += fighting[ship.first];
        }
    }
    check(seen > 0, "ships fight close to the player");
    check(vanished == 0, "none of them is taken away");
}

RE_TEST_DATA(data_population_a_full_fight_gets_no_reinforcement) {
    constexpr size_t kMostOfTheField = 4;  // max_battle_size of the zones there
    Patrol patrol(game_dir);
    patrol.stand_at(kJerseyDebris);
    std::set<int> joined, known;
    int full = 0, came = 0;
    for (int second = 0; second < 600; ++second) {
        patrol.fly(1);
        bool fighting = false;
        for (const auto& ship : patrol.others()) {
            const bool fresh = known.insert(ship.first).second;
            if (fresh && full > 1) ++came;  // the engine has seen it for a second as well
            if (!patrol.fight().battle().hostile(ship.first, patrol.player())) continue;
            if (fl::length(ship.second->ship.position - patrol.voyage.space().ship().position) > 2500) continue;
            fighting = true;
            joined.insert(ship.first);
        }
        if (!fighting) joined.clear();
        full = joined.size() >= kMostOfTheField ? full + 1 : 0;
        if (full > 60) break;
    }
    check(full > 60, "a fight of four or more goes on for a minute");
    check(came == 0, "and nobody new comes");
}

}  // namespace
