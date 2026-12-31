// What a base has open in the room the player stands in: the bar, the trader, the dealers and the repair of the hull.

#include <cstdio>
#include <stdexcept>

#include "core/text.h"
#include "game/outfit.h"
#include "game/voyage.h"

namespace fl {

std::array<int, 3> Voyage::choice() const {
    return {visit_ ? visit_->chosen() : 0, talk_ ? talk_->chosen() : -1,
            trade_    ? trade_->chosen()
            : dealer_ ? dealer_->chosen()
                      : 0};
}

void Voyage::close_counter() {
    trade_.reset();
    talk_.reset();
    board_.reset();
    dealer_.reset();
}

void Voyage::open_counter() {
    close_counter();
    offer_repair();
    if (visit_ && same_name(visit_->place(), "Bar")) open_bar();
    if (visit_ && same_name(visit_->place(), "Equipment")) open_dealer(Dealer::Kind::Equipment);
    if (visit_ && same_name(visit_->place(), "ShipDealer")) open_dealer(Dealer::Kind::Ships);
    if (!visit_ || !same_name(visit_->place(), "Trader")) return;
    try {
        const int hold = load_flight_stats(install_, player_.ship, "msn_playerloadout").hold;
        trade_ = std::make_unique<Trade>(load_market(install_, texts_, docked_), hold, german_);
    } catch (const std::exception& error) {
        std::printf("trader of %s: %s\n", docked_.c_str(), error.what());
    }
}

void Voyage::open_dealer(Dealer::Kind kind) {
    try {
        catalog();
        Dealer::Stock stock;
        stock.kind = kind;
        if (kind == Dealer::Kind::Equipment) stock.gear = load_gear_offers(install_, *catalog_, docked_);
        if (kind == Dealer::Kind::Ships) stock.ships = load_ship_offers(install_, *catalog_, docked_);
        dealer_ = std::make_unique<Dealer>(*catalog_, std::move(stock), german_);
    } catch (const std::exception& error) {
        std::printf("dealer of %s: %s\n", docked_.c_str(), error.what());
    }
}

void Voyage::offer_repair() {
    if (!visit_) return;
    int price = 0;
    try {
        if (visit_->offers_repair() && player_.hull < 1) price = repair_price(player_, catalog());
    } catch (const std::exception& error) {
        std::printf("repair on %s: %s\n", docked_.c_str(), error.what());
    }
    visit_->set_repair(price ? std::string(word("Repair", "Reparieren")) + " " + std::to_string(price) : std::string());
}

void Voyage::repair() {
    const Refusal result = repair_hull(player_, catalog());
    if (result != Refusal::None) {
        message_ = refusal_text(result, german_);
        message_until_ = space_.time() + kMessageSeconds;
        return;
    }
    skirmish_.set_hull(player_.hull);
    offer_repair();
    save();
}

}  // namespace fl
