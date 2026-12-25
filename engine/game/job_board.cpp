#include "game/job_board.h"

#include <algorithm>

namespace fl {
namespace {

constexpr int kPageUp = 0x21, kPageDown = 0x22, kSpace = 0x20, kDelete = 0x2E;
// Texts of the game: "choose a mission", "take the mission", the pay.
constexpr std::uint32_t kChooseText = 1836, kAcceptText = 1837;
// The list and the words, in shares of the picture.
constexpr float kLeft = 0.26f, kTop = 0.08f, kWide = 0.27f, kRow = 0.04f;
constexpr float kWordsLeft = 0.54f, kWordsWide = 0.44f, kWordsHigh = 0.52f, kLine = 0.034f, kButton = 0.05f;
constexpr int kShown = 12;  // the most a base has at once
constexpr Box kTab{kLeft, 0.012f, kWide, 0.052f};

bool within(Point share, const Box& box) {
    return share.x >= box.x && share.x < box.x + box.w && share.y >= box.y && share.y < box.y + box.h;
}
constexpr std::uint32_t kBack = 0xFF101828u, kText = 0xFFFFFFFFu, kDim = 0xFF90B8E0u, kPay = 0xFFFFD040u,
                        kChosenRow = 0xFF204878u;

}  // namespace

JobBoard::JobBoard(std::vector<JobOffer> offers, const JobBook& book, const Texts& texts, bool german)
    : offers_(std::move(offers)), book_(book), texts_(texts), german_(german) {}

std::string JobBoard::client(const JobOffer& offer) const {
    const JobGroup* group = book_.group(offer.group);
    const std::string name = group ? texts_.name(group->name_ids) : "";
    return name.empty() ? offer.group : name;
}

void JobBoard::choose(int offer) {
    if (offer < 0 || offer >= static_cast<int>(offers_.size())) return;
    chosen_ = offer;
    open_ = true;
}

void JobBoard::remove_chosen() {
    if (offers_.empty()) return;
    offers_.erase(offers_.begin() + chosen_);
    chosen_ = std::max(0, std::min(chosen_, static_cast<int>(offers_.size()) - 1));
}

JobBoard::Wish JobBoard::take_wish() {
    const Wish wish = wish_;
    wish_ = Wish::None;
    return wish;
}

bool JobBoard::press(int code) {
    const bool mine = code == kDelete || code == kSpace || code == kPageUp || code == kPageDown;
    if (mine && !open_) {  // nothing is taken or given back unseen
        open_ = true;
        return true;
    }
    if (code == kDelete) {
        wish_ = Wish::Abort;
        return true;
    }
    const int count = static_cast<int>(offers_.size());
    if (!count || (code != kPageUp && code != kPageDown && code != kSpace)) return false;
    if (code == kSpace)
        wish_ = Wish::Accept;
    else
        chosen_ = (chosen_ + (code == kPageUp ? count - 1 : 1)) % count;
    return true;
}

bool JobBoard::covers(Point share) const {
    if (within(share, kTab)) return true;
    const int rows = std::min(kShown, static_cast<int>(offers_.size())) + 1;
    return open_ && (within(share, {kLeft, kTop, kWide, static_cast<float>(rows) * kRow}) ||
                     within(share, {kWordsLeft, kTop, kWordsWide, kWordsHigh}));
}

bool JobBoard::click(Point share) {
    if (within(share, kTab)) {
        open_ = !open_;
        return true;
    }
    if (!covers(share)) return false;
    const int count = std::min(kShown, static_cast<int>(offers_.size()));
    const float top = kTop + kRow;
    if (within(share, {kLeft, top, kWide, static_cast<float>(count) * kRow}))
        chosen_ = static_cast<int>((share.y - top) / kRow);
    else if (count && within(share, {kWordsLeft, kTop + kWordsHigh - kButton, kWordsWide, kButton}))
        wish_ = Wish::Accept;
    return true;
}

void JobBoard::draw(Painter& painter, const std::string& current) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.026f * h);
    const int count = std::min(kShown, static_cast<int>(offers_.size()));
    painter.fill({kTab.x * w, kTab.y * h, kTab.w * w, kTab.h * h}, open_ ? kChosenRow : kBack);
    const std::string title = texts_.name(kChooseText);
    const int fitted = fitting(painter, title, size, kTab.w * w * 0.92f);
    painter.text({(kTab.x + kTab.w / 2) * w - painter.text_width(title, fitted) / 2,
                  (kTab.y + kTab.h / 2) * h - static_cast<float>(fitted) / 2},
                 title, fitted, open_ ? kText : kDim);
    if (!open_) return;
    painter.fill({kLeft * w, kTop * h, kWide * w, static_cast<float>(count + 1) * kRow * h}, kBack);
    painter.text({(kLeft + 0.01f) * w, (kTop + 0.008f) * h}, texts_.name(kChooseText), size, kDim);
    for (int i = 0; i < count; ++i) {
        const JobOffer& offer = offers_[static_cast<size_t>(i)];
        const float y = (kTop + static_cast<float>(i + 1) * kRow) * h;
        if (i == chosen_) painter.fill({kLeft * w, y, kWide * w, kRow * h}, kChosenRow);
        painter.text({(kLeft + 0.01f) * w, y + 0.007f * h}, client(offer), size, i == chosen_ ? kText : kDim);
        const std::string pay = "$ " + std::to_string(offer.pay);
        painter.text({(kLeft + kWide - 0.01f) * w - painter.text_width(pay, size), y + 0.007f * h}, pay, size, kPay);
    }
    painter.fill({kWordsLeft * w, kTop * h, kWordsWide * w, kWordsHigh * h}, kBack);
    std::string words = current;
    if (words.empty() && count) {
        const JobOffer& offer = offers_[static_cast<size_t>(chosen_)];
        words = offer.headline + "\n \n" + offer.text;
    }
    const std::vector<std::string> lines = wrapped(painter, words, size, (kWordsWide - 0.02f) * w);
    for (size_t i = 0; i < lines.size(); ++i)
        painter.text({(kWordsLeft + 0.01f) * w, (kTop + 0.008f + static_cast<float>(i) * kLine) * h}, lines[i], size,
                     kText);
    if (current.empty() && !count) return;
    const std::string label = current.empty() ? texts_.name(kAcceptText) + (german_ ? " (Leertaste)" : " (space)")
                                              : (german_ ? "Einsatz abbrechen (Entf)" : "Abort the mission (Del)");
    const float y = (kTop + kWordsHigh - kButton) * h;
    painter.fill({kWordsLeft * w, y, kWordsWide * w, kButton * h}, kChosenRow);
    painter.text({(kWordsLeft + kWordsWide / 2) * w - painter.text_width(label, size) / 2, y + 0.012f * h}, label, size,
                 kText);
}

}  // namespace fl
