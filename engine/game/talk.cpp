#include "game/talk.h"
#include "re/vk.h"

#include <algorithm>
#include <cmath>

namespace fl {
namespace {

// The words, in shares of the picture.
constexpr float kWordsLeft = 0.26f, kWordsTop = 0.62f, kWordsWide = 0.72f, kLine = 0.036f;
// The tag of a guest, in shares of the height of the picture: an icon, the faction above the name.
constexpr float kFaction = 0.022f, kName = 0.028f, kPad = 0.008f, kIcon = 0.036f, kGap = 0.01f;

// The tag of a guest at the box they have in the picture.
void draw_tag(Painter& painter, const std::string& faction, const std::string& name, const Box& box) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float pad = kPad * h, icon = kIcon * h;
    const float room = w * 0.9f - icon - 3 * pad;  // the most the words may take
    const int small = fitting(painter, faction, static_cast<int>(kFaction * h), room);
    const int large = fitting(painter, name, static_cast<int>(kName * h), room);
    const float wide = std::max(painter.text_width(faction, small), painter.text_width(name, large));
    const float panel_wide = icon + wide + 3 * pad;
    const float high = (kFaction + kName + 2 * kPad) * h + 2;
    // Above the guest, under their head if there is no room above, and always inside the picture.
    float top = box.y * h - high - kGap * h;
    if (top < 0) top = box.y * h + kGap * h;
    top = std::max(0.0f, std::min(top, h - high));
    const float left = std::max(0.0f, std::min((box.x + box.w / 2) * w - panel_wide / 2, w - panel_wide));
    painter.fill({left, top, panel_wide, high}, 0xE0101828u);
    // Our own sign for somebody to talk to: a speech balloon with three dots.
    const float x = left + pad, y = top + (high - icon) / 2;
    painter.fill({x, y, icon, icon * 0.7f}, 0xFFE0B040u);
    painter.fill({x + icon * 0.15f, y + icon * 0.7f, icon * 0.25f, icon * 0.15f}, 0xFFE0B040u);
    for (int dot = 0; dot < 3; ++dot)
        painter.fill(
            {x + icon * (0.18f + 0.26f * static_cast<float>(dot)), y + icon * 0.29f, icon * 0.12f, icon * 0.12f},
            0xFF101828u);
    const float text = x + icon + pad;
    if (!faction.empty()) painter.text({text, top + pad}, faction, small, 0xFF90B8E0u);
    painter.text({text, top + pad + kFaction * h}, name, large, 0xFFFFFFFFu);
}

}  // namespace

Talk::Talk(const std::vector<Patron>& patrons, const Texts& texts) {
    for (const Patron& patron : patrons) {
        // The game's name of a guest holds two lines: who they work for and who they are.
        const std::string whole = texts.name(patron.name);
        const size_t cut = whole.find('\n');
        Tale tale;
        tale.faction = cut == std::string::npos ? "" : whole.substr(0, cut);
        tale.name = cut == std::string::npos ? whole : whole.substr(cut + 1);
        tale.name.erase(0, tale.name.find_first_not_of(' '));  // some of the game's names begin with a blank
        tale.words = patron.rumor ? texts.card(patron.rumor) : "";
        tales_.push_back(std::move(tale));
    }
}

bool Talk::press(int code) {
    const int count = static_cast<int>(tales_.size());
    if (code != re::kVkUp && code != re::kVkDown) return false;
    int next = chosen_ < 0 && code == re::kVkUp ? 0 : chosen_;
    for (int step = 0; step < count; ++step) {
        next = (next + (code == re::kVkUp ? count - 1 : 1)) % count;
        if (tales_[static_cast<size_t>(next)].name.empty()) continue;
        chosen_ = next;
        hovered_ = -1;  // the keys take over from a cursor that rests on somebody
        return true;
    }
    return false;
}

int Talk::at(Point share, const std::vector<Box>& boxes) const {
    int found = -1;
    float nearest = 2;
    for (size_t i = 0; i < std::min(boxes.size(), tales_.size()); ++i) {
        const Box& box = boxes[i];
        if (box.w <= 0 || box.h <= 0 || tales_[i].name.empty()) continue;
        const float off = std::max(std::abs(share.x - box.x - box.w / 2) / (box.w / 2),
                                   std::abs(share.y - box.y - box.h / 2) / (box.h / 2));
        if (off > 1 || off >= nearest) continue;
        nearest = off;
        found = static_cast<int>(i);
    }
    return found;
}

void Talk::point(Point share, const std::vector<Box>& boxes) {
    hovered_ = at(share, boxes);
}

bool Talk::click(Point share, const std::vector<Box>& boxes) {
    chosen_ = at(share, boxes);
    return chosen_ >= 0;
}

void Talk::draw(Painter& painter, const std::vector<Box>& boxes) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    if (chosen_ >= 0 && !tales_[static_cast<size_t>(chosen_)].words.empty()) {
        const int size = static_cast<int>(0.028f * h);
        const std::vector<std::string> lines =
            wrapped(painter, tales_[static_cast<size_t>(chosen_)].words, size, (kWordsWide - 0.02f) * w);
        painter.fill(
            {kWordsLeft * w, kWordsTop * h, kWordsWide * w, (static_cast<float>(lines.size()) * kLine + 0.016f) * h},
            0xD0101828u);
        for (size_t i = 0; i < lines.size(); ++i)
            painter.text({(kWordsLeft + 0.01f) * w, (kWordsTop + static_cast<float>(i) * kLine + 0.008f) * h}, lines[i],
                         size, 0xFFFFFFFFu);
    }
    const int shown = tagged();
    if (shown < 0 || static_cast<size_t>(shown) >= boxes.size()) return;
    const Box& box = boxes[static_cast<size_t>(shown)];
    const Tale& tale = tales_[static_cast<size_t>(shown)];
    if (box.w > 0) draw_tag(painter, tale.faction, tale.name, box);
}

}  // namespace fl
