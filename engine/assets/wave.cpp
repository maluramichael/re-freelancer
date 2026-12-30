#include "assets/wave.h"

#include <algorithm>
#include <cstring>
#include <stdexcept>

#include "re/mp3.h"

namespace fl {
namespace {

constexpr std::uint16_t kPcm = 1;
constexpr std::uint16_t kMp3 = 0x55;

constexpr std::uint32_t tag(const char (&name)[5]) {
    return static_cast<std::uint32_t>(name[0]) | static_cast<std::uint32_t>(name[1]) << 8 |
           static_cast<std::uint32_t>(name[2]) << 16 | static_cast<std::uint32_t>(name[3]) << 24;
}

struct Chunks {
    ByteView format, data;
    std::uint32_t trim = 0;
    std::uint32_t fact = 0;
};

Chunks read_chunks(ByteView file) {
    if (file.read<std::uint32_t>(0) != tag("RIFF") || file.read<std::uint32_t>(8) != tag("WAVE"))
        throw std::runtime_error("not a RIFF/WAVE file");
    Chunks chunks;
    for (size_t at = 12; at + 8 <= file.size;) {
        const auto name = file.read<std::uint32_t>(at);
        const auto size = file.read<std::uint32_t>(at + 4);
        const size_t left = file.size - at - 8;
        const ByteView body = file.sub(at + 8, std::min<size_t>(size, left));
        if (name == tag("fmt ")) chunks.format = body;
        if (name == tag("data")) chunks.data = body;
        if (name == tag("trim")) chunks.trim = body.read<std::uint32_t>(0);
        if (name == tag("fact")) chunks.fact = body.read<std::uint32_t>(0);
        if (size >= left) break;  // the last one; adding its size could wrap around in 32 bit
        at += 8 + static_cast<size_t>(size) + (size & 1u);
    }
    return chunks;
}

void decode_pcm(ByteView data, int bits, Clip& clip) {
    if (bits == 16) {
        clip.samples.resize(data.size / 2);
        if (!clip.samples.empty()) std::memcpy(clip.samples.data(), data.data, clip.samples.size() * 2);
        return;
    }
    if (bits != 8) throw std::runtime_error("PCM with " + std::to_string(bits) + " bit");
    clip.samples.reserve(data.size);
    for (size_t i = 0; i < data.size; ++i)
        clip.samples.push_back(static_cast<std::int16_t>((data.data[i] - 128) * 256));
}

void decode_mp3(const Chunks& chunks, Clip& clip) {
    const auto channels = static_cast<size_t>(clip.channels);
    // nullptr: no MP3 frame at all, the clip stays empty.
    if (const auto decoder = re::Mp3Decoder::open(chunks.data.data, chunks.data.size)) {
        std::int16_t stereo[2 * 1152];  // one MP3 frame
        while (const size_t frames = decoder->pull(stereo, 1152)) {
            // The decoder always gives stereo, a mono stream on both sides.
            for (size_t i = 0; i < frames; ++i)
                clip.samples.insert(clip.samples.end(), stereo + 2 * i, stereo + 2 * i + channels);
        }
    }
    const size_t skip = std::min(static_cast<size_t>(chunks.trim) * channels, clip.samples.size());
    clip.samples.erase(clip.samples.begin(), clip.samples.begin() + static_cast<std::ptrdiff_t>(skip));
    if (chunks.fact && chunks.fact * channels < clip.samples.size()) clip.samples.resize(chunks.fact * channels);
}

}  // namespace

Clip decode_wave(ByteView data) {
    const Chunks chunks = read_chunks(data);
    const auto format = chunks.format.read<std::uint16_t>(0);
    Clip clip;
    clip.channels = chunks.format.read<std::uint16_t>(2);
    clip.rate = static_cast<int>(chunks.format.read<std::uint32_t>(4));
    if (clip.channels < 1 || clip.channels > 2 || clip.rate < 4000 || clip.rate > 96000)
        throw std::runtime_error("sound with an unknown layout");
    if (format == kPcm)
        decode_pcm(chunks.data, chunks.format.read<std::uint16_t>(14), clip);
    else if (format == kMp3)
        decode_mp3(chunks, clip);
    else
        throw std::runtime_error("sound format " + std::to_string(format));
    return clip;
}

}  // namespace fl
