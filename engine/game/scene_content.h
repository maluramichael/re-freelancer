// The part of a scene that can be read before its room, ship and audio are active.
#pragma once
#include "data/scene_script.h"
#include "game/puppet.h"

namespace fl {

struct SceneContent {
    SceneContent(const Install& install, const std::string& path, bool room_effects, RoomAssets& assets);
    SceneScript script;
    MotionSet motions;
    std::vector<std::unique_ptr<Puppet>> people;  // by index into script.entities
};

}  // namespace fl
