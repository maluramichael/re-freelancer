// The sound of a playing scene: what SceneRun says is heard goes into the mixer. Changes nothing in the scene, so a
// scene whose sounds are missing runs and ends just the same (docs/original.md).
#pragma once
#include <map>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/sounds.h"
#include "game/room_sound.h"
#include "game/scene_run.h"

namespace fl {

class SceneSound {
public:
    // Decodes all sounds of the scene. The mixer must outlive this. Throws std::runtime_error if the lists of sounds
    // cannot be read; a sound that is missing is not heard.
    SceneSound(const Install& install, const SceneRun& run, Mixer& mixer);
    ~SceneSound();  // ends all of them
    SceneSound(const SceneSound&) = delete;
    SceneSound(SceneSound&&) = delete;
    SceneSound& operator=(const SceneSound&) = delete;
    SceneSound& operator=(SceneSound&&) = delete;

    // Once a step of the scene; the volumes 0..1 are the settings for sounds and for music.
    void update(const SceneRun& run, float sound, float music);
    // What the scripts call "backgroundmusic" and "backgroundambient" are the music and the ambience of the room, which
    // RoomSound plays; this is the level the scene gives them.
    const RoomLevels& room_levels() const { return levels_; }

private:
    struct Voice {
        SceneSounding what;
        std::string nickname;
        int number = 0;  // in the mixer, 0 if it cannot be heard
        bool speech = false;
    };
    void end(const Voice& voice);
    void start(const SceneSounding& what, const std::string& nickname);
    void set_level(const Voice& voice, const SceneRun& run, float sound, float music);
    void set_room_levels(const SceneRun& run);

    Mixer& mixer_;
    SoundBank bank_;
    std::vector<Voice> voices_;
    std::array<const SceneEntity*, kRoomTracks> room_{};  // the entities that stand for the room's, nullptr without
    RoomLevels levels_;
};

}  // namespace fl
