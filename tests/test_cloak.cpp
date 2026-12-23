// Cloaked ships in the picture: they fade with the effect of their device.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "core/bmp.h"
#include "data/combat_data.h"
#include "data/install.h"
#include "game/battle.h"
#include "game/battle_view.h"
#include "re/test.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {

struct Stage {
    fl::Battle battle;
    fl::BattleView view;
    int ship = 0;

    Stage(const fl::Install& install, const fl::ShipSpec& spec) : view(install) {
        ship = battle.add(spec, 1, {});
        battle.fly_outside(ship);
    }
    void pass(double seconds) {
        for (long i = std::lround(seconds / fl::kTick); i > 0; --i) {
            battle.step();
            view.update(battle, battle.take_events());
        }
    }
    fl::Scene show() { return show(battle.find(ship)->spec.radius * 3); }
    fl::Scene show(float distance) {
        fl::Scene scene;
        scene.view = fl::look_at(fl::normalize({1, 0.5f, -1}) * distance, {}, {0, 1, 0});
        scene.projection = fl::perspective(0.8f, 16.0f / 9, 1, 5000);
        scene.background = 0xFF302010u;
        view.draw(scene, battle, 0);
        return scene;
    }
};

int with_opacity(const fl::Scene& scene, float low, float high) {
    return static_cast<int>(std::count_if(scene.draws.begin(), scene.draws.end(), [&](const fl::Draw& draw) {
        return !draw.backdrop && draw.opacity > low && draw.opacity < high;
    }));
}

size_t particles(const fl::Scene& scene) {
    size_t corners = 0;
    for (const fl::Draw& draw : scene.draws) corners += draw.backdrop ? draw.index_count : 0;
    return corners / 6;
}

void picture(const fl::Scene& scene, const std::string& name) {
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/cloak-" + name + ".bmp", fl::render_software(scene, 640, 360));
}

}  // namespace

RE_TEST_DATA(data_cloaked_ships_fade_in_with_their_effect) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    const std::vector<std::pair<std::string, std::string>> ships = {
        {"rh_elite", "msn06_nomad_rheinland_gunboat_escort"},
        {"rh_gunboat", "msn06_nomad_rheinland_gunboat"},
        {"no_battleship", "msn10_nomad_battleship"}};
    for (const auto& [arch, loadout] : ships) {
        const fl::ShipSpec& spec = armory.spec(arch, loadout);
        check(spec.cloak.fitted && spec.cloak.appear_time >= 4 && spec.cloak.appear_time <= 10, arch + ": its device");
        Stage stage(install, spec);
        check(stage.show().draws.empty(), arch + ": nothing to see at first");
        constexpr bool kCloaked = true;
        stage.battle.set_cloaked(stage.ship, !kCloaked);
        // The sparks of the Rheinland ships are over before the ship is half there.
        // They are not shown from far away: gunboats from 1500 m, fighters from 1000 m.
        const float range = arch == "rh_elite" ? 1000.0f : 1500.0f;
        size_t most = 0, within = 0;
        for (int i = 0; i < 10; ++i) {
            stage.pass(spec.cloak.appear_time / 20);
            const fl::Scene scene = stage.show();
            most = std::max(most, particles(scene));
            check(particles(stage.show(range * 1.05f)) == 0, arch + ": no effect from afar");
            within += particles(stage.show(range * 0.95f));
            if (i == 2) picture(scene, arch + "-early");
        }
        const fl::Scene half = stage.show();
        check(with_opacity(half, 0.45f, 0.55f) > 0 && with_opacity(half, 0.55f, 2) == 0, arch + ": half there");
        check(within > 0, arch + ": within its range");
        check(most > 0, arch + ": its effect, particles: " + std::to_string(most));
        picture(half, arch + "-half");
        stage.pass(spec.cloak.appear_time / 2 + 0.1);
        const fl::Scene there = stage.show();
        check(with_opacity(there, -1, 0.99f) == 0 && with_opacity(there, 0.99f, 2) > 0, arch + ": all there");
        picture(there, arch + "-there");
        double lasts = spec.cloak.appear_time;
        for (; lasts < 30 && stage.view.effects_alive(); lasts += 0.5) stage.pass(0.5);
        std::printf("     %s: the effect lasts about %.1f s\n", arch.c_str(), lasts);
        check(lasts < 30, arch + ": the effect ends");
    }
}
