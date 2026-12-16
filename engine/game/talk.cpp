#include "game/talk.h"

#include <algorithm>

namespace fl {
namespace {

constexpr int kUp = 0x26, kDown = 0x28;
// The names and the words, in shares of the picture.
constexpr float kLeft = 0.02f, kTop = 0.08f, kWide = 0.22f, kRow = 0.045f;
constexpr float kWordsLeft = 0.26f, kWordsTop = 0.62f, kWordsWide = 0.72f, kLine = 0.036f;
constexpr int kShown = 16;  // names at once

int first_row(int chosen, int count) {
    return std::max(0, std::min(chosen - kShown / 2, count - kShown));
}

// Breaks at blanks so that every line fits.
std::vector<std::string> wrapped(Painter& painter, const std::string& text, int size, float wide) {
    std::vector<std::string> lines{""};
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find(' ', at), text.size());
        const std::string word = text.substr(at, end - at);
        const std::string longer = lines.back().empty() ? word : lines.back() + " " + word;
        if (!lines.back().empty() && painter.text_width(longer, size) > wide)
            lines.push_back(word);
        else
            lines.back() = longer;
        at = end + 1;
    }
    return lines;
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
        const float y = (kTop + static_cast<float>(i - first) * kRow + 0.008f) * h;
        painter.text({(kLeft + 0.01f) * w, y}, tales_[static_cast<size_t>(i)].name, size,
                     i == chosen_ ? 0xFFFFFFFFu : 0xFF90B8E0u);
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
