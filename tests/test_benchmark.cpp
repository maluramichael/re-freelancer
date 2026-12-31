#include "app/benchmark_scene.h"
#include "core/load_trace.h"
#include "front_end_test.h"
#include "re/test.h"

RE_TEST_DATA(data_benchmark_fixed_scene_workloads) {
    for (const char* name : {"city", "bar", "m01a", "flight", "fight"}) {
        const auto scene = fl::benchmark_scene(name);
        fl::LoadTrace trace;
        {
            fl::IniFile ini;
            fl::Mixer mixer;
            auto front = fltest::front_end(game_dir, ini, mixer);
            fl::prepare_benchmark(*front, scene);
            for (int frame = 0; frame < fl::benchmark_frames(scene); ++frame) {
                front->voyage()->advance(fl::benchmark_step(scene));
                if (frame % 30 == 0) {
                    const fl::Scene picture = front->frame(0, 800, 600);
                    re::test::check(!picture.draws.empty(), name);
                }
            }
            fl::check_benchmark(*front, scene);
        }
        if (scene == fl::BenchmarkScene::Story) {
            for (const char* kind : {"camera", "room", "scene", "scene_content"}) {
                bool found = false;
                for (const auto& sample : trace.samples)
                    if (std::string_view(sample.kind) == kind && sample.ms > 0) found = true;
                re::test::check(found, kind);
            }
        }
    }
}
