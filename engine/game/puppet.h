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
    // Where a hardpoint or a bone is in that pose, in the space of the person. false if no part has one of that name.
    bool find(const std::string& name, Mat4& out) const;
    // Appends the person as last posed, each vertex lit by the lights of that group; the scene points into this puppet.
    void draw(Scene& scene, const Mat4& place, const Lighting& lighting, int group);

private:
    struct Part {
        Figure figure;
        MaterialLibrary materials;
        std::string joint;  // the hardpoint it shares with the body, "" for the body itself
        std::vector<Mat4> bones;
        Mat4 place;  // in the space of the person
        bool there = true;
        std::vector<Vertex> posed;
    };
    void add_part(const std::string& path, const char* joint);

    std::vector<std::unique_ptr<Part>> parts_;  // the body first
};

}  // namespace fl
