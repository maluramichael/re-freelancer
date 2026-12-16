// What a base trades: the commodities of goods.ini with the price factor the base has in market_commodities.ini.
#pragma once
#include <string>
#include <vector>

#include "data/install.h"
#include "data/texts.h"

namespace fl {

struct Ware {
    std::string nickname;  // lower case
    std::string name;
    int price = 0;      // of one unit, buying and selling
    int volume = 1;     // of one unit in the hold
    bool sold = false;  // the base sells it; otherwise it only buys it
};

// Every commodity of the game, priced for this base.
std::vector<Ware> load_market(const Install& install, const Texts& texts, const std::string& base);

}  // namespace fl
