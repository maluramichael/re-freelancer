// One room of a base as a picture: the set and its props with the light baked into the vertices, seen by its camera.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "data/scenery.h"
#include "data/stage.h"
#include "game/cast.h"
#include "render/scene.h"

namespace fl {

class RoomView {
public:
    // Throws std::runtime_error if a script or a model of the room is missing or damaged.
    RoomView(const Install& install, const Room& room, const std::vector<Person>& people = {});

    // Points into this view, which must outlive the scene. The people move with `seconds`.
    Scene scene(float aspect, double seconds = 0);
    size_t people() const { return cast_->size(); }

private:
    void bake();

    Stage stage_;
    std::map<std::string, std::unique_ptr<Asset>> assets_;  // by template name
    std::vector<std::vector<Vertex>> lit_;                  // per draw
    Scene built_;
    std::unique_ptr<Cast> cast_;
};

}  // namespace fl
