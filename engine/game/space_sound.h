// The music of space: the track for what goes on around the player, of the system, of the zone they are in or of the
// mission (docs/original.md, music of space). While the track stays the same it goes on.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include "audio/cross_fade.h"
#include "audio/mixer.h"
#include "data/fields.h"
#include "data/install.h"
#include "data/sounds.h"

namespace fl {

// What a mission asks for in place of the music of the system, "" where it leaves the system's.
struct MissionMusic {
    SystemMusic tracks;
    std::string motif;  // goes before all three
    bool once = false;  // no loop; at the end of the track the system has its music back, all of it
    float fade = -1;    // seconds of the cross-fade, below 0 for the usual 3
};

// What goes on around the player.
struct Situation {
    bool clash = false;    // since the last update, Skirmish::take_clash()
    bool jumping = false;  // in the tunnel of a jump
    Vec3 position;
    std::function<bool()> danger;  // whether somebody hostile is on the scanner; asked now and then only
};

enum class Mood { Space, Danger, Battle, Motif, Silence };

// Which kind of music it is time for (freelancer.exe 0x00554eb0). After every change nothing changes for 10 s, up or
// down, and in a battle these begin anew with each clash. Only the motif of a mission waits for nothing.
class MusicMood {
public:
    static constexpr double kHold = 10;  // MUSIC_CROSS_FADE_DELAY of DATA/Constants.ini
    static constexpr double kLook = 2;   // between two looks at the scanner

    // Once a picture. false while nothing may change, the track of a zone or of the mission neither.
    bool step(const Situation& now, const MissionMusic& mission, double seconds);
    Mood mood() const { return mood_; }

private:
    Mood mood_ = Mood::Space;
    bool held_ = false, danger_ = false;
    double held_for_ = 0, since_look_ = kLook;
};

// `zone`: what the zone around the player plays, "" for none; it stands for the system's track for space only.
std::string track_for(const SystemMusic& system, const MissionMusic& mission, const std::string& zone, Mood mood);

class SpaceSound {
public:
    // Both must outlive this. Throws std::runtime_error if the lists of sounds cannot be read.
    SpaceSound(const Install& install, Mixer& mixer)
        : install_(install), mixer_(mixer), bank_(install), playing_(mixer) {}

    struct Tick {
        double seconds = 0;  // since the last one
        float volume = 1;    // the setting for music, 0..1
    };
    // Once a picture. `system`: the one the player flies in, "" where space has no music (on a base, in a film).
    void update(const std::string& system, const MissionMusic& mission, const Situation& now, Tick tick);
    // The track has run out: what the mission asked for is over.
    bool ended() const { return voice() && !mixer_.playing(voice()); }
    // Its number in the mixer, a new one each time it begins; 0 for none.
    int voice() const { return playing_.voice(); }
    const std::string& track() const { return track_; }  // nickname in lower case, "" for none

private:
    void enter(const std::string& system);

    const Install& install_;
    Mixer& mixer_;
    SoundBank bank_;
    CrossFade playing_;
    std::string system_, track_;
    std::string known_;  // the system of the next two, also while the player is on a base
    SystemMusic music_;
    std::vector<Zone> zones_;  // those with music
    MusicMood mood_;
};

}  // namespace fl
