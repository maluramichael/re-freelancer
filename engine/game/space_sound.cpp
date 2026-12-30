#include "game/space_sound.h"

#include "core/text.h"

namespace fl {

void SpaceSound::update(const std::string& system, float volume) {
    if (!same_name(system, system_)) {
        const std::string track = system.empty() ? std::string() : lower(load_system_music(install_, system).space);
        system_ = system;
        if (track != track_) {
            mixer_.stop(voice_);
            track_ = track;
            voice_ = track.empty() ? 0 : mixer_.play(bank_.clip(track), 0, true);
        }
    }
    mixer_.set_volume(voice_, volume * bank_.gain(track_));
}

}  // namespace fl
