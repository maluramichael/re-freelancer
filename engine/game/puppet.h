// One person put together from the files of their parts, posed by the motions they make.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "assets/figure.h"
#include "assets/material.h"
#include "assets/motion.h"
#include "data/people.h"
#include "data/stage.h"
#include "render/scene.h"

namespace fl {

class Puppet {
public:
    // Throws std::runtime_error if a file of the person cannot be read.
    explicit Puppet(const Person& person);

    // `walks`: see pose() in assets/motion.h.
    void pose(const std::vector<Layer>& layers, bool walks);
    // Turns joints of the pose towards points. Target and upward in the space of the person, front and up the axes of
    // the bone as the scripts name them. A bone no part has is left out. Joints nearer the hips turn first, so that
    // a torso that turns does not carry a head past what it looks at; looks of one bone stay in their order.
    void aim(std::vector<Aim> aims);
    // Where a hardpoint or a bone is in that pose, in the space of the person. false if no part has one of that name.
    bool find(const std::string& name, Mat4& out) const;
    // Appends the person as last posed, each vertex lit by the lights of that group; the scene points into this puppet.
    void draw(Scene& scene, const Mat4& place, const Lighting& lighting, int group);
    // The box around the person as last drawn, in the space of the scene.
    Vec3 low() const { return low_; }
    Vec3 high() const { return high_; }

private:
    struct Part {
        Figure figure;
        MaterialLibrary materials;
        std::string joint;  // the hardpoint it shares with the body, "" for the body itself
        std::vector<Mat4> bones;
        Mat4 place;  // in the space of the person
        Mat4 made;   // the place in the pose the mesh was made in
        bool there = true;
        std::vector<Vertex> posed;
    };
    void add_part(const std::string& path, const char* joint);
    void aim_one(Aim aim);
    int depth(const std::string& bone) const;  // joints between it and the root of its part, 0 for an unknown one
    void join();                               // puts the other parts on the body as it is posed

    std::vector<std::unique_ptr<Part>> parts_;  // the body first
    Vec3 low_, high_;
};

}  // namespace fl
