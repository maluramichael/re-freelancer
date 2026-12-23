// The sound of a playing scene: what SceneRun says is heard goes into the mixer. Changes nothing in the scene, so a
// scene whose sounds are missing runs and ends just the same (docs/original.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/room.h"
#include "data/sounds.h"
#include "game/scene_run.h"

namespace fl {

class SceneSound {
public:
    // Decodes all sounds of the scene. `room`: where it plays, nullptr for none; its own music and ambience are what
    // the scripts call "backgroundmusic" and "backgroundambient". The mixer must outlive this. Throws
    // std::runtime_error if the lists of sounds cannot be read; a sound that is missing is not heard.
    SceneSound(const Install& install, const SceneRun& run, const Room* room, Mixer& mixer);
    ~SceneSound();  // ends all of them
    SceneSound(const SceneSound&) = delete;
    SceneSound(SceneSound&&) = delete;
    SceneSound& operator=(const SceneSound&) = delete;
    SceneSound& operator=(SceneSound&&) = delete;

    // Once a step of the scene; the volumes 0..1 are the settings for sounds and for music.
    void update(const SceneRun& run, float sound, float music);

private:
    struct Voice {
        SceneSounding what;  // without an event: a sound of the room, there as long as the scene
        std::string nickname;
        int number = 0;  // in the mixer, 0 if it cannot be heard
    };
    void start(const SceneSounding& what, const std::string& nickname);
    void set_level(const Voice& voice, const SceneRun& run, float sound, float music);

    Mixer& mixer_;
    SoundBank bank_;
    std::vector<Voice> voices_;
};

}  // namespace fl
