#include "game/standing_list.h"
#include "re/vk.h"

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace fl {
namespace {

// The list, in shares of the picture.
constexpr float kLeft = 0.24f, kTop = 0.1f, kWide = 0.52f, kRow = 0.04f;
constexpr float kBar = 0.29f, kBarWide = 0.2f;
constexpr int kShown = 18;  // rows at once

int first_row(int chosen, int count) {
    return std::max(0, std::min(chosen - kShown / 2, count - kShown));
}

std::uint32_t colour_of(float standing) {
    const Attitude attitude = attitude_of(standing);
    if (attitude == Attitude::Friendly) return 0xFF70E090u;
    return attitude == Attitude::Hostile ? 0xFFFF6050u : 0xFFFFFFFFu;
}

}  // namespace

std::vector<StandingList::Line> standing_lines(const Reputation& reputation, const JobBook& book, const Texts& texts) {
    std::vector<StandingList::Line> lines;
    for (const auto& entry : reputation.standing) {
        const JobGroup* group = book.group(entry.first);
        std::string name = group ? texts.name(group->name_ids) : "";
        // The unknown faction (fc_uk_grp) is named with a single space.
        if (name.find_first_not_of(' ') != std::string::npos) lines.push_back({std::move(name), entry.second});
    }
    std::sort(lines.begin(), lines.end(), [](const StandingList::Line& a, const StandingList::Line& b) {
        return std::tie(b.standing, a.name) < std::tie(a.standing, b.name);
    });
    return lines;
}

void StandingList::feed(std::vector<Line> lines) {
    lines_ = std::move(lines);
    chosen_ = std::max(0, std::min(chosen_, static_cast<int>(lines_.size()) - 1));
}

bool StandingList::press(int code) {
    int step = 0;
    if (code == re::kVkUp) step = -1;
    if (code == re::kVkDown) step = 1;
    if (code == re::kVkPrior) step = -kShown;
    if (code == re::kVkNext) step = kShown;
    if (!step) return false;
    const int count = static_cast<int>(lines_.size());
    chosen_ = std::max(0, std::min(chosen_ + step, count - 1));
    return true;
}

void StandingList::click(Point share) {
    const int count = static_cast<int>(lines_.size());
    if (share.x < kLeft || share.x >= kLeft + kWide || share.y < kTop + kRow) return;
    const int first = first_row(chosen_, count);
    const int row = first + static_cast<int>((share.y - kTop - kRow) / kRow);
    if (row < count && row < first + kShown) chosen_ = row;
}

void StandingList::draw(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int count = static_cast<int>(lines_.size());
    const int size = static_cast<int>(0.026f * h);
    const int first = first_row(chosen_, count), last = std::min(count, first + kShown);
    painter.fill({kLeft * w, kTop * h, kWide * w, static_cast<float>(last - first + 1) * kRow * h}, 0xE0101828u);
    const auto text = [&](float x, int row, const std::string& words, std::uint32_t color) {
        painter.text({(kLeft + x) * w, (kTop + static_cast<float>(row) * kRow + 0.007f) * h}, words, size, color);
    };
    text(0.01f, 0, german_ ? "Ansehen" : "Standings", 0xFFFFFFFFu);
    if (count > kShown)
        text(kBar, 0, std::to_string(first + 1) + "-" + std::to_string(last) + " / " + std::to_string(count),
             0xFF90B8E0u);
    for (int i = first; i < last; ++i) {
        const Line& line = lines_[static_cast<size_t>(i)];
        const int row = i - first + 1;
        const float top = (kTop + static_cast<float>(row) * kRow) * h;
        const float middle = (kLeft + kBar + kBarWide / 2) * w, length = line.standing * kBarWide / 2 * w;
        if (i == chosen_) painter.fill({kLeft * w, top, kWide * w, kRow * h}, 0x50608CC0u);
        text(0.01f, row, line.name, colour_of(line.standing));
        painter.fill({(kLeft + kBar) * w, top + 0.3f * kRow * h, kBarWide * w, 0.4f * kRow * h}, 0xFF303848u);
        painter.fill({std::min(middle, middle + length), top + 0.3f * kRow * h, std::abs(length), 0.4f * kRow * h},
                     colour_of(line.standing));
        painter.fill({middle - 1, top + 0.2f * kRow * h, 2, 0.6f * kRow * h}, 0xFF90B8E0u);
    }
}

}  // namespace fl
