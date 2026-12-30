// The music of space: the `space` track of the system the player flies in, on a loop, or what a mission asks for in its
// place (docs/original.md, Act_PlayMusic). While the track stays the same it goes on.
#pragma once
#include <string>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/sounds.h"

namespace fl {

// What a mission asks for in place of the music of the system, "" where it leaves the system's.
struct MissionMusic {
    SystemMusic tracks;
    std::string motif;  // goes before all three
    bool once = false;  // no loop; at the end of the track the system has its music back, all of it
    // ponytail: seconds of the cross-fade, below 0 for the usual 3; kept for FRL-7481, the change is a cut until then.
    float fade = -1;
};

class SpaceSound {
public:
    // Both must outlive this. Throws std::runtime_error if the lists of sounds cannot be read.
    SpaceSound(const Install& install, Mixer& mixer) : install_(install), mixer_(mixer), bank_(install) {}
    ~SpaceSound() { mixer_.stop(voice_); }
    SpaceSound(const SpaceSound&) = delete;
    SpaceSound(SpaceSound&&) = delete;
    SpaceSound& operator=(const SpaceSound&) = delete;
    SpaceSound& operator=(SpaceSound&&) = delete;

    // Once a picture. `system`: the one the player flies in, "" where space has no music (on a base, in a film).
    // `volume`: the setting for music, 0..1.
    void update(const std::string& system, const MissionMusic& mission, float volume);
    // The track has run out: what the mission asked for is over.
    bool ended() const { return voice_ && !mixer_.playing(voice_); }
    // Its number in the mixer, a new one each time it begins; 0 for none.
    int voice() const { return voice_; }
    const std::string& track() const { return track_; }  // nickname in lower case, "" for none

private:
    const Install& install_;
    Mixer& mixer_;
    SoundBank bank_;
    std::string system_, track_;
    SystemMusic music_;  // of system_
    int voice_ = 0;
};

}  // namespace fl
