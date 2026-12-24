#include "game/room_sound.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"

namespace fl {
namespace {

// Where a scene turns down what its script does not name, and how long it takes there and back (freelancer.exe
// 0x005ce05c and 0x005ce060; the original has a second branch with other levels, not read, docs/original.md).
constexpr float kUnnamed = -20.0f, kFade = 2.5f;

}  // namespace

// Another sound than the one that plays: it begins; the same one goes on.
void RoomSound::begin(Track& track, const std::string& name, bool once) {
    if (name == track.nickname) return;
    mixer_.stop(track.voice);
    track = Track();
    track.nickname = name;
    if (!name.empty()) track.voice = mixer_.play(bank_.clip(name), 0, !once);
}

// A level the scene gives is taken at once; to turned down and back it goes step by step.
void RoomSound::fade(Track& track, const RoomLevel* scene, double seconds) {
    if (scene && scene->named) {
        track.level = track.goal = {scene->left, scene->right};
        return;
    }
    const float to = scene ? kUnnamed : 0.0f;
    for (int side = 0; side < 2; ++side) {
        if (track.goal[side] != to) {
            track.goal[side] = to;
            track.rate[side] = std::fabs(to - track.level[side]) / kFade;
        }
        const float step = track.rate[side] * static_cast<float>(seconds);
        track.level[side] += std::max(-step, std::min(step, to - track.level[side]));
    }
}

void RoomSound::update(const Room* room, const RoomLevels* scene, double seconds, const Loudness& settings) {
    begin(tracks_[kRoomMusic], room ? lower(room->music) : std::string(), room && room->music_once);
    begin(tracks_[kRoomAmbience], room ? lower(room->ambience) : std::string(), room && room->ambience_once);
    for (int i = 0; i < kRoomTracks; ++i) {
        Track& track = tracks_[i];
        fade(track, scene ? &(*scene)[i] : nullptr, seconds);
        const SoundDef* known = bank_.find(track.nickname);
        const float volume = (known && known->music ? settings.music : settings.sound) * bank_.gain(track.nickname);
        mixer_.set_sides(track.voice, volume * decibel(track.level[0]), volume * decibel(track.level[1]));
    }
}

void RoomSound::stop() {
    for (Track& track : tracks_) {
        mixer_.stop(track.voice);
        track = Track();
    }
}

}  // namespace fl
