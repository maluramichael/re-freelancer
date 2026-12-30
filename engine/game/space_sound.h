// The music of space: the `space` track of the system the player flies in, on a loop. A system with the same track goes
// on with it.
#pragma once
#include <string>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/sounds.h"

namespace fl {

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
    void update(const std::string& system, float volume);
    // Its number in the mixer, a new one each time it begins; 0 for none.
    int voice() const { return voice_; }
    const std::string& track() const { return track_; }  // nickname in lower case, "" for none

private:
    const Install& install_;
    Mixer& mixer_;
    SoundBank bank_;
    std::string system_, track_;
    int voice_ = 0;
};

}  // namespace fl
