// The people of a room: their parts put together at their places, moving as their scripts say.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/figure.h"
#include "assets/material.h"
#include "assets/motion.h"
#include "data/install.h"
#include "data/people.h"
#include "data/stage.h"
#include "render/scene.h"

namespace fl {

class Cast {
public:
    // A person whose files cannot be read is left out, so that the room is still there.
    Cast(const Install& install, const Stage& stage, const std::vector<Person>& people);

    // Appends them as they are at `seconds`; the scene points into this cast.
    void add(Scene& scene, double seconds);
    size_t size() const { return actors_.size(); }

private:
    struct Part {
        Figure figure;
        MaterialLibrary materials;
        std::string joint;  // the hardpoint it shares with the body, "" for the body itself
        std::vector<Vertex> posed;
    };
    struct Actor {
        std::vector<std::unique_ptr<Part>> parts;  // the body first
        Mat4 place;
        std::vector<std::pair<double, std::string>> cues;  // when which motion begins, lower case
        double length = 0;                                 // of the script, then it starts over
    };
    static void add_part(Actor& actor, const std::string& path, const char* joint);
    std::vector<Layer> begun(const Actor& actor, double seconds) const;  // the motions running by then
    static void draw_part(Scene& scene, Part& part, const Mat4& place, std::uint32_t shade);
    void light(const Stage& stage, const Actor& actor);

    std::vector<Actor> actors_;
    std::map<std::string, Motion> motions_;
    std::vector<Vec3> shades_;  // per actor: the light at their place
};

}  // namespace fl
