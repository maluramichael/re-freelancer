#include "game/hold_list.h"

#include <algorithm>
#include <cmath>

namespace fl {
namespace {

constexpr int kPageDown = 0x22, kUp = 0x26, kDown = 0x28, kDelete = 0x2E, kMinus = 0xBD, kPadMinus = 0x6D;
// The list, in shares of the picture.
constexpr float kLeft = 0.24f, kTop = 0.16f, kWide = 0.52f, kRow = 0.045f;
constexpr float kButtons = 0.35f, kButton = 0.055f;  // the buttons of a row: where they start and their width
constexpr int kShown = 14;                           // rows at once
constexpr int kColumns = 3;
constexpr int kAmounts[kColumns] = {1, 10, 1 << 30};

int first_row(int chosen, int count) {
    return std::max(0, std::min(chosen - kShown / 2, count - kShown));
}

Drop part_of(const HoldList::Line& line, int amount) {
    return {line.item, std::min(amount, line.count)};
}

}  // namespace

bool HoldList::press(int code, const std::vector<Line>& lines, Drop& out) {
    const int count = static_cast<int>(lines.size());
    int amount = 0;
    if (code == kMinus || code == kPadMinus) amount = kAmounts[0];
    if (code == kPageDown) amount = kAmounts[1];
    if (code == kDelete) amount = kAmounts[2];
    if (!amount && code != kUp && code != kDown) return false;
    if (!count) return true;
    chosen_ = std::min(chosen_, count - 1);
    if (amount)
        out = part_of(lines[static_cast<size_t>(chosen_)], amount);
    else
        chosen_ = (chosen_ + (code == kUp ? count - 1 : 1)) % count;
    return true;
}

void HoldList::click(Point share, const std::vector<Line>& lines, Drop& out) {
    const int count = static_cast<int>(lines.size());
    if (share.x < kLeft || share.x >= kLeft + kWide || share.y < kTop + kRow) return;
    const int first = first_row(chosen_, count);
    const int row = first + static_cast<int>((share.y - kTop - kRow) / kRow);
    if (row >= count || row >= first + kShown) return;
    chosen_ = row;
    const int column = static_cast<int>(std::floor((share.x - kLeft - kButtons) / kButton));
    if (column >= 0 && column < kColumns) out = part_of(lines[static_cast<size_t>(row)], kAmounts[column]);
}

void HoldList::draw(Painter& painter, const std::vector<Line>& lines, int hold) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int count = static_cast<int>(lines.size());
    const int size = static_cast<int>(0.028f * h);
    const int chosen = std::min(chosen_, count - 1);
    const int first = first_row(chosen, count), last = std::min(count, first + kShown);
    painter.fill({kLeft * w, kTop * h, kWide * w, static_cast<float>(last - first + 1) * kRow * h}, 0xD0101828u);
    const auto text = [&](float x, int row, const std::string& words, std::uint32_t color) {
        painter.text({(kLeft + x) * w, (kTop + static_cast<float>(row) * kRow + 0.008f) * h}, words, size, color);
    };
    float used = 0;
    for (const Line& line : lines) used += line.volume * static_cast<float>(line.count);
    text(0.01f, 0,
         std::string(german_ ? "Laderaum " : "Hold ") + std::to_string(std::lround(used)) + "/" + std::to_string(hold),
         0xFFFFFFFFu);
    text(kButtons, 0, german_ ? "Abwerfen" : "Jettison", 0xFFFFFFFFu);
    const char* signs[kColumns] = {"1", "10", german_ ? "alle" : "all"};
    for (int i = first; i < last; ++i) {
        const Line& line = lines[static_cast<size_t>(i)];
        const int row = i - first + 1;
        const std::uint32_t color = i == chosen ? 0xFFFFFFFFu : 0xFF90B8E0u;
        text(0.01f, row, line.name, color);
        text(0.28f, row, std::to_string(line.count), color);
        for (int button = 0; button < kColumns; ++button)
            text(kButtons + static_cast<float>(button) * kButton + 0.012f, row, signs[button], color);
    }
}

}  // namespace fl
