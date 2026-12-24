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
#include "game/effect_library.h"
#include "game/puppet.h"
#include "game/scene_run.h"
#include "render/scene.h"

namespace fl {

class SceneView {
public:
    // `path`: the full path of the script. `taken`: lower-case names of places in the set whose own people the scene
    // sends away or plays itself. The stage is that of the room. Throws std::runtime_error
    // if the script cannot be read; a person or a prop whose files are missing is left out.
    SceneView(const Install& install, const Stage& stage, const std::string& path, std::set<std::string> taken = {});

    void step();
    const SceneRun& run() const { return *run_; }
    bool takes(const std::string& marker) const { return taken_.count(marker) > 0; }
    // Appends its people and props; the scene points into this view.
    void add(Scene& scene);
    size_t people() const { return puppets_.size(); }
    size_t particles() const;  // alive
    // Where a hardpoint or a bone of an entity is now, in its own space. false if it has none of that name.
    bool find(const std::string& entity, const std::string& part, Mat4& out);

private:
    struct Actor {
        std::unique_ptr<Puppet> puppet;
        double posed = -1;  // the time of its pose
    };
    struct Glow {
        EffectAsset* asset = nullptr;  // in effects_
        std::unique_ptr<ParticleSystem> system;
        double age = 0;  // of the system, seconds
    };
    void pose(Actor& actor, const std::string& name);
    int group_of(const std::string& name) const;

    std::set<std::string> taken_;
    std::map<std::string, Motion> motions_;
    std::map<std::string, Actor> puppets_;                 // by the lower-case name of the entity
    std::map<std::string, std::unique_ptr<Asset>> props_;  // by template
    std::map<std::string, const Asset*> models_;           // by the lower-case name of the entity
    std::map<std::string, std::vector<LitDraw>> lit_;      // of the models, by the same name
    EffectLibrary effects_;                                // ponytail: read anew for every scene that has effects
    std::map<std::string, Glow> glows_;                    // by the lower-case name of the entity
    std::unique_ptr<SceneRun> run_;                        // last: it asks the others for hardpoints
};

}  // namespace fl
