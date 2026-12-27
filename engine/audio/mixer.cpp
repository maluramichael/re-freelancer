#include "audio/mixer.h"

#include <algorithm>
#include <cmath>

namespace fl {

int Mixer::add(Voice voice) {
    const std::lock_guard<std::mutex> guard(lock_);
    voice.number = ++last_;
    voices_.push_back(std::move(voice));
    return last_;
}

int Mixer::play(std::shared_ptr<const Clip> clip, float volume, bool loop, double from) {
    if (!clip || !clip->frames()) return 0;
    if (ahead_ && !loop && plays_once(clip.get())) return 0;
    Voice voice;
    const auto length = static_cast<double>(clip->frames());
    voice.at = std::max(0.0, from) * clip->rate;
    if (voice.at >= length) {
        if (!loop) return 0;
        voice.at = std::fmod(voice.at, length);
    }
    voice.clip = std::move(clip);
    voice.sides = {volume, volume};
    voice.loop = loop;
    return add(std::move(voice));
}

bool Mixer::plays_once(const Clip* clip) const {
    const std::lock_guard<std::mutex> guard(lock_);
    return std::any_of(voices_.begin(), voices_.end(), [&](const Voice& v) { return v.clip.get() == clip && !v.loop; });
}

int Mixer::say(std::shared_ptr<const Clip> clip, float volume, double from) {
    if (ahead_ && playing(line_)) return 0;
    const int voice = play(std::move(clip), volume, false, from);
    if (voice) line_ = voice;
    return voice;
}

int Mixer::open_stream(int rate, int channels, float volume) {
    Voice voice;
    voice.stream.rate = rate;
    voice.stream.channels = channels;
    voice.sides = {volume, volume};
    return add(std::move(voice));
}

Mixer::Voice* Mixer::find(int number) {
    for (Voice& voice : voices_)
        if (voice.number == number) return &voice;
    return nullptr;
}

void Mixer::push(int voice, const std::vector<std::int16_t>& samples) {
    const std::lock_guard<std::mutex> guard(lock_);
    if (Voice* found = find(voice)) {
        std::vector<std::int16_t>& queue = found->stream.samples;
        queue.insert(queue.end(), samples.begin(), samples.end());
    }
}

void Mixer::stop(int voice) {
    const std::lock_guard<std::mutex> guard(lock_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [&](const Voice& v) { return v.number == voice; }),
                  voices_.end());
}

void Mixer::hold() {
    const std::lock_guard<std::mutex> guard(lock_);
    for (Voice& voice : voices_) voice.held = true;
}

void Mixer::resume() {
    const std::lock_guard<std::mutex> guard(lock_);
    for (Voice& voice : voices_) voice.held = false;
}

void Mixer::drop_held() {
    const std::lock_guard<std::mutex> guard(lock_);
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.held; }), voices_.end());
}

void Mixer::set_sides(int voice, float left, float right) {
    const std::lock_guard<std::mutex> guard(lock_);
    if (Voice* found = find(voice)) found->sides = {left, right};
}

size_t Mixer::voices() const {
    const std::lock_guard<std::mutex> guard(lock_);
    return voices_.size();
}

bool Mixer::playing(int voice) const {
    const std::lock_guard<std::mutex> guard(lock_);
    return std::any_of(voices_.begin(), voices_.end(), [&](const Voice& v) { return v.number == voice; });
}

double Mixer::played(int voice) const {
    const std::lock_guard<std::mutex> guard(lock_);
    for (const Voice& v : voices_)
        if (v.number == voice && !v.clip) return static_cast<double>(v.taken) / v.stream.rate;
    return 0;
}

bool Mixer::add_voice(Voice& voice, std::vector<float>& sum) {
    const Clip& source = voice.clip ? *voice.clip : voice.stream;
    const auto channels = static_cast<size_t>(source.channels);
    const size_t length = source.frames();
    const double step = static_cast<double>(source.rate) / kRate;
    for (size_t i = 0; i + 1 < sum.size(); i += 2) {
        if (voice.at >= static_cast<double>(length)) {
            if (!voice.loop) break;
            voice.at -= static_cast<double>(length);
        }
        const auto index = static_cast<size_t>(voice.at);
        const size_t next = index + 1 < length ? index + 1 : (voice.loop ? 0 : index);
        const auto part = static_cast<float>(voice.at - static_cast<double>(index));
        for (size_t side = 0; side < 2; ++side) {
            const size_t channel = std::min(side, channels - 1);
            const float a = source.samples[index * channels + channel];
            const float b = source.samples[next * channels + channel];
            sum[i + side] += (a + (b - a) * part) * voice.sides[side];
        }
        voice.at += step;
    }
    if (voice.clip) return voice.loop || voice.at < static_cast<double>(length);
    // A stream forgets what was played.
    const auto played = std::min(static_cast<size_t>(voice.at), length);
    voice.stream.samples.erase(voice.stream.samples.begin(),
                               voice.stream.samples.begin() + static_cast<std::ptrdiff_t>(played * channels));
    voice.at -= static_cast<double>(played);
    voice.taken += played;
    return true;
}

void Mixer::mix(std::int16_t* out, size_t frames) {
    std::vector<float> sum(frames * 2, 0.0f);
    {
        const std::lock_guard<std::mutex> guard(lock_);
        voices_.erase(
            std::remove_if(voices_.begin(), voices_.end(), [&](Voice& v) { return !v.held && !add_voice(v, sum); }),
            voices_.end());
    }
    for (size_t i = 0; i < sum.size(); ++i)
        out[i] = static_cast<std::int16_t>(std::min(32767.0f, std::max(-32768.0f, sum[i])));
}

}  // namespace fl
