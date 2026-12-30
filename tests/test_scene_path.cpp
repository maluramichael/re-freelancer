// The path of a scene script is gone along at an even speed, and a lens goes to that of a second camera.
#include <cmath>
#include <string>
#include <vector>

#include "data/scene_script.h"
#include "game/scene_path.h"
#include "game/scene_run.h"
#include "re/test.h"

using re::test::check;

RE_TEST(scene_path_goes_by_length_not_by_points) {
    const fl::Quat still{};
    // A short and a long stretch in one line, beginning at 2.
    const std::vector<fl::ScenePathPoint> path = {{{2, 0, 0}, still}, {{5, 0, 0}, still}, {{12, 0, 0}, still}};
    float before = 2;
    for (int i = 1; i <= 10; ++i) {
        const float x = fl::along_path(path, static_cast<float>(i) / 10).m[0][3];
        check(std::fabs(x - before - 1) < 0.05f, "step " + std::to_string(i) + " ends at " + std::to_string(x));
        before = x;
    }
    check(fl::along_path(path, -1).m[0][3] == 2 && fl::along_path(path, 2).m[0][3] == 12, "it stays between its ends");
    check(fl::along_path({}, 0.5f).m[0][3] == 0, "no points");
    check(fl::along_path({path[0]}, 0.5f).m[0][3] == 2, "one point");
    check(fl::along_path({path[0], path[0]}, 0.5f).m[0][3] == 2, "no length");
}

RE_TEST(scene_run_takes_the_lens_of_a_second_camera) {
    const std::string source =
        "duration = 3\n"
        "entities = { { entity_name = \"Screen\", type = MONITOR },\n"
        "  { entity_name = \"Dolly\", type = CAMERA, cameraprops = { fovh = 25, hvaspect = 1.33, nearplane = 10 } },\n"
        "  { entity_name = \"Goal\", type = CAMERA, cameraprops = { fovh = 20, hvaspect = 1.85, nearplane = 1 } } }\n"
        "events = { { 0, SET_CAMERA, { \"Screen\", \"Dolly\" } },\n"
        "  { 0, START_CAMERA_PROP_ANIM, { \"Dolly\", \"Goal\" }, { duration = 2, cameraprops = { fovh = 30 } } } }\n";
    fl::SceneRun run(fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end()))), {});
    while (run.time() < 1) run.step();
    check(std::fabs(run.lens().half_width_degrees - 22.5f) < 0.1f, "half way");
    while (run.time() < 2.5) run.step();
    check(std::fabs(run.lens().half_width_degrees - 20) < 0.01f, "the number beside the second camera counts");
    check(std::fabs(run.lens().aspect - 1.85f) < 0.01f, "the angle comes without its shape");
    check(run.lens().near_plane == 10, "what the event does not name changes");
}
