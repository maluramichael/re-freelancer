// One room of a base as a picture: the set and its props with the light baked into the vertices, seen by its camera.
// A film brings lights of its own and switches them; what they reach is baked again.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "data/scenery.h"
#include "data/stage.h"
#include "game/cast.h"
#include "game/lit_draw.h"
#include "game/own_ship.h"
#include "game/room_assets.h"
#include "game/scene_view.h"
#include "render/scene.h"
#include "ui/painter.h"

namespace fl {

struct RoomSetup {
    std::shared_ptr<EffectLibrary> effects;
    std::shared_ptr<RoomAssets> assets;
    Stage stage;
};

class RoomView {
public:
    // Throws std::runtime_error if a script or a model of the room is missing or damaged.
    RoomView(const Install& install, const Room& room, const std::vector<Person>& people = {},
             std::shared_ptr<EffectLibrary> effects = nullptr);
    RoomView(const Install& install, const Room& room, const std::vector<Person>& people, RoomSetup setup);

    // Points into this view, which must outlive the scene. The people and the set move with `seconds`.
    // With a film its people are there too and its camera looks.
    Scene scene(float aspect, double seconds = 0, SceneView* film = nullptr, Culling culling = Culling::Frustum);
    // One kTick of the particle effects of the room's ambient scripts: smoke, fire, steam.
    void step();
    // Their particles. After all else of the picture: they test the depth of what stands and leave none.
    void add_effects(Scene& scene);
    size_t particles() const;  // of those effects, alive
    const Stage& stage() const { return stage_; }
    size_t people() const { return cast_->size(); }
    // The ship the player flies: it stands on its place, if the room has one, while no film has taken it.
    void set_ship(std::shared_ptr<const OwnShip> ship) { ship_ = std::move(ship); }

    // Who is there beside the fixtures, each with a place of this set; those who cannot be shown are left out.
    void seat(const Install& install, const std::vector<Guest>& guests);
    const std::vector<Guest>& guests() const { return guests_; }
    // Where each of them is in the picture of the last scene(), in shares of it; no width if not in it.
    const std::vector<Box>& guest_boxes() const { return boxes_; }

private:
    // A model of the set with parts that move, and its draws in built_.
    struct Mover {
        const Asset* asset = nullptr;
        const Motion* motion = nullptr;
        Mat4 world;
        size_t first = 0;
    };

    void add_ship(Scene& scene, const Lighting& lighting);

    Stage stage_;
    std::shared_ptr<RoomAssets> assets_;
    std::map<std::string, std::shared_ptr<const Asset>> models_;  // by template name
    std::vector<LitDraw> lit_;                                    // per draw
    std::vector<const StageModel*> of_;                           // per draw: the model of the set it belongs to
    Scene built_;                                                 // unlit
    std::vector<Mover> movers_;
    std::shared_ptr<const OwnShip> ship_;
    const Mat4* berth_ = nullptr;    // in stage_: the place of the ship, nullptr if the room has none
    std::vector<LitDraw> ship_lit_;  // per draw of the ship
    std::unique_ptr<Cast> cast_;
    std::unique_ptr<Cast> crowd_;  // the guests
    std::vector<std::unique_ptr<SceneView>> ambient_;
    std::vector<Guest> guests_;
    std::vector<Box> boxes_;
};

}  // namespace fl
