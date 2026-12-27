#include "assets/wave.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <stdexcept>

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_ONLY_MP3
#define MINIMP3_NO_SIMD  // plain C: also for CPUs without SSE2 and the same result everywhere
#ifdef _MSC_VER
#pragma warning(push, 0)  // third party code, not ours to change
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#endif
#include "minimp3.h"
#ifdef _MSC_VER
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif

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
        const ByteView body = file.slice(at + 8, std::min<size_t>(size, left));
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
    const auto decoder = std::make_unique<mp3dec_t>();
    mp3dec_init(decoder.get());
    mp3d_sample_t frame[MINIMP3_MAX_SAMPLES_PER_FRAME];
    const std::uint8_t* at = chunks.data.data;
    size_t left = chunks.data.size;
    while (left > 0) {
        mp3dec_frame_info_t info{};
        const int samples = mp3dec_decode_frame(decoder.get(), at, static_cast<int>(left), frame, &info);
        if (info.frame_bytes <= 0) break;
        if (samples > 0 && info.channels == clip.channels)
            clip.samples.insert(clip.samples.end(), frame, frame + static_cast<size_t>(samples) * info.channels);
        at += info.frame_bytes;
        left -= static_cast<size_t>(info.frame_bytes);
    }
    const auto channels = static_cast<size_t>(clip.channels);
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
