// Measured on a recording of the original at 480x360: 18 pixels from line to line, 16.5 pixels a second, the left
// edge at 29 pixels.
#include "game/credits.h"

#include <cstdio>
#include <utility>

#include "core/files.h"

namespace fl {
namespace {

// All in shares of the screen's height, but the edges, which are of its width.
constexpr float kPitch = 0.05f, kSize = 0.038f, kTitleSize = 0.06f, kSpeed = 0.046f;
constexpr float kLeft = 0.06f, kRight = 0.90f;  // centred lines stand between them
constexpr char kMusic[] = "audio/music/music_omicron_space.wav";

}  // namespace

Credits::Credits(const Install& install, const Texts& texts) {
    for (std::uint32_t id = kFirstCard; id <= kLastCard; ++id) {
        const auto card = texts.infocards.find(id);
        if (card == texts.infocards.end()) continue;
        for (CardLine& line : card_lines(card->second)) lines_.push_back(std::move(line));
    }
    const std::string path = resolve(install.data_dir, kMusic);
    if (path.empty()) return;
    try {
        const Bytes bytes = read_file(path);
        music_ = std::make_shared<const Clip>(decode_wave({bytes.data(), bytes.size()}));
    } catch (const std::exception& error) {
        std::printf("%s: %s\n", kMusic, error.what());
    }
}

// The first line starts below the lower edge.
double Credits::seconds() const {
    return (1.0 + kPitch * static_cast<double>(lines_.size())) / kSpeed;
}

bool Credits::over() const {
    return time_ >= seconds();
}

void Credits::draw(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    painter.fill({0, 0, w, h}, 0xA0101440u);
    const float first = h * (1.0f - kSpeed * static_cast<float>(time_));
    for (size_t i = 0; i < lines_.size(); ++i) {
        const CardLine& line = lines_[i];
        const float y = first + h * kPitch * static_cast<float>(i);
        if (line.text.empty() || y >= h || y < -h * kPitch) continue;
        const int size = static_cast<int>(h * (line.large ? kTitleSize : kSize));
        float x = w * kLeft;
        if (line.centered) x = w * (kLeft + kRight) * 0.5f - painter.text_width(line.text, size) * 0.5f;
        const std::uint32_t color = line.bold ? 0xFFFFFFFFu : 0xFFB8C0D8u;
        painter.text({x, y}, line.text, size, color);
        if (line.bold) painter.text({x + 1, y}, line.text, size, color);  // the text source knows no bold face
    }
}

}  // namespace fl
