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
#include "game/scene_view.h"
#include "render/scene.h"

namespace fl {

class RoomView {
public:
    // Throws std::runtime_error if a script or a model of the room is missing or damaged.
    RoomView(const Install& install, const Room& room, const std::vector<Person>& people = {});

    // Points into this view, which must outlive the scene. The people and the set move with `seconds`.
    // With a film its people are there too and its camera looks.
    Scene scene(float aspect, double seconds = 0, SceneView* film = nullptr);
    const Stage& stage() const { return stage_; }
    size_t people() const { return cast_->size(); }

private:
    // A model of the set with parts that move, and its draws in built_.
    struct Mover {
        const Asset* asset = nullptr;
        const Motion* motion = nullptr;
        Mat4 world;
        size_t first = 0;
    };

    Stage stage_;
    std::map<std::string, std::unique_ptr<Asset>> assets_;  // by template name
    std::vector<LitDraw> lit_;                              // per draw
    std::vector<int> groups_;                               // per draw: its "lt_grp"
    Scene built_;                                           // unlit
    std::vector<Mover> movers_;
    std::unique_ptr<Cast> cast_;
};

}  // namespace fl
