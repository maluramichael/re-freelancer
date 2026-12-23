#include "game/trade.h"

#include <algorithm>

namespace fl {
namespace {

constexpr int kPageUp = 0x21, kPageDown = 0x22, kUp = 0x26, kDown = 0x28, kPlus = 0xBB, kMinus = 0xBD, kPadPlus = 0x6B,
              kPadMinus = 0x6D;
// The list, in shares of the picture.
constexpr float kLeft = 0.18f, kTop = 0.16f, kWide = 0.64f, kRow = 0.045f;
constexpr float kButtons = 0.42f, kButton = 0.05f;  // the four buttons of a row: where they start and their width
constexpr int kShown = 14;                          // rows at once
constexpr int kAmounts[] = {-10, -1, 1, 10};
constexpr const char* kSigns[] = {"-10", "-1", "+1", "+10"};

const Ware* find(const std::vector<Ware>& market, const std::string& nickname) {
    for (const Ware& ware : market)
        if (ware.nickname == nickname) return &ware;
    return nullptr;
}

int held(const PlayerState& player, const std::string& nickname) {
    const auto found = player.cargo.find(nickname);
    return found == player.cargo.end() ? 0 : found->second;
}

// The first row on screen: the list moves along with the chosen one.
int first_row(int chosen, int count) {
    return std::max(0, std::min(chosen - kShown / 2, count - kShown));
}

}  // namespace

int held_volume(const PlayerState& player, const std::vector<Ware>& market) {
    int volume = 0;
    for (const Ware& ware : market) volume += held(player, ware.nickname) * ware.volume;
    return volume;
}

bool buy(PlayerState& player, const std::vector<Ware>& market, const Deal& deal, int hold) {
    const Ware* ware = find(market, deal.nickname);
    if (!ware || !ware->sold || deal.count <= 0) return false;
    const int room = ware->volume > 0 ? (hold - held_volume(player, market)) / ware->volume : deal.count;
    const int affordable = ware->price > 0 ? player.money / ware->price : deal.count;
    const int taken = std::min({deal.count, room, affordable});
    if (taken <= 0) return false;
    player.money -= taken * ware->price;
    player.cargo[deal.nickname] += taken;
    return true;
}

bool sell(PlayerState& player, const std::vector<Ware>& market, const Deal& deal) {
    const Ware* ware = find(market, deal.nickname);
    const int given = std::min(deal.count, held(player, deal.nickname));
    if (!ware || given <= 0) return false;
    player.money += given * ware->price;
    player.cargo[deal.nickname] -= given;
    if (player.cargo[deal.nickname] <= 0) player.cargo.erase(deal.nickname);
    return true;
}

std::vector<const Ware*> Trade::rows(const PlayerState& player) const {
    std::vector<const Ware*> shown;
    for (const Ware& ware : market_)
        if (ware.sold || held(player, ware.nickname) > 0) shown.push_back(&ware);
    return shown;
}

void Trade::trade(PlayerState& player, const std::string& nickname, int count) {
    if (count > 0)
        buy(player, market_, {nickname, count}, hold_);
    else
        sell(player, market_, {nickname, -count});
}

bool Trade::press(int code, PlayerState& player) {
    const std::vector<const Ware*> shown = rows(player);
    const int count = static_cast<int>(shown.size());
    if (!count) return false;
    chosen_ = std::min(chosen_, count - 1);
    if (code == kUp || code == kDown) {
        chosen_ = (chosen_ + (code == kUp ? count - 1 : 1)) % count;
        return true;
    }
    int amount = 0;
    if (code == kPlus || code == kPadPlus) amount = 1;
    if (code == kMinus || code == kPadMinus) amount = -1;
    if (code == kPageUp) amount = 10;
    if (code == kPageDown) amount = -10;
    if (!amount) return false;
    trade(player, shown[static_cast<size_t>(chosen_)]->nickname, amount);
    return true;
}

std::string Trade::item(const PlayerState& player) const {
    const std::vector<const Ware*> shown = rows(player);
    const auto row = static_cast<size_t>(chosen_);
    return row < shown.size() ? shown[row]->nickname : "";
}

bool Trade::click(Point share, PlayerState& player) {
    const std::vector<const Ware*> shown = rows(player);
    const int count = static_cast<int>(shown.size());
    if (share.x < kLeft || share.x >= kLeft + kWide || share.y < kTop + kRow) return false;
    const int row = first_row(chosen_, count) + static_cast<int>((share.y - kTop - kRow) / kRow);
    if (row >= count || row >= first_row(chosen_, count) + kShown) return false;
    chosen_ = row;
    const float column = (share.x - kLeft - kButtons) / kButton;
    if (column >= 0 && column < 4)
        trade(player, shown[static_cast<size_t>(row)]->nickname, kAmounts[static_cast<int>(column)]);
    return true;
}

void Trade::draw(Painter& painter, const PlayerState& player) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const std::vector<const Ware*> shown = rows(player);
    const int count = static_cast<int>(shown.size());
    const int size = static_cast<int>(0.028f * h);
    const int first = first_row(chosen_, count), last = std::min(count, first + kShown);
    painter.fill({kLeft * w, kTop * h, kWide * w, static_cast<float>(last - first + 1) * kRow * h}, 0xD0101828u);
    const auto line = [&](float x, int row, const std::string& text, std::uint32_t color) {
        painter.text({(kLeft + x) * w, (kTop + static_cast<float>(row) * kRow + 0.008f) * h}, text, size, color);
    };
    line(0.01f, 0,
         std::string(german_ ? "Ladung " : "Hold ") + std::to_string(held_volume(player, market_)) + "/" +
             std::to_string(hold_) + "    " + std::to_string(player.money) + " $",
         0xFFFFFFFFu);
    for (int i = first; i < last; ++i) {
        const Ware& ware = *shown[static_cast<size_t>(i)];
        const int row = i - first + 1;
        const std::uint32_t color = i == chosen_ ? 0xFFFFFFFFu : ware.sold ? 0xFF90B8E0u : 0xFF808890u;
        line(0.01f, row, ware.name, color);
        line(0.26f, row, std::to_string(ware.price) + " $", color);
        line(0.36f, row, std::to_string(held(player, ware.nickname)), color);
        for (int button = 0; button < 4; ++button)
            line(kButtons + static_cast<float>(button) * kButton + 0.012f, row, kSigns[button], color);
    }
}

}  // namespace fl
