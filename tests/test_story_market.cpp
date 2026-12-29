// The story pilot at the dealers while somebody watches: the scene of the equipment dealer plays there and takes keys.
#include <algorithm>
#include <string>

#include "core/text.h"
#include "data/dealer.h"
#include "data/install.h"
#include "data/texts.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_market.h"

RE_TEST_DATA(data_story_pilot_buys_with_films) {
    using re::test::check;
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const fl::Catalog catalog = fl::load_catalog(install, texts);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.show_films(true);
    fl::PlayerState player = voyage.player();
    player.money = 300000;
    player.rank = 14;  // that of mission 8
    voyage.set_player(player);
    voyage.land("Ku03_01_base");

    fltest::Autopilot pilot(voyage);
    check(fltest::change_ship(pilot, catalog, fl::kHawk), "the ship is not bought");
    const auto mounted = [&](const std::string& item) {
        const auto& equipment = voyage.player().equipment;
        return std::count_if(equipment.begin(), equipment.end(),
                             [&](const fl::Mounted& m) { return fl::same_name(m.item, item); });
    };
    check(mounted(fl::kHawk.gun) == 6, "guns mounted: " + std::to_string(mounted(fl::kHawk.gun)));
    check(mounted(fl::kHawk.thruster) == 1, "no thruster");
    check(voyage.player().cargo.count("ge_s_repair_01") > 0, "no repair kits");
}
