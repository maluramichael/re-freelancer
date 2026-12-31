// What glows in flight apart from the fight: engine flames and trails, thrusters, contrails, the trade lanes with the
// ships on them, and what stations, jump holes and the like keep around them. A tick only notes how hard the engines
// work; the particles run when a picture is drawn, so a flight without a screen does not pay for them.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/jump.h"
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
    // What burns at the nozzles of a ship with this equipment; empty if its files cannot be read.
    std::vector<EffectMount> flames(const std::string& ship, const std::vector<Mounted>& equipment);
    void tick(const Space& space, const Traffic& traffic);  // after the flight's tick
    // Appends the particles before what lies in front (a cockpit), without the player's own from `inside` it. The scene
    // must not outlive the next draw.
    void draw(Scene& scene, const Space& space, bool inside);

    size_t particles() const;  // alive
    // The player came through a gate or hole: their ship and those that came along show it on the next tick.
    void jumped() { arriving_ = true; }
    // Around the ship in the tunnel, `time` seconds into it.
    void draw_passage(Scene& scene, const std::string& effect, const Mat4& hull, double time);
    const JumpData* jumps();  // nullptr if the files cannot be read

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
    // The rings of a gate the player is about to jump through.
    struct Gate {
        int thing = -1;
        double since = 0, drawn = 0;
        std::vector<Playing> glows;  // by the glows of its effect, started when their time has come
    };
    struct Solar {
        double drawn = 0;
        std::vector<Playing> playing;
    };
    void arrive(const Space& space);  // in another system nothing of the last one glows on
    static void step_ship(Ship& ship, const ShipState& state, const FlightStats& stats, bool thruster);
    void ride(Ship& ship, bool player, const LaneRide* ride, const Space& space);
    void approach(const Space& space);  // the player is about to get on a lane
    void follow_others(const Space& space, const Traffic& traffic);
    void splash_arrivals(const Space& space);
    void light(int ring, bool onwards);
    const EffectFittings* fittings();  // nullptr if the files cannot be read
    Playing start(const std::string& effect, const Mat4& place, EffectDrive drive);
    void fit(Ship& ship);
    void travel(Ship& ship);  // starts and ends what is around a ship on a lane
    // From `inside` one does not see what the ship leaves behind, it goes on all the same.
    void draw_ship(Scene& scene, Ship& ship, Vec3 eye, bool inside = false);
    void draw_rings(Scene& scene, const Space& space, Vec3 eye);
    void draw_splashes(Scene& scene, Vec3 eye);
    void draw_solars(Scene& scene, const Space& space, Vec3 eye);
    Solar start_solar(const Body& body);
    void open_gate(const Space& space);
    void draw_gate(Scene& scene, const Space& space, Vec3 eye);

    Install install_;
    std::shared_ptr<EffectLibrary> library_;
    bool tried_ = false;
    std::unique_ptr<EffectFittings> fittings_;
    std::string system_;
    Ship player_;
    std::map<int, Ship> others_;      // by their id in the battle
    std::map<int, Ring> rings_;       // by thing of the sector
    std::map<size_t, Solar> solars_;  // by body of the scenery, only those near the eye
    struct Splash {
        Playing playing;
        std::string effect;
        Mat4 at;
        int unseen = 0;
        double until = 0;
        bool follows = false;  // the player's ship
    };
    std::vector<Splash> splashes_;  // where ships left a lane or arrived
    Gate gate_;
    Playing passage_;
    double passage_drawn_ = 0;
    bool arriving_ = false, jumps_tried_ = false;
    std::unique_ptr<JumpData> jumps_;
    double time_ = 0;
    std::uint32_t seed_ = 1;
};

}  // namespace fl
