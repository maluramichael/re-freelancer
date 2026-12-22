#include "game/comm.h"

#include "game/state_io.h"

#include <algorithm>

namespace fl {
namespace {
constexpr bool kOnce = false;
}  // namespace

void Comm::start(float volume) {
    said_ = std::move(waiting_.front());
    waiting_.pop_front();
    const VoiceLine found = voices_.find(said_.voice, said_.line);
    length_ = found.clip ? found.seconds() : kMissingSeconds;
    elapsed_ = 0;
    talking_ = true;
    if (mixer_) sound_ = mixer_->play(found.clip, volume * found.gain, kOnce);
}

void Comm::update(double seconds, float volume) {
    if (talking_) {
        elapsed_ += seconds;
        if (elapsed_ >= length_) {
            talking_ = false;
            finished_.push_back(said_.line);
            // With time running faster than the sound card the rest is cut off.
            if (mixer_) mixer_->stop(sound_);
        }
    }
    if (!talking_ && !waiting_.empty()) start(volume);
}

std::vector<std::string> Comm::take_finished() {
    std::vector<std::string> ended;
    ended.swap(finished_);
    return ended;
}

void Comm::clear() {
    if (mixer_) mixer_->stop(sound_);
    waiting_.clear();
    finished_.clear();
    talking_ = false;
}

void Comm::io(Archive& a) {
    std::deque<CommLine> lines = waiting_;
    if (talking_) lines.push_front(said_);
    std::vector<std::string> ended = finished_;
    a(lines, ended);
    if (!a.loading()) return;
    clear();
    waiting_ = std::move(lines);
    finished_ = std::move(ended);
}

void Comm::draw(Painter& painter) const {
    if (!talking_) return;
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.028f * h);
    const std::string name = texts_.name(said_.speaker);
    const float pad = 0.012f * h;
    const float text = name.empty() ? 0.0f : painter.text_width(name, size);
    const Box box{0.01f * w, 0.07f * h, std::max(0.24f * w, text + 2 * pad), static_cast<float>(size) + 4 * pad};
    painter.fill(box, 0xB0101C28u);
    painter.fill({box.x, box.y, 3, box.h}, 0xFF70D0FFu);
    if (!name.empty()) painter.text({box.x + pad, box.y + pad}, name, size, 0xFFFFFFFFu);
    // How much of the line is still to come.
    const float left = length_ > 0 ? static_cast<float>(1.0 - elapsed_ / length_) : 0.0f;
    painter.fill({box.x + pad, box.y + box.h - 1.5f * pad, (box.w - 2 * pad) * left, 0.5f * pad}, 0xFF70D0FFu);
}

}  // namespace fl
