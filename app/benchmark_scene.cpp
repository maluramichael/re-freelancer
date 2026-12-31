#include "benchmark_scene.h"

#include <stdexcept>

#include "core/text.h"
#include "game/front_end.h"

namespace fl {
namespace {

bool enemy_attacks(Voyage& voyage) {
    Skirmish& fight = voyage.skirmish();
    for (const auto& entry : fight.battle().fighters()) {
        const Fighter& fighter = entry.second;
        if (entry.first != fight.player() && fighter.alive && fighter.orders.task == Task::Attack &&
            fighter.orders.other == fight.player())
            return true;
    }
    return false;
}

void begin_fight(Voyage& voyage) {
    ShipState ship = voyage.space().ship();
    ship.position = {-44666, 0, -60261};  // Jersey debris in Li01, as in test_population_fight.cpp.
    ship.velocity = {};
    ship.throttle = 0;
    voyage.space().put(ship);
    voyage.skirmish().battle().protect(voyage.skirmish().player(), 1);
    voyage.populate(true);
    for (int step = 0; step < 1200; ++step) {
        voyage.advance(0.1);
        if (enemy_attacks(voyage)) return;
    }
    throw std::runtime_error("benchmark: no attacker in the Jersey debris");
}

}  // namespace

BenchmarkScene benchmark_scene(std::string_view name) {
    if (name == "city") return BenchmarkScene::City;
    if (name == "bar") return BenchmarkScene::Bar;
    if (name == "m01a") return BenchmarkScene::Story;
    if (name == "flight") return BenchmarkScene::Flight;
    if (name == "fight") return BenchmarkScene::Fight;
    throw std::runtime_error("benchmark: unknown scene");
}

int benchmark_frames(BenchmarkScene scene) {
    return scene == BenchmarkScene::Story ? 720 : 360;
}

double benchmark_step(BenchmarkScene scene) {
    return scene == BenchmarkScene::Story ? 0.1 : 1.0 / 60.0;
}

void prepare_benchmark(FrontEnd& front, BenchmarkScene scene) {
    FlightStart start;
    if (scene == BenchmarkScene::Story) start.mission = "M01a";
    if (scene == BenchmarkScene::Flight || scene == BenchmarkScene::Fight) start.place = "Li01_01_Base";
    front.fly(start);
    Voyage& voyage = *front.voyage();
    if (scene == BenchmarkScene::Bar) {
        voyage.visit()->seed_guests(kBenchmarkSeed);
        voyage.enter_room("Bar");
    }
    if (scene == BenchmarkScene::Fight) begin_fight(voyage);
}

void check_benchmark(FrontEnd& front, BenchmarkScene scene) {
    Voyage& voyage = *front.voyage();
    const Visit* visit = voyage.visit();
    if (scene == BenchmarkScene::City || scene == BenchmarkScene::Story) {
        if (visit && same_name(voyage.docked(), "Li01_01_Base") && same_name(visit->room(), "Cityscape")) return;
    }
    if (scene == BenchmarkScene::Bar && visit && same_name(visit->room(), "Bar")) return;
    if ((scene == BenchmarkScene::Flight || scene == BenchmarkScene::Fight) && !visit) return;
    throw std::runtime_error("benchmark: the scene did not reach its expected location");
}

}  // namespace fl
