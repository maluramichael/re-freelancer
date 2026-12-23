// A scene as it plays: on a made-up script, and the first film of the campaign in the bar of Manhattan.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "assets/figure.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/people.h"
#include "data/texts.h"
#include "game/scene_run.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace {
using re::test::check;

// Two cameras, a walker, a rail and a marker; every rule of the original that the scenes of the bases use.
const char* const scene_text =
    "duration = 6\n"
    "entities = { { entity_name = \"Screen\", type = MONITOR }, { entity_name = \"Slow\", type = MONITOR,\n"
    "    userprops = { Priority = \"Monitor_Static_1\" } },\n"
    "  { entity_name = \"Dolly\", type = CAMERA, cameraprops = { fovh = 30 } },\n"
    "  { entity_name = \"Close\", type = CAMERA, spatialprops = { pos = { 0, 0, 9 } } },\n"
    "  { entity_name = \"Still\", type = CAMERA },\n"
    "  { entity_name = \"Goal\", type = MARKER, spatialprops = { pos = { 10, 0, 0 } } },\n"
    "  { entity_name = \"Rail\", type = MOTION_PATH, spatialprops = { pos = { 0, 5, 0 } }, pathprops = { path_type = "
    "CV_CROrientationSplinePath,\n"
    "    path_data = \"OPEN, {0,0,0}, {1,0,0,0}, {4,0,0}, {0.7071068,0,0.7071068,0}, \" } },\n"
    "  { entity_name = \"Hat\", type = COMPOUND },\n"
    "  { entity_name = \"Walker\", type = DEFORMABLE, spatialprops = { pos = { 0, 3, 0 } } } }\n"
    "events = { { 0, SET_CAMERA, { \"Screen\", \"Dolly\" } }, { 0.5, SET_CAMERA, { \"Slow\", \"Still\" } },\n"
    "  { 0, START_SPATIAL_PROP_ANIM, { \"Dolly\", \"Goal\" }, { duration = 2, spatialprops = { pos = { 0, 0, 0 } } } "
    "},\n"
    "  { 0, START_CAMERA_PROP_ANIM, { \"Dolly\" }, { duration = 2, cameraprops = { fovh = 10 } } },\n"
    "  { 0, START_MOTION, { \"Walker\" }, { animation = \"walk\", duration = 2.5, event_flags = 2 } },\n"
    "  { 0, ATTACH_ENTITY, { \"Hat\", \"Walker\" }, { duration = 6, offset = { 0, 2, 0 }, flags = POSITION, "
    "target_type = ROOT } },\n"
    "  { 3, SET_CAMERA, { \"Screen\", \"Close\" } },\n"
    "  { 3, START_PATH_ANIMATION, { \"Close\", \"Rail\" }, { duration = 1, start_percent = 0, stop_percent = 1,\n"
    "    flags = POSITION + ORIENTATION } },\n"
    "  { 4, START_SPATIAL_PROP_ANIM, { \"Goal\" }, { duration = 1, spatialprops = { pos = { 0, 8, 0 } },\n"
    "    param_curve = { points = { { 0, 0, 0, 0 }, { 1, 1, 0, 0 } } }, pcurve_period = -1000 } } }\n";

fl::Vec3 place(const fl::Mat4& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

bool near_to(fl::Vec3 a, fl::Vec3 b) {
    return fl::length(a - b) < 0.02f;
}

std::string text(fl::Vec3 v) {
    return std::to_string(v.x) + ", " + std::to_string(v.y) + ", " + std::to_string(v.z);
}

void run_to(fl::SceneRun& run, double seconds) {
    while (run.time() < seconds - 1e-6) run.step();
}

}  // namespace

RE_TEST(scene_run_moves_cameras_and_people) {
    const std::string source = scene_text;
    std::map<std::string, fl::Motion> motions;
    fl::Motion& walk = motions["walk"];
    walk.length = 1;
    const fl::Key start;
    fl::Key end;
    end.time = 1;
    end.shift = {0, 0, -1};
    walk.bones["root"] = {start, end};
    fl::SceneRun run(fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end()))), motions);
    check(run.camera() && run.camera()->name == "Dolly", "first camera");
    run_to(run, 1);
    check(run.camera()->name == "Dolly", "the cuts for slow computers do not count");
    check(near_to(place(run.lens().world), {5, 0, 0}), "half way: " + text(place(run.lens().world)));
    check(std::fabs(run.lens().half_width_degrees - 20) < 0.1f, "the lens half way");
    // On the floor whatever its place says, one metre a round.
    check(near_to(place(run.world("walker")), {0, 0, -1}), "a round: " + text(place(run.world("Walker"))));
    check(run.layers("walker").size() == 1, "one motion");
    run_to(run, 3);
    check(near_to(place(run.world("Dolly")), {10, 0, 0}), "there: " + text(place(run.world("Dolly"))));
    check(near_to(place(run.world("Walker")), {0, 0, -2.5f}), "stands: " + text(place(run.world("Walker"))));
    check(near_to(place(run.world("Hat")), {0, 2, -2.5f}), "goes along: " + text(place(run.world("Hat"))));
    check(run.camera()->name == "Close", "cut");
    run_to(run, 3.5);
    check(near_to(place(run.lens().world), {2, 5, 0}), "on the rail: " + text(place(run.lens().world)));
    const fl::Vec3 look = fl::transform_direction(run.lens().world, {0, 0, -1});
    check(near_to(look, {-0.7071f, 0, -0.7071f}), "turned an eighth: " + text(look));
    run_to(run, 4.25);
    check(near_to(place(run.world("Goal")), {8.4375f, 1.25f, 0}), "eased in: " + text(place(run.world("Goal"))));
    check(!run.over(), "still on");
    run_to(run, 6);
    check(run.over(), "over");
}

namespace {

// One tick of somebody who closes every window and walks from the landing pad into the bar, a second after it is free.
void play(fl::Voyage& voyage, int& idle) {
    voyage.advance(1.0 / 60);
    if (!voyage.visit() || voyage.story()->film()) return;
    if (voyage.story()->paused()) voyage.press(0x0D);
    if (++idle > 60 && !fl::same_name(voyage.visit()->room(), "Bar")) voyage.enter_room("Bar");
}

// A new game up to the start of the film in the bar. The one before it, on the landing pad, is skipped; about a minute
// in space comes first.
void to_the_bar(fl::Voyage& voyage) {
    voyage.show_films(true);
    voyage.begin_mission("M01a", nullptr);
    int idle = 0;
    for (int i = 0; i < 60 * 200; ++i) {
        play(voyage, idle);
        if (!voyage.story()->film()) continue;
        if (fl::same_name(voyage.visit()->room(), "Bar")) return;
        voyage.press(' ');
    }
    check(false, "no film in the bar");
}

// Steps to that second of the film; false if it ended before.
bool film_to(fl::Voyage& voyage, double seconds) {
    while (voyage.story()->film() && voyage.story()->film()->run().time() < seconds - 1e-6) voyage.advance(1.0 / 60);
    if (!voyage.story()->film()) return false;
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/film-" + std::to_string(static_cast<int>(seconds)) + ".bmp",
                      fl::render_software(voyage.show(16.0f / 9), 1280, 720));
    return true;
}

// Which triggers of the mission wait, some seconds later.
std::string state_after(fl::Voyage& voyage) {
    int idle = 0;
    for (int i = 0; i < 60 * 5; ++i) play(voyage, idle);
    std::string names = voyage.visit()->room();
    for (const fl::MissionTrigger* trigger : voyage.story()->runner().waiting()) names += " " + trigger->nickname;
    return names;
}

// The camera, and how far from `place` it is.
void check_camera(const fl::SceneRun& run, const char* name, fl::Vec3 at) {
    const fl::Vec3 is = place(run.lens().world);
    check(run.camera() && run.camera()->name == name && fl::length(is - at) < 0.1f,
          std::to_string(run.time()) + " s: " + (run.camera() ? run.camera()->name : "none") + " " + text(is));
}

}  // namespace

// The places are those of the script's own markers and cameras at these times.
RE_TEST_DATA(data_scene_in_the_bar_plays_to_its_end) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const bool german = false;
    fl::Voyage voyage(install, texts, german);
    to_the_bar(voyage);
    if (!voyage.story()->film()) return;
    const fl::SceneRun& run = voyage.story()->film()->run();
    check(voyage.story()->film()->people() == 5, "five people: " + std::to_string(voyage.story()->film()->people()));
    const auto trent = [&run] { return place(run.world("Char_trent")); };
    check(film_to(voyage, 5), "at the door");
    const fl::Vec3 door = trent();
    check(run.camera() && run.camera()->name == "Cam_01_Dolly", "the first camera");
    check(film_to(voyage, 11), "walks in");
    check(fl::length(trent() - door) > 3.5f, "he walks: " + text(trent()));
    check(run.layers("Char_trent").size() > 1, "body and hands");
    check(film_to(voyage, 21), "at the counter");
    check(near_to({trent().x, 0, 0}, {-0.54f, 0, 0}) && trent().z < 0, "there: " + text(trent()));
    check_camera(run, "Cam_02_Wide_Crane_A", {1.44f, 1.83f, -0.54f});  // on its way from A to B
    check(film_to(voyage, 60), "talks");
    check_camera(run, "Cam_11_PCU_Static", {-0.473f, 1.687f, -1.228f});
    check(film_to(voyage, 84), "drinks");
    check_camera(run, "Cam_15_PCO_A", {0.63f, 3.17f, -4.32f});  // rises along its path
    check(!film_to(voyage, 91) && voyage.story()->film() == nullptr, "over by itself");
    const std::string after = state_after(voyage);

    fl::Voyage skipped(install, texts, german);
    to_the_bar(skipped);
    skipped.press(' ');
    check(skipped.story()->film() != nullptr, "a key still held from before does not end it");
    check(film_to(skipped, 2), "two seconds");
    skipped.pick({0.5f, 0.9f});
    check(skipped.story()->film() == nullptr, "a click ends it");
    check(state_after(skipped) == after, "skipped or seen, the mission goes on alike: " + after);

    fl::Voyage plain(install, texts, german);
    plain.begin_mission("M01a", nullptr);
    int idle = 0;
    for (int i = 0; i < 60 * 200 && (!plain.visit() || !fl::same_name(plain.visit()->room(), "Bar")); ++i)
        play(plain, idle);
    const std::string unseen = state_after(plain);
    check(unseen == after, "and as without films: " + unseen);
}

// Every script of the story on its own: nothing flies off into nowhere, and each comes to its end.
RE_TEST_DATA(data_scene_scripts_of_the_story_run) {
    const fl::Install install = fl::open_install(game_dir);
    const std::map<std::string, fl::Motion> none;
    size_t scripts = 0;
    for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, "scripts/story"))) {
        if (fl::extension(path) != ".thn") continue;
        fl::SceneScript script = fl::read_scene_script(fl::parse_script(fl::read_file(path)));
        if (script.length <= 0 || script.length >= 600) continue;
        fl::SceneRun run(std::move(script), none);
        bool sane = true;
        for (int i = 0; !run.over(); ++i) {
            run.step();
            if (i % 30) continue;
            const fl::Vec3 at = place(run.lens().world);
            sane = sane && std::isfinite(at.x + at.y + at.z) && fl::length(at) < 1e6f;
        }
        if (!sane) check(false, "the camera is lost in " + path.substr(path.find_last_of('/') + 1));
        ++scripts;
    }
    check(scripts > 100, std::to_string(scripts) + " scripts");
}

// A joint of a face or a hand is turned at rest already; what a motion says comes on top. Read right, the joints give
// the pose the mesh was made in.
RE_TEST_DATA(data_joints_of_heads_and_hands_rest_as_made) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Person person = fl::load_costume(install, "trent");
    for (const std::string& path : {person.head, person.left, person.right}) {
        const fl::Figure figure = fl::load_figure(fl::Utf::parse(fl::read_file(path)));
        size_t joints = 0, off = 0;
        for (const fl::Bone& bone : figure.bones) {
            if (bone.parent < 0) continue;
            const fl::Mat4 made = fl::inverse_rigid(figure.bones[static_cast<size_t>(bone.parent)].bind) * bone.bind;
            float most = 0;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) most = std::max(most, std::fabs(made.m[i][j] - bone.rest.m[i][j]));
            ++joints;
            off += most > 0.02f;
        }
        check(joints >= 20 && off == 0, std::to_string(off) + " of " + std::to_string(joints) + " joints differ");
    }
}
