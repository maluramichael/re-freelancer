#include "game/room_entrance.h"

#include <cstdio>
#include <stdexcept>
#include <utility>

#include "core/files.h"

namespace fl {
namespace {

std::string path_of(const Install& install, const std::string& script) {
    const std::string path = resolve(install.data_dir, script);
    if (path.empty()) missing_file(script);
    return path;
}

}  // namespace

RoomEntrance::RoomEntrance(const Install& install, const Stage& stage, const std::string& script,
                           std::shared_ptr<const OwnShip> ship, std::shared_ptr<RoomAssets> assets)
    : view_(install, stage, path_of(install, script),
            SceneRole{{}, false, std::move(ship), false, nullptr, std::move(assets)}) {}

void RoomEntrance::hear_with(const Install& install, Mixer& mixer) {
    try {
        sound_ = std::make_unique<SceneSound>(install, view_.run(), mixer);
    } catch (const std::exception& error) {  // a silent scene is still a scene
        std::printf("entrance of a room without sound: %s\n", error.what());
    }
}

void RoomEntrance::step(float sound, float music) {
    if (over_) return;
    view_.step();
    if (sound_) sound_->update(view_.run(), sound, music);
    if (view_.run().over()) leave();
}

void RoomEntrance::finish() {
    if (over_) return;
    while (!view_.run().over()) view_.step();
    leave();
}

bool RoomEntrance::skip() {
    if (over_) return false;
    if (view_.run().time() >= kNoSkip) finish();
    return true;
}

void RoomEntrance::leave() {
    over_ = true;
    sound_.reset();
    view_.leave_props();
}

}  // namespace fl
