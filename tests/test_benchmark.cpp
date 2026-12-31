#include <algorithm>
#include <string_view>

#include "app/benchmark_scene.h"
#include "core/load_trace.h"
#include "front_end_test.h"
#include "re/test.h"

namespace {

void play_workload(const std::string& game_dir, const char* name, fl::BenchmarkScene scene) {
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = fltest::front_end(game_dir, ini, mixer);
    fl::prepare_benchmark(*front, scene);
    for (int frame = 0; frame < fl::benchmark_frames(scene); ++frame) {
        front->voyage()->advance(fl::benchmark_step(scene));
        if (frame % 30 != 0) continue;
        const fl::Scene picture = front->frame(0, 800, 600);
        re::test::check(!picture.draws.empty(), name);
    }
    fl::check_benchmark(*front, scene);
}

}  // namespace

RE_TEST_DATA(data_benchmark_fixed_scene_workloads) {
    for (const char* name : {"city", "bar", "m01a", "flight", "fight"}) {
        const auto scene = fl::benchmark_scene(name);
        fl::LoadTrace trace;
        play_workload(game_dir, name, scene);
        const auto samples = trace.finish();
        if (scene != fl::BenchmarkScene::Story) continue;
        for (const std::string_view kind : {"camera", "room", "scene", "scene_content"}) {
            const bool found = std::any_of(samples.begin(), samples.end(), [kind](const fl::LoadSample& sample) {
                return sample.kind == kind && sample.ms > 0;
            });
            re::test::check(found, std::string(kind));
        }
    }
}
