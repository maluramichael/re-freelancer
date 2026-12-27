// A scene as it plays: on a made-up script, and the first film of the campaign in the bar of Manhattan.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

#include "assets/figure.h"
#include "audio/mixer.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/people.h"
#include "data/stage.h"
#include "data/texts.h"
#include "game/front_end.h"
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

// A space script hangs on an object of the mission: what is tied to the entity marked "main_object" goes where it is.
RE_TEST(scene_run_hangs_on_the_object_of_the_mission) {
    const std::string source =
        "duration = 4\n"
        "entities = { { entity_name = \"Screen\", type = MONITOR }, { entity_name = \"Chase\", type = CAMERA },\n"
        "  { entity_name = \"Spot\", type = MARKER },\n"
        "  { entity_name = \"Object\", type = MARKER, userprops = { main_object = \"\" } } }\n"
        "events = { { 0, SET_CAMERA, { \"Screen\", \"Chase\" } },\n"
        "  { 0, ATTACH_ENTITY, { \"Chase\", \"Spot\" }, { duration = 4, flags = POSITION, target_type = ROOT } },\n"
        "  { 0, ATTACH_ENTITY, { \"Spot\", \"Object\" }, { duration = 0, offset = { 0, 0, 5 },\n"
        "    flags = POSITION + ENTITY_RELATIVE, target_type = ROOT } } }\n";
    const std::map<std::string, fl::Motion> motions;
    const fl::Mat4 start = fl::translation({100, 0, 0}) * fl::rotation_y(1.5707963f);
    fl::SceneScript script = fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end())));
    for (fl::SceneEntity& entity : script.entities)
        if (entity.anchor) entity.camera.world = start;
    fl::SceneRun run(std::move(script), motions);
    run.step();
    check(near_to(place(run.lens().world), {105, 0, 0}),
          "beside it, as it is turned: " + text(place(run.lens().world)));
    run.step();
    run.anchor(fl::translation({0, 50, 0}));
    check(near_to(place(run.world("Object")), {0, 50, 0}), "the object: " + text(place(run.world("Object"))));
    // The marker was tied for a moment only and stays; a camera tied to it stays with it.
    check(near_to(place(run.lens().world), {105, 0, 0}), "left behind: " + text(place(run.lens().world)));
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
void walk_to_bar(fl::Voyage& voyage) {
    int idle = 0;
    for (int i = 0; i < 60 * 200; ++i) {
        play(voyage, idle);
        if (!voyage.story()->film()) continue;
        if (fl::same_name(voyage.visit()->room(), "Bar")) return;
        voyage.press(' ');
    }
    check(false, "no film in the bar");
}

void to_the_bar(fl::Voyage& voyage, fl::Mixer* mixer = nullptr) {
    voyage.show_films(true);
    voyage.begin_mission("M01a", mixer);
    walk_to_bar(voyage);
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

// 0..255, of what is between the bars above and below a film.
fl::Vec3 mean_color(const fl::Image& picture) {
    fl::Vec3 sum;
    const size_t bar = picture.pixels.size() / 7;
    for (size_t i = bar; i < picture.pixels.size() - bar; ++i) {
        const std::uint32_t p = picture.pixels[i];
        sum = sum + fl::Vec3{static_cast<float>(p >> 16 & 255u), static_cast<float>(p >> 8 & 255u),
                             static_cast<float>(p & 255u)};
    }
    return sum * (1.0f / static_cast<float>(picture.pixels.size() - 2 * bar));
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
    // The barkeeper close up, lit as in a recording of the original: there 48, 42, 40 at this moment.
    check(film_to(voyage, 46), "listens");
    const fl::Vec3 mean = mean_color(fl::render_software(voyage.show(16.0f / 9), 320, 180));
    check(fl::length(mean - fl::Vec3{48, 42, 40}) < 15, "as dark as the original: " + text(mean));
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

RE_TEST(scene_run_tells_what_sounds_and_how_loud) {
    const std::string source =
        "duration = 5\n"
        "entities = { { entity_name = \"Line\", type = SOUND, template_name = \"hello\", audioprops = { attenuation = "
        "-3 } },\n"
        "  { entity_name = \"Wind\", type = 6, template_name = \"wind\", flags = 2 },\n"
        "  { entity_name = \"Named\", type = SOUND, template_name = \"wind\", flags = REFERENCE + SPATIAL } }\n"
        "events = { { 0, START_SOUND, { \"Wind\" }, { duration = 9, flags = LOOP } },\n"
        "  { 0, START_SOUND, { \"Named\" }, { duration = 9 } },\n"
        "  { 1, START_SOUND, { \"Line\" }, { duration = 1, start_time = 500 } },\n"
        "  { 1, START_AUDIO_PROP_ANIM, { \"Wind\" }, { duration = 2, audioprops = { attenuation = -20, pan = 10 } } "
        "},\n"
        "  { 3, START_SOUND, { \"Line\" }, { duration = 1 } }, { 3.5, START_SOUND, { \"Line\" }, { duration = 1 } } "
        "}\n";
    const std::map<std::string, fl::Motion> none;
    fl::SceneRun run(fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end()))), none);
    const auto names = [&run] {
        std::string all;
        for (const fl::SceneSounding& sound : run.sounds()) all += sound.entity->name + " ";
        return all;
    };
    check(names() == "Wind ", "at the start, without the one that is only named: " + names());
    check(run.sounds()[0].event->loops && run.sounds()[0].entity->spatial, "its flags");
    run_to(run, 1.5);
    check(names() == "Wind Line ", "the line: " + names());
    check(!run.sounds()[1].event->loops && run.level("line").attenuation == -3, "the level of the entity");
    run_to(run, 2);
    const fl::SceneLevel half = run.level("Wind");
    check(names() == "Wind ", "over after its duration: " + names());
    check(std::fabs(half.attenuation + 10) < 0.01f && std::fabs(half.pan - 5) < 0.01f, "half way down");
    run_to(run, 3.2);
    check(run.level("Wind").attenuation == -20, "stays there");
    const fl::SceneEvent* first = run.sounds()[1].event;
    run_to(run, 3.6);
    check(names() == "Wind Line " && run.sounds()[1].event != first, "started again, once: " + names());
    run_to(run, 5);
    check(run.over() && run.sounds().empty(), "the end of the scene ends every sound: " + names());
}

// A made-up script: a lamp of the set that it only refers to, one of its own on a marker's way, one as the goal.
RE_TEST(scene_run_switches_and_changes_lights) {
    const std::string source =
        "duration = 8\n"
        "entities = { { entity_name = \"Room\", type = SCENE, ambient = { 51, 0, 0 } },\n"
        "  { entity_name = \"SetLamp\", type = LIGHT, flags = REFERENCE, lightprops = { on = \"Y\" } },\n"
        "  { entity_name = \"Spot\", type = LIGHT, lt_grp = 3, spatialprops = { pos = { 0, 2, 0 } },\n"
        "    lightprops = { on = \"N\", type = L_SPOT, direction = { 0, -1, 0 }, diffuse = { 1, 1, 1 },\n"
        "      range = 9, cutoff = 90, theta = 60, atten = { 1, 0, 0 } } },\n"
        "  { entity_name = \"Goal\", type = LIGHT, flags = REFERENCE, lightprops = { on = 0, diffuse = { 0, 1, 0 } } } "
        "}\n"
        "events = { { 1, START_LIGHT_PROP_ANIM, { \"Spot\" }, { duration = 0, lightprops = { on = \"Y\" } } },\n"
        "  { 2, START_LIGHT_PROP_ANIM, { \"Spot\" }, { duration = 2, lightprops = { diffuse = { 0, 0, 1 }, range = 5 } "
        "} },\n"
        "  { 5, START_LIGHT_PROP_ANIM, { \"SetLamp\", \"Goal\" }, { duration = 2, lightprops = { diffuse = { 1, 1, 1 "
        "}, on = \"N\" } } } }\n";
    fl::Stage set;
    set.ambient = {0, 0, 0.1f};
    fl::StageLight lamp;
    lamp.name = "setlamp";
    lamp.color = {1, 0, 0};
    lamp.position = {0, 2, 0};
    lamp.range = 9;
    set.lights.push_back(lamp);
    const std::map<std::string, fl::Motion> none;
    fl::SceneRun run(fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end()))), none, set);
    const auto at = [&run](int group, fl::Vec3 point = {}) {
        return fl::light_at(run.lighting(), point, {0, 1, 0}, {group, true, true});
    };
    check(near_to(at(3), {0.2f, 0, 0}), "the scene's ambient instead of the set's, the spot off: " + text(at(3)));
    check(run.lighting().lights.size() == 3, "the set's lamp is not added again");
    check(near_to(at(0), {1, 0, 0}), "the set's lamp lights group 0: " + text(at(0)));
    run_to(run, 1);
    check(near_to(at(3), {1, 1, 1}), "on: " + text(at(3)));
    check(near_to(at(0), {1, 0, 0}), "and only for its group: " + text(at(0)));
    check(near_to(at(3, {3, 0, 0}), {0.2f, 0, 0}), "outside its cone: " + text(at(3, {3, 0, 0})));
    run_to(run, 3);
    check(near_to(at(3), {0.7f, 0.5f, 1}), "half way to blue: " + text(at(3)));
    check(std::fabs(run.lighting().lights[1].range - 7) < 0.01f, "half way in range");
    run_to(run, 6);
    check(run.lighting().lights[0].on && near_to(run.lighting().lights[0].color, {0.5f, 0.5f, 0}),
          "half way to the second light: " + text(run.lighting().lights[0].color));
    run_to(run, 7);
    check(!run.lighting().lights[0].on, "off when the way is done");

    const std::string dark =
        "duration = 1\nentities = { { entity_name = \"Room\", type = SCENE, ambient = { 0, 0, 0 } } }\n";
    const fl::SceneRun quiet(fl::read_scene_script(fl::parse_script(fl::Bytes(dark.begin(), dark.end()))), none, set);
    check(near_to(quiet.lighting().ambient, {0, 0, 0}),
          "a black scene takes the set's place too: " + text(quiet.lighting().ambient));
}

namespace {

double loudness(fl::Mixer& mixer, size_t frames) {
    std::vector<std::int16_t> out(frames * 2);
    mixer.mix(out.data(), frames);
    double sum = 0;
    for (const std::int16_t sample : out) sum += static_cast<double>(sample) * sample;
    return std::sqrt(sum / static_cast<double>(out.size()));
}

}  // namespace

// The times are those of the script.
RE_TEST_DATA(data_scene_in_the_bar_is_heard) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    const bool german = false;
    fl::Voyage voyage(install, texts, german);
    to_the_bar(voyage, &mixer);
    if (!voyage.story()->film()) return;
    std::map<const fl::SceneEvent*, double> begun;
    std::string spoken;
    double loudest = 0;
    while (voyage.story()->film() && voyage.story()->film()->run().time() < 30) {
        voyage.advance(1.0 / 60);
        const fl::SceneRun& run = voyage.story()->film()->run();
        for (const fl::SceneSounding& sound : run.sounds()) {
            if (!begun.emplace(sound.event, run.time()).second) continue;
            check(run.time() - sound.event->time < 0.02, sound.entity->name + " starts late");
            const std::string name = fl::lower(sound.entity->template_name);
            if (name.compare(0, 3, "dx_") == 0)
                spoken += name + "@" + std::to_string(std::lround(run.time() * 10)) + " ";
        }
        const double now = loudness(mixer, fl::Mixer::kRate / 60);
        if (run.time() > 19.4 && run.time() < 20.3) loudest = std::max(loudest, now);
    }
    check(spoken ==
              "dx_s003x_0101_trent@193 dx_s003x_0201_manhtn_bar@212 dx_s003x_0301_trent@237 "
              "dx_s003x_0401_manhtn_bar@279 ",
          "who speaks when, in tenths of a second: " + spoken);
    check(begun.size() > 40, "steps and glasses too: " + std::to_string(begun.size()));
    check(loudest > 300, "the first line is heard: " + std::to_string(loudest));
    check(mixer.voices() >= 2, "music and ambience of the room under it: " + std::to_string(mixer.voices()));
    voyage.press(' ');
    check(!voyage.story()->film(), "skipped");
    check(mixer.voices() == 2, "the room's two go on: " + std::to_string(mixer.voices()));
}

// The settings during the first film of the bar (Escape would skip it): silence, then the scene sounds on from where it
// was, sample for sample as if nobody had looked away. The music is off, the menu's own would be heard.
RE_TEST_DATA(data_scene_stands_still_in_the_menu) {
    const fl::Install install = fl::open_install(game_dir);
    constexpr int kF10 = 0x79, kEscape = 0x1B;
    constexpr size_t kTickFrames = fl::Mixer::kRate / 60;
    const auto heard = [&](bool away) {
        fl::IniFile ini("[audio]\nmusic = 0\n");
        fl::Mixer mixer;
        fl::FrontEnd front(install, ini, mixer, [](const std::string&, int) { return fl::Image{}; });
        front.key(0x0D);  // new game
        std::vector<std::int16_t> out;
        if (!front.voyage()) return out;
        fl::Voyage& voyage = *front.voyage();
        walk_to_bar(voyage);
        std::vector<std::int16_t> tick(kTickFrames * 2);
        while (voyage.story()->film() && voyage.story()->film()->run().time() < 19.8) {
            voyage.advance(1.0 / 60);
            mixer.mix(tick.data(), kTickFrames);
        }
        if (away) {
            front.key(kF10);
            check(front.screen() == fl::Screen::Options, "in the settings");
            std::vector<std::int16_t> silent(fl::Mixer::kRate * 4, 1);
            mixer.mix(silent.data(), fl::Mixer::kRate * 2);
            check(std::all_of(silent.begin(), silent.end(), [](std::int16_t s) { return s == 0; }), "silence");
            front.key(kEscape);
            check(front.screen() == fl::Screen::Space, "back");
        }
        out.resize(fl::Mixer::kRate);
        mixer.mix(out.data(), fl::Mixer::kRate / 2);
        return out;
    };
    const std::vector<std::int16_t> seen = heard(false);
    check(std::any_of(seen.begin(), seen.end(), [](std::int16_t s) { return s != 0; }), "a line is spoken");
    const std::vector<std::int16_t> again = heard(false), back = heard(true);
    const auto apart = [&seen](const std::vector<std::int16_t>& other) {
        size_t count = 0, first = seen.size();
        int most = 0;
        for (size_t i = 0; i < seen.size() && i < other.size(); ++i) {
            if (seen[i] == other[i]) continue;
            ++count;
            first = std::min(first, i);
            most = std::max(most, std::abs(seen[i] - other[i]));
        }
        return std::to_string(count) + " differ, first " + std::to_string(first) + ", most " + std::to_string(most);
    };
    check(again == seen, "two runs alike: " + apart(again));
    check(back == seen, "it goes on where it was: " + apart(back));
}

// The voices of the room are begun once: their numbers in the mixer stay while the scene comes and goes.
RE_TEST_DATA(data_bar_keeps_its_music_around_the_scene) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    const bool german = false;
    fl::Voyage voyage(install, texts, german);
    to_the_bar(voyage, &mixer);
    if (!voyage.story()->film() || !voyage.room_sound()) return check(false, "a scene and the room's sound");
    const fl::RoomSound& sound = *voyage.room_sound();
    const int music = sound.voice(fl::kRoomMusic), ambience = sound.voice(fl::kRoomAmbience);
    const auto same = [&](const char* when) {
        check(sound.voice(fl::kRoomMusic) == music && sound.voice(fl::kRoomAmbience) == ambience &&
                  mixer.playing(music) && mixer.playing(ambience),
              std::string("the same two voices ") + when);
    };
    check(music != 0 && ambience != 0, "music and ambience as one enters");
    same("as the scene begins");
    check(film_to(voyage, 30), "it plays");
    same("during the scene");
    voyage.press(' ');
    for (int i = 0; i < 60 * 3; ++i) voyage.advance(1.0 / 60);
    check(!voyage.story()->film(), "over");
    same("after it");
    voyage.launch("Li01_01_Base");
    voyage.advance(1.0 / 60);
    check(!mixer.playing(music) && sound.voice(fl::kRoomMusic) == 0 && sound.voice(fl::kRoomAmbience) == 0,
          "launching ends both");
}

RE_TEST_DATA(data_room_sound_goes_on_turns_down_and_plays_once) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::BaseRooms rooms = fl::load_base_rooms(install, "Li01_01_Base");
    const fl::Room* bar = rooms.room("Bar");
    check(bar && !bar->music.empty() && !bar->ambience.empty(), "the bar names music and ambience");
    if (!bar) return;
    fl::Mixer mixer;
    fl::RoomSound sound(install, mixer);
    sound.update(bar, nullptr, 0, {});
    const double loud = loudness(mixer, fl::Mixer::kRate);
    check(mixer.voices() == 2 && loud > 0, "both sound: " + std::to_string(loud));

    const fl::RoomLevels unnamed{};
    for (int i = 0; i < 180; ++i) sound.update(bar, &unnamed, 1.0 / 60, {});
    const double low = loudness(mixer, fl::Mixer::kRate);
    check(low < loud / 4, "a scene that names neither turns them down: " + std::to_string(low));
    for (int i = 0; i < 180; ++i) sound.update(bar, nullptr, 1.0 / 60, {});
    check(loudness(mixer, fl::Mixer::kRate) > loud / 2, "and back up");
    sound.update(bar, nullptr, 0, {0, 0});
    check(loudness(mixer, 4410) == 0, "the settings apply");

    fl::Room next = *bar;
    next.ambience.clear();
    const int music = sound.voice(fl::kRoomMusic);
    sound.update(&next, nullptr, 0, {});
    check(sound.voice(fl::kRoomMusic) == music && mixer.voices() == 1, "a room with the same music goes on with it");

    next.music.clear();
    next.ambience = bar->ambience;
    next.ambience_once = true;
    sound.update(&next, nullptr, 0, {});
    for (int i = 0; i < 600 && mixer.voices() > 0; ++i) loudness(mixer, fl::Mixer::kRate);
    sound.update(&next, nullptr, 1, {});
    check(mixer.voices() == 0, "played once, not begun again: " + std::to_string(mixer.voices()));
    sound.update(nullptr, nullptr, 0, {});
    check(mixer.voices() == 0, "none outside of a room");
}

// No sound is ever waited for: with none of the files, the scene is as long as with all.
RE_TEST_DATA(data_scene_without_its_sounds_still_ends) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Install deaf = install;
    deaf.data_files.erase(std::remove_if(deaf.data_files.begin(), deaf.data_files.end(),
                                         [](const fl::DataFile& file) { return file.key == "sounds"; }),
                          deaf.data_files.end());
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    const bool german = false;
    fl::Voyage voyage(deaf, texts, german);
    to_the_bar(voyage, &mixer);
    if (!voyage.story()->film()) return;
    const double length = voyage.story()->film()->run().script().length;
    check(film_to(voyage, 20) && mixer.voices() == 0, "nothing to hear");
    check(film_to(voyage, length - 0.1), "plays on");
    check(!film_to(voyage, length + 0.1), "and ends in time");
}

namespace {

// A new game of M01a up to its first camera in space, which begins at once.
bool to_the_camera(fl::Voyage& voyage) {
    voyage.begin_mission("M01a", nullptr);
    fl::StageCamera camera;
    for (int i = 0; i < 60 * 60 && !voyage.story()->camera(camera); ++i) voyage.advance(1.0 / 60);
    return voyage.story()->camera(camera);
}

fl::StageCamera fly_on(fl::Voyage& voyage, double seconds) {
    for (int i = 0; i < std::lround(seconds * 60); ++i) voyage.advance(1.0 / 60);
    fl::StageCamera camera;
    check(voyage.story()->camera(camera), "still on the camera");
    return camera;
}

size_t overlay_parts(const fl::Voyage& voyage) {
    fl::Scene scene;
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0xFFFFFFFFu}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    return scene.overlay.size();
}

}  // namespace

// The first camera M01a calls in space: over Freeport 7, on a path, looking at a marker of its script.
RE_TEST_DATA(data_scene_camera_of_the_first_mission) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const bool german = false;
    fl::Voyage voyage(install, texts, german);
    voyage.show_films(true);
    check(to_the_camera(voyage), "a camera of the mission");
    fl::StageCamera camera = fly_on(voyage, 0);
    const fl::Vec3 marker{3581.2f, 1025.0f, -21047.9f};
    const fl::Vec3 look = fl::transform_direction(camera.world, {0, 0, -1});
    check(fl::length(look - fl::normalize(marker - place(camera.world))) < 0.001f,
          "looks at its marker: " + text(look));
    camera = fly_on(voyage, 5);
    check(fl::length(place(camera.world) - fl::Vec3{2917.5f, 1286.9f, -21787.4f}) < 1,
          "5 s: " + text(place(camera.world)));
    camera = fly_on(voyage, 15);
    check(fl::length(place(camera.world) - fl::Vec3{3496.7f, 1146.8f, -21618.9f}) < 1,
          "20 s: " + text(place(camera.world)));
    const fl::Scene seen = voyage.show(16.0f / 9);
    check(near_to(place(fl::inverse_rigid(seen.view)), place(camera.world)), "the picture is taken from there");
    check(voyage.letterbox() == 1 && overlay_parts(voyage) == 2, "two bars, no HUD and no radio window over them");

    const auto nose = [&voyage] { return fl::transform_direction(voyage.space().ship().rotation, {0, 0, -1}); };
    const fl::Vec3 held = nose();
    voyage.point(0.5f, 0.5f);
    voyage.button(true);
    fly_on(voyage, 1);
    check(near_to(nose(), held), "the mouse does not turn the ship while the camera looks elsewhere: " + text(nose()));
    voyage.fly_through_cameras();
    fly_on(voyage, 1);
    check(!near_to(nose(), held), "the story pilot's mouse does: " + text(nose()));
    voyage.button(false);

    voyage.press(0x0D);
    check(!voyage.story()->camera(camera), "Enter gives the flight view back");
    voyage.advance(0.1);
    check(std::fabs(voyage.letterbox() - 0.7f) < 0.01f && overlay_parts(voyage) == 2,
          "the bars leave in a third of a second: " + std::to_string(voyage.letterbox()));
    voyage.advance(0.1);
    voyage.advance(0.1);
    voyage.advance(0.1);
    check(voyage.letterbox() == 0 && overlay_parts(voyage) > 2, "and the HUD is back");
    const fl::Scene after = voyage.show(16.0f / 9);
    const fl::Vec3 back = place(fl::inverse_rigid(after.view));
    check(fl::length(back - voyage.space().ship().position) < 100, "behind the ship again: " + text(back));

    fl::Voyage unseen(install, texts, german);
    check(to_the_camera(unseen), "the camera runs without anybody watching");
    unseen.press(0x0D);
    check(unseen.story()->camera(camera), "and takes no key then");
}

// The original shows its bars for the 3 s of a launch and on the last stretch into a base.
RE_TEST_DATA(data_bars_at_a_launch_and_into_a_base) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const bool german = false;
    fl::Voyage voyage(install, texts, german);
    const auto pass = [&voyage](int tenths) {
        for (int i = 0; i < tenths; ++i) voyage.advance(0.1);
    };
    voyage.launch("Li01_01_Base");
    pass(10);
    check(voyage.letterbox() == 1 && overlay_parts(voyage) == 2, "two bars and no HUD while being launched");
    pass(30);
    check(voyage.letterbox() == 0 && overlay_parts(voyage) > 2, "gone after the launch");

    fl::Space& space = voyage.space();
    space.select(space.sector().find_base("Li01_01_Base"));
    space.order(fl::Order::Dock);
    double flown = 0, barred = 0;
    for (; flown < 120 && voyage.docked().empty(); flown += 0.1) {
        voyage.advance(0.1);
        if (voyage.docked().empty() && voyage.letterbox() > 0) barred += 0.1;
    }
    check(!voyage.docked().empty(), "docked");
    check(barred > 3 && barred < 5.5 && flown > barred + 1,
          "bars for the last seconds: " + std::to_string(barred) + " of " + std::to_string(flown));
}
