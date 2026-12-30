#include "showcase.h"

#include <algorithm>
#include <cstdio>
#include <stdexcept>

#include "re/clock.h"
#include "stop_signal.h"

namespace fl {
namespace {

constexpr int kWidth = 1920, kHeight = 1080, kFps = 60;
constexpr int kTail = 10 * kFps;  // pictures after the run
constexpr int kLostTries = 1800;  // seconds to wait for a lost graphics device

}  // namespace

Showcase::Showcase(const ShowcaseSetup& setup)
    : display_(setup.display),
      front_(setup.front),
      mixer_(setup.mixer),
      captions_(setup.texts),
      step_(std::max(1.0, setup.speed) / kFps) {
    re::VideoFormat format;
    format.width = kWidth;
    format.height = kHeight;
    format.fps = kFps;
    format.audio_rate = Mixer::kRate;
    {
        [[maybe_unused]] const StopSignalsHeld held;
        if (!recorder_.open(setup.file, format)) throw std::runtime_error(recorder_.error());
    }
    front_.voyage()->play_passages(true);  // as in the window of -story: a jump takes its time
    front_.voyage()->on_time([this](double seconds) { passed(seconds); });
}

Showcase::~Showcase() {
    front_.voyage()->on_time({});
}

std::string Showcase::caption() const {
    const Voyage& voyage = *front_.voyage();
    const Story* story = voyage.story();
    if (!story) return voyage.player().worth_due > 0 ? "Side jobs before the next mission" : "";
    const std::string& step = story->objective_text();
    return story->name() + (step.empty() ? "" : "   " + step);
}

void Showcase::draw(double seconds) {
    Scene scene = front_.frame(seconds, kWidth, kHeight);
    if (captions_.size() > 100 || front_.generation() != generation_) {
        captions_.clear();
        display_.forget_textures();
        generation_ = front_.generation();
    }
    const std::string line = caption();
    if (!line.empty()) {
        Painter painter(scene, captions_, kWidth, kHeight);
        constexpr int kEdge = 8, kPad = 8;
        const int size = fitting(painter, line, kHeight * 26 / 1000, 0.6f * kWidth);
        // at least as wide as the clock of the HUD, which it covers
        const float wide = std::max(0.11f * kWidth, painter.text_width(line, size) + 2 * kPad);
        painter.fill({kWidth - kEdge - wide, 6, wide, static_cast<float>(size) + kPad}, 0xF0101C28u);
        painter.text({kWidth - kEdge - wide + kPad, 10}, line, size, 0xFFFFFFFFu);
    }
    // Direct3D loses its device to a screen saver or a locked desktop: the game waits, nothing is missing in the video.
    for (int tries = 0; !display_.capture(scene, kWidth, kHeight, picture_); ++tries) {
        if (tries == kLostTries) throw std::runtime_error("video: the picture cannot be drawn");
        display_.window().pump();
        re::sleep_ms(1000);
    }
}

void Showcase::write() {
    const size_t pairs = recorder_.samples_due();
    sound_.resize(pairs * 2);
    mixer_.mix(sound_.data(), pairs);
    if (!recorder_.frame(picture_.pixels.data(), picture_.pixels.size() * sizeof(picture_.pixels[0]), sound_.data()))
        throw std::runtime_error(recorder_.error());
}

void Showcase::passed(double seconds) {
    due_ += seconds;
    if (due_ < step_) return;
    draw(0.0);
    for (; due_ >= step_; due_ -= step_) write();
}

void Showcase::finish(bool tail) {
    front_.voyage()->on_time({});
    for (int i = 0; tail && i < kTail && stop_signal() == 0; ++i) {
        draw(1.0 / kFps);
        write();
    }
    const long long pictures = recorder_.frames();
    [[maybe_unused]] const StopSignalsHeld held;  // finish starts ffmpeg once more, to join picture and sound
    if (!recorder_.finish()) throw std::runtime_error(recorder_.error());
    std::printf("video: %lld pictures, %.0f s\n", pictures, static_cast<double>(pictures) / kFps);
}

}  // namespace fl
