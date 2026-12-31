// The fight in the picture: the ships a computer flies, and the particle effects the INI files name for muzzle flashes,
// shots, impacts and explosions, all loaded from the player's files.
#pragma once
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "data/arsenal.h"
#include "data/fuses.h"
#include "data/install.h"
#include "data/scenery.h"
#include "game/battle.h"
#include "game/effect_library.h"
#include "game/gun_view.h"
#include "game/loot.h"
#include "game/particles.h"
#include "game/sector.h"
#include "render/scene.h"

namespace fl {

// Moves the draws from `first` on before those that lie in front of the world (the cockpit).
void behind_cockpit(Scene& scene, size_t first);

class BattleView {
public:
    explicit BattleView(Install install, std::shared_ptr<EffectLibrary> library = nullptr)
        : install_(std::move(install)),
          library_(library ? std::move(library) : std::make_shared<EffectLibrary>(install_)),
          guns_(install_) {}

    // Once per tick, after Battle::step, with its events.
    void update(const Battle& battle, const std::vector<BattleEvent>& events);
    // Plays a fuse on a ship or solar from the next update on: its effects, and the parts that break off.
    void burn(int id, Fuse fuse) { fires_.push_back({id, std::move(fuse)}); }
    void tick();  // time goes by for the moving parts, in a fight or not
    // Appends the ships except `own`, the shots and the bursts, before what lies in front (a cockpit). The scene must
    // not outlive the next update. Lit by the system they are in, without one as the last thing in the scene.
    void draw(Scene& scene, const Battle& battle, int own, const Sector* sector = nullptr);
    // The guns on the player's hull, which the flight draws itself.
    void draw_guns(Scene& scene, const Armed& own) { guns_.add(scene, own); }
    // The crates to draw with the next draws, and the tractor beams that hold some: from the ship `own`. nullptr for
    // none.
    void show_loot(const LootField* field, const LootTable* table) {
        loot_ = field;
        loot_table_ = table;
    }
    void clear();  // forgets shots and bursts, keeps what was loaded

    // What an effect sounds like and how far that carries; no sound for one that has none.
    struct Heard {
        std::string sound;
        float range = 0;
    };
    Heard hearing(const std::string& effect);
    // The effects of fuses that began with the last update.
    struct Lit {
        std::string effect;
        Vec3 position;
    };
    const std::vector<Lit>& lit() const { return lit_; }

    size_t effects_alive() const { return shots_.size() + bursts_.size() + blazes_.size(); }

private:
    struct Playing {
        std::unique_ptr<ParticleSystem> system;  // nullptr: the effect has no particles
        EffectAsset* asset = nullptr;
        Mat4 at;
        double left = 0;  // of a burst, at most
        int ship = 0;     // a muzzle flash stays on this ship, at `local`
        Mat4 local;
        Vec3 velocity;  // of one that flies on by itself
    };
    // A fuse that burns, and how far it has got.
    struct Fire {
        int ship = 0;
        Fuse fuse;
        double time = 0;
        size_t effect = 0, piece = 0;  // the next ones
    };
    const Asset* model(const std::string& arch, bool solar);  // of a ship, or of a solar that can be shot at
    ModelPose pose_of(const Fighter& ship, const Model& model);
    Playing start(const std::string& name, const Mat4& at);
    static bool near_enough(const Playing& playing, Vec3 eye);
    void burst(const Battle& battle, const BattleEvent& event);
    void feed_fires(const Battle& battle);
    void blaze(const Fighter& ship, int id, const FuseEffect& effect);
    static void age(std::vector<Playing>& bursts, const Battle& battle);
    void add_ship(Scene& scene, int id, const Fighter& ship, const Sector* sector);
    void add_beam(Scene& scene, const Shot& shot, const BeamStyle& style);
    void add_bolt(Scene& scene, const Shot& shot);
    void add_shots(Scene& scene, const Battle& battle);
    void add_particles(Scene& scene);  // of the shots, bursts and fires near enough to the eye
    const Asset* crate_model(const LootCrate& crate);
    void add_loot(Scene& scene, const Battle& battle, int own, const Sector* sector);

    Install install_;
    std::shared_ptr<EffectLibrary> library_;
    std::map<std::string, std::unique_ptr<Asset>> models_;
    std::map<std::string, Archetype> solars_;               // read with the first one
    std::map<std::string, std::unique_ptr<Asset>> crates_;  // by model path
    GunView guns_;
    std::map<std::string, std::string> lasting_;  // equipment that keeps a part of its ship moving
    bool lasting_read_ = false;
    double clock_ = 0;
    const LootField* loot_ = nullptr;
    const LootTable* loot_table_ = nullptr;
    std::map<int, Playing> shots_;  // by shot id
    std::vector<Playing> bursts_;
    std::vector<Playing> blazes_;  // of fuses: a station that goes up must not push out the fight around it
    std::vector<Fire> fires_;
    std::map<int, std::set<std::string>> broken_;  // by ship, the parts its fuses broke off
    std::vector<Lit> lit_;
    std::vector<std::vector<Vertex>> bolts_;  // of the last draw
    std::uint32_t seed_ = 1;
};

}  // namespace fl
