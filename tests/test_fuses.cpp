// The fuses of the game data: their times, and what of them is seen on a station that goes up.
#include <algorithm>
#include <cmath>
#include <string>

#include "data/combat_data.h"
#include "data/fuses.h"
#include "data/install.h"
#include "game/battle.h"
#include "game/battle_view.h"
#include "re/test.h"

using re::test::check;

RE_TEST_DATA(data_fuses_ignite_each_other) {
    const fl::Fuses fuses = fl::load_fuses(fl::open_install(game_dir));
    check(fuses.size() > 150, std::to_string(fuses.size()) + " fuses");
    const auto found = fuses.find("freeport7_main_fuse1");
    check(found != fuses.end(), "the one of Freeport 7");
    if (found == fuses.end()) return;
    const fl::Fuse& fuse = found->second;
    check(fuse.death && fuse.lifetime == 9, "ends the station after 9 seconds");
    // It ignites freeport7_main_fuse, 30 seconds long, with a lifetime of 1.
    const auto early = std::count_if(fuse.effects.begin(), fuse.effects.end(),
                                     [](const fl::FuseEffect& effect) { return effect.at < 1; });
    check(early > 60, std::to_string(early) + " effects in the first second");
    check(std::is_sorted(fuse.effects.begin(), fuse.effects.end(),
                         [](const fl::FuseEffect& a, const fl::FuseEffect& b) { return a.at < b.at; }),
          "in the order of time");
    size_t most = 0;
    for (const auto& entry : fuses) most = std::max(most, entry.second.effects.size());
    check(most < 200,
          "fuses that ignite each other in a circle burn once: " + std::to_string(most) + " effects at most");
}

// Freeport 7 breaks apart piece by piece under its explosions, it does not just vanish.
RE_TEST_DATA(data_a_station_burns_down) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Fuses fuses = fl::load_fuses(install);
    fl::Armory armory(install);
    fl::ShipSpec spec;
    check(armory.solar_spec("freeport7", "freeport7", spec), "the station can be shot at");
    fl::Battle battle;
    fl::BattleView view(install);
    const int id = battle.add(spec, 0, {});
    battle.fly_outside(id);
    const auto pieces = [&] {
        fl::Scene scene;
        view.draw(scene, battle, 0);
        return std::count_if(scene.draws.begin(), scene.draws.end(), [](const fl::Draw& d) { return !d.backdrop; });
    };
    const auto pass = [&](double seconds) {
        const long ticks = std::lround(seconds / fl::kTick);
        for (long tick = 0; tick < ticks; ++tick) view.update(battle, {});
    };
    const auto whole = pieces();
    view.burn(id, fuses.at("freeport7_main_fuse1"));
    pass(1);
    check(view.effects_alive() > 5, std::to_string(view.effects_alive()) + " effects after a second");
    pass(3.5);
    const auto half = pieces();
    pass(4.4);
    const auto last = pieces();
    check(half < whole && last < half && last > 0,
          "draws: " + std::to_string(whole) + ", " + std::to_string(half) + ", " + std::to_string(last));
    battle.remove(id);
    check(view.effects_alive() > 0, "the explosions outlast the station");
    pass(60);
    check(view.effects_alive() == 0, "and end");
}
