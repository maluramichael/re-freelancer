#include <string>

#include "data/install.h"
#include "data/market.h"
#include "data/save.h"
#include "data/texts.h"
#include "game/trade.h"
#include "re/test.h"

namespace {

using re::test::check;

const std::vector<fl::Ware> shop = {{"gold", "Gold", 100, 1, true}, {"scrap", "Scrap", 10, 2, false}};

}  // namespace

RE_TEST(trading_needs_money_room_and_goods) {
    fl::PlayerState player;
    player.money = 350;
    check(!fl::buy(player, shop, {"scrap", 1}, 10), "a base does not sell what it only buys");
    check(fl::buy(player, shop, {"gold", 10}, 10) && player.money == 50, "buys what the money allows");
    check(player.cargo["gold"] == 3, "three units in the hold");
    check(!fl::buy(player, shop, {"gold", 1}, 10), "no money, no trade");
    player.money = 10000;
    check(fl::buy(player, shop, {"gold", 100}, 10) && player.cargo["gold"] == 10, "the hold is the limit");
    check(fl::sell(player, shop, {"gold", 100}) && !player.cargo.count("gold"), "sells what is there");
    check(!fl::sell(player, shop, {"gold", 1}), "nothing left to sell");
}

// common.dll 0x06265900: cut off, not rounded.
RE_TEST(a_price_at_a_base_is_cut_off) {
    check(fl::base_price(100, 0.896f) == 89 && fl::base_price(100, 1.5f) == 150, "89.6 is 89");
}

RE_TEST(a_save_comes_back_as_written) {
    fl::PlayerState player;
    player.money = 1234;
    player.base = "Li01_01_Base";
    player.cargo["commodity_gold"] = 7;
    player.hull = 0.25f;
    const std::string text = fl::player_text(player);
    const fl::PlayerState back = fl::parse_player(fl::Bytes(text.begin(), text.end()));
    check(back.money == 1234 && back.base == "Li01_01_Base", "money and base");
    check(back.cargo.at("commodity_gold") == 7, "cargo");
    check(back.hull == 0.25f, "damage");
}

RE_TEST_DATA(data_new_player_and_market_of_manhattan) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::PlayerState player = fl::load_new_player(install);
    check(player.money == 500 && player.ship == "ge_fighter", "the start of the original");
    int sold = 0;
    int priced = 0;
    for (const fl::Ware& ware : fl::load_market(install, fl::load_texts(install), "Li01_01_Base")) {
        sold += ware.sold;
        priced += ware.price > 0 && !ware.name.empty();
    }
    check(sold > 0 && priced > 20, std::to_string(sold) + " sold, " + std::to_string(priced) + " named and priced");
}
