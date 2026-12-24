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

void RoomSound::update(const Room* room, const RoomLevels* scene, double seconds, float sound, float music) {
    for (int i = 0; i < kRoomTracks; ++i) {
        Track& track = tracks_[i];
        std::string name;
        bool once = false;
        if (room) {
            name = lower(i == kRoomMusic ? room->music : room->ambience);
            once = i == kRoomMusic ? room->music_once : room->ambience_once;
        }
        if (name != track.nickname) {
            mixer_.stop(track.voice);
            track = Track();
            track.nickname = name;
            if (!name.empty()) track.voice = mixer_.play(bank_.clip(name), 0, !once);
        }
        if (scene && (*scene)[i].named) {
            track.level = track.goal = {(*scene)[i].left, (*scene)[i].right};
        } else {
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
        const SoundDef* known = bank_.find(track.nickname);
        const float volume = (known && known->music ? music : sound) * bank_.gain(track.nickname);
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
