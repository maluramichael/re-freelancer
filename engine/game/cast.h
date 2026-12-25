// The people of a room: their parts put together at their places, moving as their scripts say.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/motion.h"
#include "data/install.h"
#include "data/people.h"
#include "data/stage.h"
#include "game/puppet.h"
#include "render/scene.h"

namespace fl {

class SceneView;

class Cast {
public:
    struct Cue {
        double at = 0;       // seconds into the script
        std::string motion;  // lower case
        double blend = 0;    // seconds it takes to take over, "trans_time"
    };
    // The motions running `seconds` after the start, of a script that is `length` long and starts over: each takes over
    // from those before it in its blend time, across the start over as well.
    static std::vector<Layer> running(const std::vector<Cue>& cues, const std::map<std::string, Motion>& motions,
                                      double length, double seconds);

    // A person whose files cannot be read is left out, so that the room is still there.
    Cast(const Install& install, const Stage& stage, const std::vector<Person>& people);

    // Appends them as they are at `seconds`; the scene points into this cast. Those a film sends away stay out.
    void add(Scene& scene, double seconds, const Lighting& lighting, const SceneView* film = nullptr);
    size_t size() const { return actors_.size(); }
    // The box around the person given at that index, as last added; false if they were left out or sent away.
    bool bounds(size_t person, Vec3& low, Vec3& high) const;

private:
    struct Actor {
        std::unique_ptr<Puppet> puppet;
        std::string marker;  // lower case
        size_t person = 0;   // the index it was given at
        bool drawn = false;
        Mat4 place;
        std::vector<Cue> cues;  // by time
        double length = 0;      // of the script, then it starts over
    };

    std::vector<Actor> actors_;
    std::map<std::string, Motion> motions_;
};

}  // namespace fl
