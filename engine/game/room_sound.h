// The music and the ambience of the room one stands in: they play from entering it, go on into the next room that has
// the same, and end with leaving. A playing scene only sets their level (docs/original.md).
#pragma once
#include <array>
#include <string>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/room.h"
#include "data/sounds.h"

namespace fl {

enum RoomTrack { kRoomMusic, kRoomAmbience, kRoomTracks };

// What the script of a playing scene says about one of them: the decibels it takes off each side. `named`: false if the
// script does not name it, then it is turned down.
struct RoomLevel {
    bool named = false;
    float left = 0, right = 0;
};
using RoomLevels = std::array<RoomLevel, kRoomTracks>;

// The settings for sounds and for music, 0..1.
struct Loudness {
    float sound = 1, music = 1;
};

class RoomSound {
public:
    // The mixer must outlive this. Throws std::runtime_error if the lists of sounds cannot be read.
    RoomSound(const Install& install, Mixer& mixer) : mixer_(mixer), bank_(install) {}
    ~RoomSound() { stop(); }
    RoomSound(const RoomSound&) = delete;
    RoomSound(RoomSound&&) = delete;
    RoomSound& operator=(const RoomSound&) = delete;
    RoomSound& operator=(RoomSound&&) = delete;

    // Once a picture. `room`: nullptr outside of one. `scene`: the levels of the scene that plays there, nullptr
    // without.
    void update(const Room* room, const RoomLevels* scene, double seconds, const Loudness& settings);
    void stop();  // both; the next update begins them anew
    // Its number in the mixer, a new one each time it begins; 0 for none.
    int voice(RoomTrack track) const { return tracks_[track].voice; }

private:
    struct Track {
        std::string nickname;                          // what it plays, lower case, "" for nothing
        int voice = 0;                                 // in the mixer, 0 if it cannot be heard
        std::array<float, 2> level{}, goal{}, rate{};  // decibels by side, and per second on the way to the goal
    };
    void begin(Track& track, const std::string& name, bool once);
    static void fade(Track& track, const RoomLevel* scene, double seconds);  // scene: what one that plays says

    Mixer& mixer_;
    SoundBank bank_;
    std::array<Track, kRoomTracks> tracks_;
};

}  // namespace fl
