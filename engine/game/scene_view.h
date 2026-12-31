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
#include "game/effect_library.h"
#include "game/lit_draw.h"
#include "game/own_ship.h"
#include "game/puppet.h"
#include "game/scene_content.h"
#include "game/scene_run.h"
#include "render/scene.h"

namespace fl {

// The first moments of a scene take no key: the one that led into the room may still be held and repeat.
constexpr double kNoSkip = 0.5;  // seconds

// What a script takes the place of in its room.
struct SceneRole {
    std::set<std::string> taken;  // lower-case names of places whose own people the scene sends away or plays itself
    // It runs next to the player in the room as it is (Act_AddAmbient): what it names of the room's own set
    // ("Set_...") is not drawn a second time.
    bool beside = false;
    std::shared_ptr<const OwnShip> ship;  // of the player
    // The ambient script of a room as the room plays it: only its particle effects, the room draws the rest itself. It
    // starts over when it is over (assumption: many are shorter than a stay may be, and the smoke does not end).
    bool room_effects = false;
    std::shared_ptr<EffectLibrary> effects;  // the caller's, nullptr for one of its own
    std::shared_ptr<RoomAssets> assets;
};

struct SceneSource {
    std::string path;
    std::unique_ptr<SceneContent> prepared;
};

class SceneView {
public:
    // `path`: the full path of the script. The stage is that of the room. Throws std::runtime_error if the script
    // cannot be read; a person or a prop whose files are missing is left out.
    SceneView(const Install& install, const Stage& stage, const std::string& path, SceneRole role = {});
    SceneView(const Install& install, const Stage& stage, SceneSource source, SceneRole role);

    void step();
    const SceneRun& run() const { return *run_; }
    bool takes(const std::string& marker) const { return taken_.count(marker) > 0; }
    // Appends its people and props; the scene points into this view.
    void add(Scene& scene);
    // Whether the script has taken the player's ship from its place in the room, and where its feet are then.
    bool has_ship() const { return !ship_name_.empty(); }
    Mat4 ship_place() const { return run_->world(ship_name_); }
    // The script is over and its props stay where they are. Its people and effects go, and the ship is the room's
    // again.
    void leave_props();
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
        std::string entity;            // of the script, lower case: when it runs and how strong
        EffectAsset* asset = nullptr;  // in effects_
        const Mat4* nozzle = nullptr;  // in ship_, of a flame there; without, it plays where its entity is
        std::unique_ptr<ParticleSystem> system;
        double age = 0;  // of the system, seconds
        std::uint32_t seed = 0;
    };
    // A person, an effect or a model of the script.
    void add_entity(const Install& install, const SceneEntity& entity, RoomAssets& assets);
    void add_glow(const std::string& name, const std::string& effect, const Mat4* nozzle);
    void step_glow(Glow& glow);
    Mat4 place_of(const Glow& glow) const;
    void pose(Actor& actor, const std::string& name);
    LitBy lit_by(const std::string& name) const;
    std::unique_ptr<SceneRun> make_run(SceneScript script, const Stage& stage, MotionSet motions = {});
    Mat4 seat_of(const std::string& name) const { return name == ship_name_ ? ship_->seat : Mat4{}; }

    std::set<std::string> taken_;
    std::shared_ptr<const OwnShip> ship_;
    std::string ship_name_;                 // the lower-case name of its entity, "" if the script has none
    std::map<std::string, Actor> puppets_;  // by the lower-case name of the entity
    std::map<std::string, std::shared_ptr<const Asset>> props_;  // by template
    std::map<std::string, const Asset*> models_;                 // by the lower-case name of the entity
    std::map<std::string, std::vector<LitDraw>> lit_;            // of the models, by the same name
    std::shared_ptr<EffectLibrary> effects_;
    std::vector<Glow> glows_;
    std::unique_ptr<Stage> again_;   // of a script that starts over: the places and lights it runs with
    std::unique_ptr<SceneRun> run_;  // last: it asks the others for hardpoints
};

}  // namespace fl
