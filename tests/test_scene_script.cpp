// The timeline of a scene script: on a made-up script, and on those of the game data.
#include <string>

#include "core/files.h"
#include "data/install.h"
#include "data/scene_script.h"
#include "re/test.h"

namespace {
using re::test::check;
}

RE_TEST(scene_script_orders_events_and_picks_the_camera) {
    const std::string source =
        "duration = 8\n"
        "entities = { { entity_name = \"Screen\", type = MONITOR }, { entity_name = \"Wide\", type = CAMERA },\n"
        "  { entity_name = \"Close\", type = 3 }, { entity_name = \"Guest\", type = DEFORMABLE } }\n"
        "events = { { 5, SET_CAMERA, { \"screen\", \"close\" } },\n"
        "  { 1, 2, { \"Screen\", \"Wide\" } },\n"
        "  { 1, START_MOTION, { \"Guest\" }, { animation = \"wave\", duration = 2 } },\n"
        "  { 0, SOMETHING_NEW, { } } }\n";
    const fl::SceneScript scene = fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end())));
    check(scene.length == 8 && scene.entities.size() == 4 && scene.events.size() == 4, "all read");
    check(scene.events[0].kind == fl::SceneEventKind::Other, "an unknown kind is kept");
    check(scene.events[1].kind == fl::SceneEventKind::Camera, "a kind written as a number, equal times as written");
    check(scene.events[2].kind == fl::SceneEventKind::Motion && scene.events[2].duration == 2, "motion");
    check(scene.camera_at(0.5) == nullptr, "no camera yet");
    check(scene.camera_at(1)->name == "Wide" && scene.camera_at(4.9)->name == "Wide", "first camera");
    check(scene.camera_at(5)->name == "Close", "cut, names without case");
}

namespace {

struct Counts {
    size_t scripts = 0, events = 0, cameras = 0, blind = 0, sounds = 0, motions = 0, other = 0;

    void add(const fl::SceneScript& scene) {
        ++scripts;
        for (const fl::SceneEvent& event : scene.events) {
            ++events;
            sounds += event.kind == fl::SceneEventKind::Sound;
            motions += event.kind == fl::SceneEventKind::Motion;
            other += event.kind == fl::SceneEventKind::Other;
            if (event.kind != fl::SceneEventKind::Camera) continue;
            ++cameras;
            blind += scene.camera_at(event.time) == nullptr;
        }
    }

    std::string text() const {
        return std::to_string(scripts) + " scripts, " + std::to_string(events) + " events, " + std::to_string(cameras) +
               " cuts, " + std::to_string(blind) + " without camera, " + std::to_string(sounds) + " sounds, " +
               std::to_string(motions) + " motions, " + std::to_string(other) + " other";
    }
};

}  // namespace

RE_TEST_DATA(data_scene_scripts_give_timelines) {
    const fl::Install install = fl::open_install(game_dir);
    Counts counts;
    for (const char* folder : {"missions", "scripts/story"}) {
        for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, folder))) {
            if (fl::extension(path) == ".thn") counts.add(fl::read_scene_script(fl::parse_script(fl::read_file(path))));
        }
    }
    const std::string text = counts.text();
    check(counts.scripts > 200 && counts.cameras > 2000 && counts.sounds > 5000 && counts.motions > 10000, text);
    check(counts.blind == 0, text);
    check(counts.other * 10 < counts.events, text);  // light, particle and camera changes are not named yet
}
