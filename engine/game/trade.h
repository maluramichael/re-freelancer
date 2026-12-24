// The trader of a base: what it sells and what the player has in the hold, with buttons to buy and sell.
#pragma once
#include <string>
#include <vector>

#include "data/market.h"
#include "data/save.h"
#include "ui/painter.h"

namespace fl {

// How many units of which ware.
struct Deal {
    std::string nickname;
    int count = 0;
    int fresh = 0;  // of a dealer's sale: bought during this visit, so given back at the full price
};

// false if there is no money, no room or nothing to trade; then nothing changes.
bool buy(PlayerState& player, const std::vector<Ware>& market, const Deal& deal, int hold);
bool sell(PlayerState& player, const std::vector<Ware>& market, const Deal& deal);
// The room in the hold that commodities take.
int held_volume(const PlayerState& player, const std::vector<Ware>& market);

class Trade {
public:
    Trade(std::vector<Ware> market, int hold, bool german) : market_(std::move(market)), hold_(hold), german_(german) {}

    // Up and down choose a ware; plus and minus trade one unit, page up and down ten (Windows key codes).
    bool press(int code, PlayerState& player);
    // Of the picture, 0..1 from the top left. true if the point is inside the list.
    bool click(Point share, PlayerState& player);
    void draw(Painter& painter, const PlayerState& player) const;
    int chosen() const { return chosen_; }
    std::string item(const PlayerState& player) const;  // the ware of the chosen line, "" if there is none

private:
    std::vector<const Ware*> rows(const PlayerState& player) const;
    void trade(PlayerState& player, const std::string& nickname, int count);

    std::vector<Ware> market_;
    int hold_;
    bool german_;
    int chosen_ = 0;
};

}  // namespace fl
