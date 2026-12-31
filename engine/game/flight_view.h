// The picture of a flight: the sky, the system, the player's ship from the chase camera behind it or the view from
// its cockpit, and the sun.
#pragma once
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "data/scenery.h"
#include "data/script_values.h"
#include "data/ships.h"
#include "game/attachment.h"
#include "game/cockpit.h"
#include "game/moving.h"
#include "game/space.h"
#include "render/scene.h"
#include "ui/painter.h"

namespace fl {

// A camera of the original that stands somewhere and turns after the ship (freelancer.exe 0x0051eae0).
StageCamera watching(Vec3 from, Vec3 ship);

struct FlightCamera {
    float aspect = 1;
    const StageCamera* stage = nullptr;
    Culling culling = Culling::Frustum;
};

class FlightView {
public:
    // Loads the player's ship. Throws std::runtime_error if the game has no such ship.
    FlightView(const Install& install, const std::string& ship);

    // Between the chase camera and the pilot's seat; a ship without a cockpit stays outside.
    void toggle_cockpit() { inside_ = cockpit_ && !inside_; }
    bool inside() const { return inside_; }

    // The scene must not outlive this view or the space it was made from.
    // `bay_door`: how far the cargo bay of the ship is open, in seconds of its motion.
    // A stage camera of a mission or dock can take over from the ship's own camera.
    Scene show(const Space& space, const FlightCamera& camera, double bay_door = 0);
    Scene ship_alone(const Space& space, float aspect, Culling culling = Culling::Frustum);  // in the jump tunnel
    const Bay& bay() const { return bay_; }                                                  // of the ship
    const std::shared_ptr<const Asset>& ship() const { return ship_; }
    // The equipment on the outside of the ship. show() leaves out what aims, GunView draws that.
    void set_attached(std::vector<Attachment> attached) { attached_ = std::move(attached); }

    // The point of the world about `distance` metres from the ship on the ray through the mouse cursor. The cursor is
    // measured from the middle of the picture in halves of its height.
    Vec3 aim_point(const Space& space, Point pointer, float distance) const;

    // Where a point of the world is in the last picture, in shares of it. false if it is behind the camera.
    bool project(Vec3 point, float& x, float& y) const;

private:
    Vec3 eye_of(const Space& space) const;
    void enter(const Sector& sector);
    void load_sky(const std::string& system);
    void add_sky(Scene& scene, Vec3 eye) const;
    void add_scenery(Scene& scene, const Space& space, Vec3 eye);
    void add_sun(Scene& scene, const Space& space, Vec3 eye) const;
    void add_own_ship(Scene& scene, const Space& space, double bay_door, bool filmed);

    Install install_;
    std::shared_ptr<const Asset> ship_;
    std::vector<Attachment> attached_;
    Bay bay_;
    std::unique_ptr<Cockpit> cockpit_;
    bool inside_ = false;
    std::vector<std::unique_ptr<Asset>> sky_;  // the star spheres of the system
    std::string sky_of_;
    std::vector<std::optional<SceneLighting>> body_lights_;  // lit the first time the body enters the view
    MovingParts moving_;
    Image glow_;
    Mat4 to_clip_;
    float aspect_ = 1;
};

}  // namespace fl
