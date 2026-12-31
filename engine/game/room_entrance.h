// A script a room plays by itself, seen by cameras of its own: at an equipment dealer the ship floats to its place and
// carts bring goods, on a planet the ship comes down on its pad and takes off again. What it has brought stays until
// the player leaves (docs/original.md).
#pragma once
#include <memory>
#include <string>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/stage.h"
#include "game/own_ship.h"
#include "game/scene_sound.h"
#include "game/scene_view.h"

namespace fl {

class RoomEntrance {
public:
    // `script` as the room names it, the stage is that of the room. Throws std::runtime_error if the script cannot be
    // read.
    RoomEntrance(const Install& install, const Stage& stage, const std::string& script,
                 std::shared_ptr<const OwnShip> ship, std::shared_ptr<RoomAssets> assets = nullptr);

    void hear_with(const Install& install, Mixer& mixer);  // silent without

    void step(float sound, float music);  // one kTick; the volumes are 0..1
    void finish();                        // everything is where the script would have left it
    // A key that ends it. The first moments take none (kNoSkip); false if it does not play.
    bool skip();
    // While it plays, nullptr once it is over.
    SceneView* film() { return over_ ? nullptr : &view_; }
    // Appends what it has left in the room; the scene points into this.
    void add(Scene& scene) { view_.add(scene); }

private:
    void leave();

    SceneView view_;
    std::unique_ptr<SceneSound> sound_;
    bool over_ = false;
};

}  // namespace fl
