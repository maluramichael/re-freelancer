#include "audio/cross_fade.h"

#include <algorithm>
#include <utility>

namespace fl {

void CrossFade::play(Track track, double seconds) {
    for (Part& part : parts_)
        if (part.voice == voice_) {
            part.target = 0;
            part.left = seconds;
        }
    voice_ = mixer_.play(std::move(track.clip), 0, track.loop);
    if (!voice_) return;
    Part part;
    part.voice = voice_;
    part.gain = track.gain;
    part.left = seconds;
    parts_.push_back(part);
}

void CrossFade::cut() {
    for (const Part& part : parts_) mixer_.stop(part.voice);
    parts_.clear();
    voice_ = 0;
}

// The loudness goes in a straight line, not the decibels: freelancer.exe 0x0042a6b0.
void CrossFade::step(double seconds, float volume) {
    for (Part& part : parts_) {
        part.level = part.left > seconds ? part.level + (part.target - part.level) * seconds / part.left : part.target;
        part.left = std::max(0.0, part.left - seconds);
        if (part.level <= 0 && part.target <= 0)
            mixer_.stop(part.voice);
        else
            mixer_.set_volume(part.voice, volume * part.gain * static_cast<float>(part.level));
    }
    parts_.erase(std::remove_if(parts_.begin(), parts_.end(), [&](const Part& p) { return !mixer_.playing(p.voice); }),
                 parts_.end());
}

}  // namespace fl
