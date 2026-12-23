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
    // A person whose files cannot be read is left out, so that the room is still there.
    Cast(const Install& install, const Stage& stage, const std::vector<Person>& people);

    // Appends them as they are at `seconds`; the scene points into this cast. Those a film sends away stay out.
    void add(Scene& scene, double seconds, const SceneView* film = nullptr);
    size_t size() const { return actors_.size(); }

private:
    struct Actor {
        std::unique_ptr<Puppet> puppet;
        std::string marker;  // lower case
        Mat4 place;
        std::vector<std::pair<double, std::string>> cues;  // when which motion begins, lower case
        double length = 0;                                 // of the script, then it starts over
    };
    std::vector<Layer> begun(const Actor& actor, double seconds) const;  // the motions running by then
    void light(const Stage& stage, const Actor& actor);

    std::vector<Actor> actors_;
    std::map<std::string, Motion> motions_;
    std::vector<Vec3> shades_;  // per actor: the light at their place
};

}  // namespace fl
