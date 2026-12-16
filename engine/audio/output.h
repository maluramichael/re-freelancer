// Plays the mixer through waveOut (winmm, on every Windows since 3.1). Without a sound card it stays silent. In
// background mode nobody creates one.
#pragma once
#ifdef _WIN32
#include <windows.h>

#include <mmsystem.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <thread>

#include "audio/mixer.h"

namespace fl {

class AudioOutput {
public:
    explicit AudioOutput(Mixer& mixer);
    ~AudioOutput();
    AudioOutput(const AudioOutput&) = delete;
    AudioOutput& operator=(const AudioOutput&) = delete;
    AudioOutput(AudioOutput&&) = delete;
    AudioOutput& operator=(AudioOutput&&) = delete;

private:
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
    std::thread thread_;
};

}  // namespace fl
#endif
