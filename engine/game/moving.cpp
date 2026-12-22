#include "game/moving.h"

#include <algorithm>
#include <cmath>

#include "core/text.h"

namespace fl {
namespace {

// A jump gate closes this long after the last ship (common.dll, CSolar::update_system_gate).
constexpr double kGateLinger = 5;

const Motion* motion_of(const Body& body, const std::string& name) {
    const auto found = body.asset->model.motions.find(name);
    return found == body.asset->model.motions.end() ? nullptr : &found->second;
}

}  // namespace

void Door::step(bool open, double length, double seconds, double linger) {
    if (open) {
        hold = linger;
    } else if (hold > 0) {
        hold -= seconds;
        open = hold > 0;
    }
    at = std::max(0.0, std::min(length, at + (open ? seconds : -seconds)));
}

void MovingParts::update(const Space& space) {
    const Sector& sector = space.sector();
    const std::vector<Body>& bodies = sector.scenery.bodies;
    if (!same_name(system_, sector.system) || things_.size() != bodies.size()) {
        system_ = sector.system;
        time_ = space.time();
        things_.clear();
        for (const Body& body : bodies) things_.push_back(body.opens.empty() ? -1 : sector.find(body.nickname));
        doors_.assign(bodies.size(), {});
    }
    const double seconds = std::max(0.0, space.time() - time_);
    time_ = space.time();
    for (size_t i = 0; i < bodies.size(); ++i) {
        const Motion* motion = things_[i] < 0 ? nullptr : motion_of(bodies[i], bodies[i].opens);
        if (!motion) continue;
        // Whoever comes out has had the door opened for them inside.
        if (space.comes_from(things_[i])) doors_[i].at = motion->length;
        doors_[i].step(space.lets_through(things_[i]), motion->length, seconds, bodies[i].gate ? kGateLinger : 0);
    }
}

ModelPose MovingParts::pose(const Sector& sector, size_t index) const {
    const Body& body = sector.scenery.bodies[index];
    ModelPose pose;
    for (const std::string& name : body.lasting) {
        const Motion* motion = motion_of(body, name);
        if (motion && motion->length > 0) pose.motions.push_back({motion, std::fmod(time_, motion->length)});
    }
    const Motion* door = index < doors_.size() && doors_[index].at > 0 ? motion_of(body, body.opens) : nullptr;
    if (door) pose.motions.push_back({door, doors_[index].at});
    return pose;
}

}  // namespace fl
