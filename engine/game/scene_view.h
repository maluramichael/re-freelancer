// A scene script played in a room: its people and props over the set, seen by its own cameras.
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/scenery.h"
#include "data/stage.h"
#include "game/lit_draw.h"
#include "game/puppet.h"
#include "game/scene_run.h"
#include "render/scene.h"

namespace fl {

class SceneView {
public:
    // `path`: the full path of the script. `taken`: lower-case names of places in the set whose own people the scene
    // sends away or plays itself. The stage is that of the room and must outlive the view. Throws std::runtime_error
    // if the script cannot be read; a person or a prop whose files are missing is left out.
    SceneView(const Install& install, const Stage& stage, const std::string& path, std::set<std::string> taken = {});

    void step() { run_->step(); }
    const SceneRun& run() const { return *run_; }
    bool takes(const std::string& marker) const { return taken_.count(marker) > 0; }
    // Appends its people and props; the scene points into this view.
    void add(Scene& scene);
    size_t people() const { return puppets_.size(); }

private:
    struct Actor {
        std::unique_ptr<Puppet> puppet;
        double posed = -1;  // the time of its pose
    };
    void pose(Actor& actor, const std::string& name);
    bool find(const std::string& entity, const std::string& part, Mat4& out);
    int group_of(const std::string& name) const;

    const Stage& stage_;
    std::set<std::string> taken_;
    std::map<std::string, Motion> motions_;
    std::map<std::string, Actor> puppets_;                 // by the lower-case name of the entity
    std::map<std::string, std::unique_ptr<Asset>> props_;  // by template
    std::map<std::string, const Asset*> models_;           // by the lower-case name of the entity
    std::map<std::string, std::vector<LitDraw>> lit_;      // of the models, by the same name
    std::unique_ptr<SceneRun> run_;                        // last: it asks the others for hardpoints
};

}  // namespace fl
