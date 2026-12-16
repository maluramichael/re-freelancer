// Sounds and music of the game: RIFF/WAVE with PCM or MP3 inside (docs/formate.md, sound).
#pragma once
#include <cstdint>
#include <vector>

#include "core/byte_view.h"

namespace fl {

struct Clip {
    int rate = 0;
    int channels = 0;                   // 1 or 2
    std::vector<std::int16_t> samples;  // interleaved

    size_t frames() const { return channels ? samples.size() / static_cast<size_t>(channels) : 0; }
    double seconds() const { return rate ? static_cast<double>(frames()) / rate : 0.0; }
};

// PCM with 8 or 16 bit, or MP3 (format 0x55). MP3 files of the game name their real length in the chunks "trim"
// (samples of the decoder delay) and "fact"; both are cut to. Throws std::runtime_error on damaged or unknown data.
Clip decode_wave(ByteView data);

}  // namespace fl
