#include "game/gun_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "render/model_scene.h"

namespace fl {
namespace {

constexpr float kGunsSeen = 2500;  // further out a gun is less than a pixel

// Towards `goal`, at most `most` further.
float towards(float from, float goal, float most) {
    return from + std::max(-most, std::min(most, goal - from));
}

}  // namespace

const GunView::Kind& GunView::kind(const std::string& weapon) {
    const auto known = kinds_.find(weapon);
    if (known != kinds_.end()) return known->second;
    Kind& kind = kinds_[weapon];
    if (!read_) looks_ = load_gun_looks(install_);
    read_ = true;
    const auto look = looks_.find(weapon);
    if (look == looks_.end() || look->second.model.empty()) return kind;
    kind.look = look->second;
    try {
        const Utf utf = Utf::parse(read_file(kind.look.model));
        auto asset = std::make_unique<Asset>();
        asset->model = load_model(utf);
        set_lod_ranges(asset->model, kind.look.lod_ranges);
        asset->materials.add(utf);
        for (const std::string& path : kind.look.materials)
            if (!path.empty()) asset->materials.add(Utf::parse(read_file(path)));
        kind.asset = std::move(asset);
    } catch (const std::exception& error) {
        std::printf("gun %s: %s\n", weapon.c_str(), error.what());
        return kind;
    }
    const Model& model = kind.asset->model;
    for (const Hardpoint& point : model.hardpoints)
        if (same_name(point.name, kind.look.connects)) kind.from_seat = inverse_rigid(point.transform);
    for (const auto& joint : model.joints) {
        if (joint.second.kind != ModelJoint::Kind::Turn || std::fabs(joint.second.axis.x) < 0.9f) continue;
        kind.pitching = joint.first;
        kind.low = joint.second.low;
        kind.high = joint.second.high;
    }
    const auto fire = model.motions.find(kind.look.fires);
    if (fire != model.motions.end()) kind.fire = &fire->second;
    return kind;
}

void GunView::add(Scene& scene, const Armed& armed) {
    const ShipSpec& spec = armed.spec;
    const Vec3 eye = transform_point(inverse_rigid(scene.view), {});
    if (length(transform_point(armed.hull, {}) - eye) > kGunsSeen + spec.radius) return;
    for (size_t i = 0; i < spec.guns.size(); ++i) {
        const GunMount& mount = spec.guns[i];
        const Kind& gun = kind(mount.weapon);
        if (!gun.asset) continue;
        const Mat4 seat = armed.hull * mount.seat;
        float yaw = 0, pitch = 0;
        if (armed.aim) {
            const Vec3 way = unturn_direction(seat, *armed.aim - transform_point(seat, {}));
            yaw = std::atan2(-way.x, -way.z);
            pitch = std::atan2(way.y, std::sqrt(way.x * way.x + way.z * way.z));
        }
        Aimed& now = aimed_[{armed.ship, i}];
        const float most = gun.look.turn_rate * static_cast<float>(clock_ - now.at);
        now.at = clock_;
        now.yaw = towards(now.yaw, std::max(mount.turn_low, std::min(mount.turn_high, yaw)), most);
        now.pitch = towards(now.pitch, std::max(gun.low, std::min(gun.high, pitch)), most);

        ModelPose pose;
        if (!gun.pitching.empty()) pose.angles[gun.pitching] = now.pitch;
        const auto shot = shots_.find({armed.ship, mount.weapon});
        if (gun.fire && shot != shots_.end() && clock_ - shot->second < gun.fire->length)
            pose.motions.push_back({gun.fire, clock_ - shot->second});
        add_model(scene, gun.asset->model, gun.asset->materials, {seat * rotation_y(now.yaw) * gun.from_seat, pose});
    }
}

void GunView::clear() {
    shots_.clear();
    aimed_.clear();
}

}  // namespace fl
