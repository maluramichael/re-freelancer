#include "game/space_sound.h"

#include "core/text.h"

namespace fl {

void SpaceSound::update(const std::string& system, const MissionMusic& mission, float volume) {
    if (!same_name(system, system_)) {
        music_ = system.empty() ? SystemMusic() : load_system_music(install_, system);
        system_ = system;
    }
    std::string track;
    if (!system.empty()) track = !mission.motif.empty() ? mission.motif : mission.tracks.space;
    if (track.empty()) track = music_.space;
    track = lower(track);
    if (track != track_ || ended()) {
        mixer_.stop(voice_);
        track_ = track;
        voice_ = track.empty() ? 0 : mixer_.play(bank_.clip(track), 0, !mission.once);
    }
    mixer_.set_volume(voice_, volume * bank_.gain(track_));
}

}  // namespace fl
