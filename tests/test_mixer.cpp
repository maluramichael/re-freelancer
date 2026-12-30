// fl::Mixer must not care how the sound output cuts mix(): films and speech stay in step with any block size.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <vector>

#include "assets/wave.h"
#include "audio/cross_fade.h"
#include "audio/mixer.h"
#include "re/test.h"

namespace {

using re::test::check;

constexpr size_t kFrames = 4410;

fl::Clip ramp(int rate, size_t frames) {
    fl::Clip clip{rate, 1, {}};
    for (size_t i = 0; i < frames; ++i) clip.samples.push_back(static_cast<std::int16_t>(i % 2000 * 5));
    return clip;
}

fl::Clip sine(int rate, size_t frames) {
    fl::Clip clip{rate, 2, {}};
    for (size_t i = 0; i < frames; ++i) {
        const auto value = static_cast<std::int16_t>(8000.0 * std::sin(static_cast<double>(i) * 0.07));
        clip.samples.insert(clip.samples.end(), {value, static_cast<std::int16_t>(-value)});
    }
    return clip;
}

// A looping voice, a resampled one and a stream. All end or wrap within kFrames, so the cuts fall around that too.
void add_voices(fl::Mixer& mixer) {
    mixer.play(std::make_shared<fl::Clip>(ramp(44100, 1000)), 0.5f, true);
    mixer.play(std::make_shared<fl::Clip>(sine(22050, 1500)), 0.8f, false);
    mixer.push(mixer.open_stream(22050, 2, 0.6f), sine(22050, 2000).samples);
}

}  // namespace

RE_TEST(mixer_cross_fade_keeps_the_loudness) {
    const auto tone = std::make_shared<const fl::Clip>(fl::Clip{fl::Mixer::kRate, 1, {1000, 1000}});
    fl::Mixer mixer;
    fl::CrossFade fade(mixer);
    const auto heard = [&](double seconds) {
        fade.step(seconds, 0.5f);
        std::vector<std::int16_t> out(2);
        mixer.mix(out.data(), 1);
        return static_cast<int>(out[0]);
    };
    const auto near_to = [](int value, int wanted) { return std::abs(value - wanted) <= 1; };
    fade.play({tone}, 2);
    check(near_to(heard(0.5), 125) && near_to(heard(0.5), 250), "the first rises in a straight line");
    check(near_to(heard(1), 500), "to the volume of the setting");
    const int before = fade.voice();
    fade.play({tone}, 4);
    check(near_to(heard(1), 500) && near_to(heard(1), 500) && mixer.voices() == 2, "two that are as loud as one");
    check(near_to(heard(2), 500) && !mixer.playing(before) && mixer.voices() == 1, "then the old one is gone");
    fade.play({}, 1);
    check(near_to(heard(0.5), 250) && heard(0.5) == 0 && mixer.voices() == 0 && !fade.voice(), "into silence");
    fade.play({tone}, 1);
    fade.cut();
    check(mixer.voices() == 0, "cut at once");
}

RE_TEST(mixer_gives_the_same_in_any_block_size) {
    fl::Mixer whole;
    fl::Mixer cut;
    add_voices(whole);
    add_voices(cut);
    std::vector<std::int16_t> expected(kFrames * 2);
    std::vector<std::int16_t> pieces(kFrames * 2);
    whole.mix(expected.data(), kFrames);

    size_t done = 0;
    for (const size_t size : std::array<size_t, 5>{1, 7, 441, 1024, kFrames}) {
        const size_t frames = std::min(size, kFrames - done);
        cut.mix(pieces.data() + done * 2, frames);
        done += frames;
    }
    check(done == kFrames, "the pieces cover the whole");
    check(std::any_of(expected.begin(), expected.end(), [](std::int16_t s) { return s != 0; }), "something sounds");
    check(pieces == expected, "the same samples");
}

RE_TEST(mixer_played_follows_the_frames_mixed) {
    fl::Mixer mixer;
    const int full = mixer.open_stream(44100, 1, 1.0f);
    const int half = mixer.open_stream(22050, 1, 1.0f);
    mixer.push(full, ramp(44100, kFrames).samples);
    mixer.push(half, ramp(22050, kFrames).samples);
    std::vector<std::int16_t> out(kFrames * 2);
    size_t done = 0;
    // Even steps: the 22050 Hz stream then stands on a whole frame of its own.
    for (const size_t frames : std::array<size_t, 4>{2, 440, 1024, 2944}) {
        mixer.mix(out.data(), frames);
        done += frames;
        const double seconds = static_cast<double>(done) / fl::Mixer::kRate;
        check(mixer.played(full) == seconds, "a stream of the mixer's rate: n frames are n / rate seconds");
        check(mixer.played(half) == seconds, "a resampled stream runs as long");
    }
}

RE_TEST(mixer_is_silent_without_voices) {
    fl::Mixer mixer;
    std::vector<std::int16_t> out(kFrames * 2, -1);
    mixer.mix(out.data(), kFrames);
    check(std::all_of(out.begin(), out.end(), [](std::int16_t s) { return s == 0; }), "all zero");
}
