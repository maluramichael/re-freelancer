// What glows in flight apart from the fight: engine flames and trails, thrusters, contrails, and the trade lanes with
// the ships on them. A tick only notes how hard the engines work; the particles run when a picture is drawn, so a
// flight without a screen does not pay for them.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/ship_effects.h"
#include "game/battle.h"
#include "game/effect_library.h"
#include "game/lane.h"
#include "game/space.h"
#include "render/scene.h"

namespace fl {

// How hard an engine looks to work, 0..1, for its flame and trail. The original's rule (docs/original.md): the shown
// throttle follows the real one slowly and counts up to 0.9, the charge of the cruise engine fills the rest.
class EngineGlow {
public:
    void step(const ShipState& ship, const FlightStats& stats);  // one kTick
    float throttle() const { return throttle_; }
    float power() const { return power_; }

private:
    float throttle_ = 0, power_ = 0;
};

// Who flies besides the player.
struct Traffic {
    const Battle* battle = nullptr;
    int player = 0;  // in the battle
    std::map<int, LaneRide> riders;
    bool thruster = false;  // the player's
};

class SpaceEffects {
public:
    SpaceEffects(Install install, std::shared_ptr<EffectLibrary> library)
        : install_(std::move(install)), library_(std::move(library)) {}

    const EngineGlow& engine() const { return player_.engine; }  // of the player
    void set_player(const std::string& ship, std::vector<Mounted> equipment);
    void tick(const Space& space, const Traffic& traffic);  // after the flight's tick
    // Appends the particles before what lies in front (a cockpit), without the player's own from `inside` it. The scene
    // must not outlive the next draw.
    void draw(Scene& scene, const Space& space, bool inside);

    size_t particles() const;  // alive

private:
    struct Playing {
        EffectAsset* asset = nullptr;
        std::unique_ptr<ParticleSystem> system;
        Mat4 place;  // in the ship's space, or in the world without a ship
        EffectDrive drive = EffectDrive::Steady;
    };
    struct Ship {
        std::string arch;
        std::vector<Mounted> equipment;
        ShipState state;
        EngineGlow engine;
        bool thruster = false, riding = false;
        int unseen = 0;  // ticks since the last picture
        bool fitted = false;
        std::vector<Playing> playing;
        Playing travel;  // while riding

        void restart() {
            playing.clear();
            travel = {};
            fitted = false;
        }
    };
    struct Ring {
        bool onwards = true;  // the side of the lane in use
        double until = 0, drawn = 0;
        Playing playing;
    };
    void arrive(const Space& space);  // in another system nothing of the last one glows on
    static void step_ship(Ship& ship, const ShipState& state, const FlightStats& stats, bool thruster);
    void ride(Ship& ship, bool player, const LaneRide* ride, const Space& space);
    void approach(const Space& space);  // the player is about to get on a lane
    void light(int ring, bool onwards);
    const EffectFittings* fittings();  // nullptr if the files cannot be read
    Playing start(const std::string& effect, const Mat4& place, EffectDrive drive);
    void fit(Ship& ship);
    void travel(Ship& ship);  // starts and ends what is around a ship on a lane
    // From `inside` one does not see what the ship leaves behind, it goes on all the same.
    void draw_ship(Scene& scene, Ship& ship, bool inside = false);
    void draw_rings(Scene& scene, const Space& space, Vec3 eye);
    void draw_splashes(Scene& scene);

    Install install_;
    std::shared_ptr<EffectLibrary> library_;
    bool tried_ = false;
    std::unique_ptr<EffectFittings> fittings_;
    std::string system_;
    Ship player_;
    std::map<int, Ship> others_;  // by their id in the battle
    std::map<int, Ring> rings_;   // by thing of the sector
    struct Splash {
        Playing playing;
        Mat4 at;
        int unseen = 0;
        double until = 0;
    };
    std::vector<Splash> splashes_;  // where ships left a lane
    double time_ = 0;
    std::uint32_t seed_ = 1;
};

}  // namespace fl
