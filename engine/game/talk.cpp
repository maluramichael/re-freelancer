#include "game/talk.h"

#include <algorithm>

namespace fl {
namespace {

constexpr int kUp = 0x26, kDown = 0x28;
// The names and the words, in shares of the picture.
constexpr float kLeft = 0.02f, kTop = 0.08f, kWide = 0.23f, kRow = 0.06f, kPad = 0.008f;
// One guest: the faction above the name, as in the tag the original shows over a guest.
constexpr float kFaction = 0.02f, kName = 0.026f;
constexpr float kWordsLeft = 0.26f, kWordsTop = 0.62f, kWordsWide = 0.72f, kLine = 0.036f;
constexpr int kShown = 12;  // names at once

int first_row(int chosen, int count) {
    return std::max(0, std::min(chosen - kShown / 2, count - kShown));
}

}  // namespace

Talk::Talk(const std::vector<Patron>& patrons, const Texts& texts) {
    for (const Patron& patron : patrons) {
        Tale tale{texts.name(patron.name), texts.card(patron.rumor)};
        if (!tale.name.empty() && !tale.words.empty()) tales_.push_back(std::move(tale));
    }
}

bool Talk::press(int code) {
    const int count = static_cast<int>(tales_.size());
    if (!count || (code != kUp && code != kDown)) return false;
    const int from = chosen_ < 0 && code == kUp ? 0 : chosen_;
    chosen_ = (from + (code == kUp ? count - 1 : 1)) % count;
    return true;
}

bool Talk::click(Point share) {
    const int count = static_cast<int>(tales_.size());
    if (share.x < kLeft || share.x >= kLeft + kWide || share.y < kTop) return false;
    const int row = static_cast<int>((share.y - kTop) / kRow);
    const int found = first_row(chosen_, count) + row;
    if (row >= kShown || found >= count) return false;
    chosen_ = found;
    return true;
}

void Talk::draw(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.028f * h);
    const int count = static_cast<int>(tales_.size());
    const int first = first_row(chosen_, count), last = std::min(count, first + kShown);
    painter.fill({kLeft * w, kTop * h, kWide * w, static_cast<float>(last - first) * kRow * h}, 0xC0101828u);
    for (int i = first; i < last; ++i) {
        // The game's name of a guest holds two lines: who they work for and who they are.
        const std::string& whole = tales_[static_cast<size_t>(i)].name;
        const size_t cut = whole.find('\n');
        std::string name = cut == std::string::npos ? whole : whole.substr(cut + 1);
        name.erase(0, name.find_first_not_of(' '));  // some of the game's names begin with a blank
        const std::string faction = cut == std::string::npos ? "" : whole.substr(0, cut);
        const float y = (kTop + static_cast<float>(i - first) * kRow + 0.004f) * h;
        const auto line = [&](const std::string& text, float share, float at, std::uint32_t colour) {
            const int fitted = fitting(painter, text, static_cast<int>(share * h), (kWide - 2 * kPad) * w);
            painter.text({(kLeft + kPad) * w, at}, text, fitted, colour);
        };
        if (!faction.empty()) line(faction, kFaction, y, 0xFF6888A8u);
        line(name, kName, y + (kFaction + 0.004f) * h, i == chosen_ ? 0xFFFFFFFFu : 0xFF90B8E0u);
    }
    if (chosen_ < 0 || chosen_ >= count) return;
    const std::vector<std::string> lines =
        wrapped(painter, tales_[static_cast<size_t>(chosen_)].words, size, (kWordsWide - 0.02f) * w);
    painter.fill(
        {kWordsLeft * w, kWordsTop * h, kWordsWide * w, (static_cast<float>(lines.size()) * kLine + 0.016f) * h},
        0xD0101828u);
    for (size_t i = 0; i < lines.size(); ++i)
        painter.text({(kWordsLeft + 0.01f) * w, (kWordsTop + static_cast<float>(i) * kLine + 0.008f) * h}, lines[i],
                     size, 0xFFFFFFFFu);
}

}  // namespace fl
