// The equipment dealer and the ship dealer of a base: a list screen of our own design in the manner of the trader's.
// The equipment dealer has two lists, what the base offers and what the ship has (hardpoints, then the hold); the ship
// dealer has the ships on offer and the details of the chosen one.
#pragma once
#include <string>
#include <vector>

#include "data/dealer.h"
#include "data/save.h"
#include "game/outfit.h"
#include "ui/painter.h"

namespace fl {

class Dealer {
public:
    enum class Kind { Equipment, Ships };
    struct Stock {
        Kind kind = Kind::Equipment;
        std::vector<GearOffer> gear;
        std::vector<ShipOffer> ships;
    };

    // The catalog must live as long as the dealer.
    Dealer(const Catalog& catalog, Stock stock, bool german)
        : catalog_(catalog), stock_(std::move(stock)), german_(german) {}

    // Up and down choose, Tab changes the list; plus buys (a launcher goes on a hardpoint of the ship from the hold),
    // minus sells (a piece on a hardpoint goes to the hold); page up and down do ten (Windows key codes).
    bool press(int code, PlayerState& player);
    // Of the picture, 0..1 from the top left. true if the point is inside a list.
    bool click(Point share, PlayerState& player);
    void draw(Painter& painter, const PlayerState& player) const;
    int chosen() const { return chosen_[active_]; }
    std::string item(const PlayerState& player) const;  // what the chosen line of the list in use is, "" if empty
    Kind kind() const { return stock_.kind; }
    const std::string& message() const { return message_; }  // why the last thing did not work, "" if it did

private:
    enum class Source { Offer, Inside, Slot, Hold };
    struct Line {
        Source source = Source::Offer;
        std::string item, hardpoint, name, value, count;
        bool dim = false;
    };
    std::vector<Line> lines(int list, const PlayerState& player) const;
    std::vector<Line> offer_lines(const PlayerState& player) const;
    std::vector<Line> ship_offer_lines(const PlayerState& player) const;
    std::vector<Line> ship_lines(const PlayerState& player) const;
    std::string name_of(const std::string& item) const;
    void act(PlayerState& player, const Line& line, int amount);
    Refusal buy(PlayerState& player, const std::string& item, int count);
    Refusal sell(PlayerState& player, const std::string& item, int count);
    const char* title_of(int list) const;
    void draw_list(Painter& painter, int list, const PlayerState& player) const;
    void draw_details(Painter& painter, const PlayerState& player) const;

    const Catalog& catalog_;
    Stock stock_;
    bool german_;
    int active_ = 0;
    int chosen_[2] = {0, 0};
    std::map<std::string, int> fresh_;  // bought during this visit
    std::string message_;
};

}  // namespace fl
