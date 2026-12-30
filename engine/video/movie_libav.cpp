// The films off Windows, through the FFmpeg libraries installed on the system (libavformat, libavcodec, libswscale,
// libswresample): macOS has no decoder for WMV2 and WMA 2. Nothing of FFmpeg is in this repository or in the program.
// The libraries are linked weakly, without them the game starts and skips the films (docs/macos.md). The idea comes
// from re-sacredgold (engine/video/movie_player_libav.cpp).
#include <dlfcn.h>

#include <algorithm>
#include <deque>
#include <utility>

#include "video/movie.h"

extern "C" {
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/log.h>
#include <libswresample/swresample.h>
#include <libswscale/swscale.h>
}

namespace fl {
namespace {

struct Free {
    void operator()(AVFormatContext* p) const { avformat_close_input(&p); }
    void operator()(AVCodecContext* p) const { avcodec_free_context(&p); }
    void operator()(AVPacket* p) const { av_packet_free(&p); }
    void operator()(AVFrame* p) const { av_frame_free(&p); }
    void operator()(SwrContext* p) const { swr_free(&p); }
    void operator()(SwsContext* p) const { sws_freeContext(p); }
};
template <typename T>
using Owned = std::unique_ptr<T, Free>;

// One stream of the file with its decoder.
struct Track {
    int stream = -1;  // -1: the file has none that can be decoded
    double tick = 0;  // seconds per unit of its time stamps
    Owned<AVCodecContext> codec;
    std::deque<Owned<AVPacket>> waiting;  // read from the file while the other stream was wanted
    Owned<AVFrame> frame{av_frame_alloc()};
    double time = -1.0;  // start of the last frame decoded
    double end = 0;
    bool over = false;
};

// macOS: a weakly linked library that is not there leaves its functions empty, one of each decides. Elsewhere the
// program does not start without them, and dlsym would not find the ones built into it (the Linux download).
bool libraries_present() {
#ifndef __APPLE__
    return true;
#else
    static constexpr const char* kNames[] = {"av_frame_alloc", "avformat_open_input", "avcodec_open2", "swr_init",
                                             "sws_scale"};
    return std::all_of(std::begin(kNames), std::end(kNames),
                       [](const char* name) { return dlsym(RTLD_DEFAULT, name) != nullptr; });
#endif
}

bool open_track(AVFormatContext* file, AVMediaType type, Track& track) {
    const int index = av_find_best_stream(file, type, -1, -1, nullptr, 0);
    if (index < 0) return false;
    const AVStream& stream = *file->streams[index];
    const AVCodec* codec = avcodec_find_decoder(stream.codecpar->codec_id);
    if (!codec) return false;
    track.codec.reset(avcodec_alloc_context3(codec));
    if (!track.codec || !track.frame || avcodec_parameters_to_context(track.codec.get(), stream.codecpar) < 0)
        return false;
    track.codec->pkt_timebase = stream.time_base;
    if (avcodec_open2(track.codec.get(), codec, nullptr) < 0) return false;
    track.tick = av_q2d(stream.time_base);
    track.stream = index;
    return true;
}

}  // namespace

struct Movie::Decoder {
    Owned<AVFormatContext> file;
    Track video;
    Track sound;
    Owned<SwrContext> to_pcm;
    Owned<SwsContext> to_rgb;
    bool file_over = false;

    bool open(const std::string& path, std::string& why);
    void open_sound();
    bool next_frame(Track& track);
    bool show(Image& picture);
    void append_sound(std::vector<std::int16_t>& samples) const;

private:
    void read_packet();
    void feed(Track& track);
};

bool Movie::Decoder::open(const std::string& path, std::string& why) {
    AVFormatContext* opened = nullptr;
    if (avformat_open_input(&opened, ("file:" + path).c_str(), nullptr, nullptr) < 0) {
        why = "cannot open " + path;
        return false;
    }
    file.reset(opened);
    if (avformat_find_stream_info(opened, nullptr) < 0 || !open_track(opened, AVMEDIA_TYPE_VIDEO, video) ||
        video.codec->width <= 0 || video.codec->height <= 0) {
        why = "no picture that can be decoded";
        return false;
    }
    open_sound();
    return true;
}

// 16 bit in the rate of the file, one or two channels. A film whose sound cannot be decoded plays without it.
void Movie::Decoder::open_sound() {
    if (!open_track(file.get(), AVMEDIA_TYPE_AUDIO, sound)) return;
    const AVCodecContext& codec = *sound.codec;
    AVChannelLayout layout;
    av_channel_layout_default(&layout, std::min(codec.ch_layout.nb_channels, 2));
    SwrContext* made = nullptr;
    const int failed = swr_alloc_set_opts2(&made, &layout, AV_SAMPLE_FMT_S16, codec.sample_rate, &codec.ch_layout,
                                           codec.sample_fmt, codec.sample_rate, 0, nullptr);
    to_pcm.reset(made);
    if (failed < 0 || swr_init(made) < 0) sound.stream = -1;
}

// Puts the next packet of the file into the queue of its stream.
void Movie::Decoder::read_packet() {
    Owned<AVPacket> packet(av_packet_alloc());
    if (!packet || av_read_frame(file.get(), packet.get()) < 0) {
        file_over = true;  // or damaged: the film ends here either way
        return;
    }
    if (packet->stream_index == video.stream)
        video.waiting.push_back(std::move(packet));
    else if (packet->stream_index == sound.stream)
        sound.waiting.push_back(std::move(packet));
}

// Hands the decoder its next packet, or tells it that there are no more.
void Movie::Decoder::feed(Track& track) {
    while (track.waiting.empty() && !file_over) read_packet();
    if (track.waiting.empty()) {
        avcodec_send_packet(track.codec.get(), nullptr);
        return;
    }
    // A damaged packet costs its own frames, not the film.
    avcodec_send_packet(track.codec.get(), track.waiting.front().get());
    track.waiting.pop_front();
}

// Decodes into track.frame. false once the stream is over.
bool Movie::Decoder::next_frame(Track& track) {
    int result = avcodec_receive_frame(track.codec.get(), track.frame.get());
    while (result == AVERROR(EAGAIN)) {
        feed(track);
        result = avcodec_receive_frame(track.codec.get(), track.frame.get());
    }
    if (result < 0) {
        track.over = true;
        return false;
    }
    const AVFrame& frame = *track.frame;
    const double start = frame.best_effort_timestamp == AV_NOPTS_VALUE
                             ? track.end
                             : static_cast<double>(frame.best_effort_timestamp) * track.tick;
    const double length = frame.sample_rate > 0 ? static_cast<double>(frame.nb_samples) / frame.sample_rate
                                                : static_cast<double>(frame.duration) * track.tick;
    track.time = std::max(track.time, start);
    track.end = std::max(track.end, start + length);
    return true;
}

// The frame of the picture stream as ARGB.
bool Movie::Decoder::show(Image& picture) {
    const AVFrame& frame = *video.frame;
    if (frame.width <= 0 || frame.height <= 0) return false;
    to_rgb.reset(sws_getCachedContext(to_rgb.release(), frame.width, frame.height,
                                      static_cast<AVPixelFormat>(frame.format), frame.width, frame.height,
                                      AV_PIX_FMT_BGRA, SWS_BILINEAR | SWS_ACCURATE_RND, nullptr, nullptr, nullptr));
    if (!to_rgb) return false;
    picture.width = frame.width;
    picture.height = frame.height;
    picture.pixels.resize(static_cast<size_t>(frame.width) * static_cast<size_t>(frame.height));
    std::uint8_t* const planes[] = {reinterpret_cast<std::uint8_t*>(picture.pixels.data())};
    const int strides[] = {frame.width * 4};
    sws_scale(to_rgb.get(), frame.data, frame.linesize, 0, frame.height, planes, strides);
    ++picture.revision;
    return true;
}

// The pieces follow each other as on Windows. Their time stamps jitter by up to 47 ms, the files have no real gaps.
void Movie::Decoder::append_sound(std::vector<std::int16_t>& samples) const {
    const AVFrame& frame = *sound.frame;
    const auto channels = static_cast<size_t>(std::min(frame.ch_layout.nb_channels, 2));
    const size_t old = samples.size();
    samples.resize(old + static_cast<size_t>(frame.nb_samples) * channels);
    auto* out = reinterpret_cast<std::uint8_t*>(samples.data() + old);
    // FFmpeg up to 6 takes const uint8_t**, which a uint8_t** does not convert to by itself. FFmpeg 7 takes both.
    auto* const in = const_cast<const std::uint8_t**>(frame.extended_data);
    const int made = swr_convert(to_pcm.get(), &out, frame.nb_samples, in, frame.nb_samples);
    samples.resize(old + static_cast<size_t>(std::max(made, 0)) * channels);
}

std::unique_ptr<Movie> Movie::open(const std::string& path, std::string& why) {
    if (!libraries_present()) {
        why = "the FFmpeg libraries are missing (brew install ffmpeg)";
        return nullptr;
    }
    av_log_set_level(AV_LOG_QUIET);  // errors come back as codes
    auto decoder = std::make_unique<Decoder>();
    if (!decoder->open(path, why)) return nullptr;
    // NOLINTNEXTLINE(clang-analyzer-cplusplus.NewDeleteLeaks): false alarm, the pointer goes to the caller
    std::unique_ptr<Movie> movie(new Movie);
    movie->width_ = decoder->video.codec->width;
    movie->height_ = decoder->video.codec->height;
    if (decoder->sound.stream >= 0) {
        movie->rate_ = decoder->sound.codec->sample_rate;
        movie->channels_ = std::min(decoder->sound.codec->ch_layout.nb_channels, 2);
    }
    movie->decoder_ = std::move(decoder);
    return movie;
}

Movie::~Movie() = default;

bool Movie::advance(double seconds, Image& picture, std::vector<std::int16_t>& sound) {
    Track& video = decoder_->video;
    Track& audio = decoder_->sound;
    while (!video.over && video.time <= seconds)
        if (decoder_->next_frame(video) && decoder_->show(picture)) ++frames_;
    const bool has_sound = audio.stream >= 0;
    while (has_sound && !audio.over && audio.time <= seconds + kSoundLead)
        if (decoder_->next_frame(audio)) decoder_->append_sound(sound);
    return !video.over || (has_sound && (!audio.over || seconds < audio.end));
}

}  // namespace fl
