// Plays the mixer: through waveOut on Windows (winmm, there since 3.1), elsewhere through SDL (output_sdl.cpp). Without
// a sound card it stays silent. In background mode it mixes as usual, but nothing is heard.
#pragma once
#ifdef _WIN32
#include <windows.h>

#include <mmsystem.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <thread>
#else
#include <memory>
#endif

#include "audio/mixer.h"
#include "core/background.h"

#ifndef _WIN32
namespace re::sdl {
class AudioOutput;
}
#endif

namespace fl {

class AudioOutput {
public:
    explicit AudioOutput(Mixer& mixer);
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;
    AudioOutput(AudioOutput&&) = delete;
    AudioOutput& operator=(AudioOutput&&) = delete;
    // false without a sound card: it then stays silent.
    bool ready() const;

private:
#ifdef _WIN32
    static constexpr size_t kFrames = 1024;  // 23 ms
    struct Block {
        std::array<std::int16_t, kFrames * 2> samples{};
        WAVEHDR header{};
    };

    void run();

    Mixer& mixer_;
    HWAVEOUT device_ = nullptr;
    HANDLE ready_ = nullptr;
    std::array<Block, 4> blocks_;
    std::atomic<bool> stop_{false};
    const bool muted_;  // background mode
    std::thread thread_;
#else
    std::unique_ptr<re::sdl::AudioOutput> device_;
#endif
};

}  // namespace fl
