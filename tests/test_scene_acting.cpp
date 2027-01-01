// Scene acting beyond recorded motions: looking, reaching, effects and idle blends.
#include <algorithm>
#include <cmath>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>

#include "assets/figure.h"
#include "assets/motion.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/motion_library.h"
#include "data/script.h"
#include "data/script_values.h"
#include "data/stage.h"
#include "game/cast.h"
#include "game/effect_library.h"
#include "game/scene_run.h"
#include "game/scene_view.h"
#include "game/visit.h"
#include "re/test.h"

namespace {
using re::test::check;

constexpr float kDegree = 3.14159265f / 180;

// A made-up neck: hips, neck, head and a nose in front of it, each joint half a metre over the last one. The faces
// look along +z. Neck and head turn at most 20 and 30 degrees sideways.
fl::Figure neck() {
    fl::Figure figure;
    const char* const names[] = {"root", "neck", "head", "nose"};
    for (int i = 0; i < 4; ++i) {
        fl::Bone bone;
        bone.name = names[i];
        bone.parent = i - 1;
        bone.origin = i == 3 ? fl::Vec3{0, 0, 0.2f} : fl::Vec3{0, i == 0 ? 0.0f : 0.5f, 0};
        bone.bind = i == 0 ? fl::Mat4() : figure.bones.back().bind * fl::translation(bone.origin);
        figure.bones.push_back(bone);
        figure.order.push_back(i);
    }
    const float sideways[] = {0, 20, 30, 0};
    for (int i = 0; i < 4; ++i) {
        figure.bones[static_cast<size_t>(i)].most = {sideways[i] != 0 ? 1.0f : 0.0f, sideways[i] * kDegree, 0};
        figure.bones[static_cast<size_t>(i)].least = figure.bones[static_cast<size_t>(i)].most * -1.0f;
    }
    return figure;
}

// How far off the face of the head is from a point, degrees.
float off(const std::vector<fl::Mat4>& pose, fl::Vec3 target) {
    const fl::Mat4& head = pose[2];
    const fl::Vec3 face = fl::transform_direction(head, {0, 0, 1});
    const fl::Vec3 to = fl::normalize(target - fl::Vec3{head.m[0][3], head.m[1][3], head.m[2][3]});
    return std::acos(std::fmin(1.0f, fl::dot(face, to))) / kDegree;
}

fl::Aim at(fl::Vec3 marker) {
    fl::Aim aim;
    aim.bone = "head";
    aim.above = 1;
    aim.target = marker;
    return aim;
}

}  // namespace

RE_TEST(a_head_follows_a_marker_within_its_limits) {
    const fl::Figure figure = neck();
    const auto aimed = [&](const fl::Aim& aim) {
        std::vector<fl::Mat4> pose = fl::bind_pose(figure);
        check(fl::aim(figure, pose, aim), "the head is found");
        return pose;
    };
    // 40 degrees to the side is within neck and head together, also a bit up.
    const fl::Vec3 near_by{std::sin(40 * kDegree) * 2, 1.0f, std::cos(40 * kDegree) * 2};
    check(off(aimed(at(near_by)), near_by) < 1, "looks at it: " + std::to_string(off(aimed(at(near_by)), near_by)));
    for (const float side : {-25.0f, 25.0f}) {
        const fl::Vec3 marker{std::sin(side * kDegree) * 2, 1.4f, std::cos(side * kDegree) * 2};
        check(off(aimed(at(marker)), marker) < 1, "follows it up: " + std::to_string(off(aimed(at(marker)), marker)));
    }
    // 90 degrees: neck and head give 50, the rest stays.
    const fl::Vec3 beside{2, 1.0f, 0};
    const std::vector<fl::Mat4> held = aimed(at(beside));
    check(std::fabs(off(held, beside) - 40) < 2, "held at its limits: " + std::to_string(off(held, beside)));
    fl::Aim free = at(beside);
    free.free = true;
    check(off(aimed(free), beside) < 1, "a script may ask for more");
    fl::Aim half = free;
    half.share = 0.5f;
    check(std::fabs(off(aimed(half), beside) - 45) < 3, "half way: " + std::to_string(off(aimed(half), beside)));
    std::vector<fl::Mat4> pose = fl::bind_pose(figure);
    fl::Aim nobody = at(beside);
    nobody.bone = "tail";
    check(!fl::aim(figure, pose, nobody), "no such bone");
}

RE_TEST(a_joint_chain_reaches_for_a_thing) {
    const fl::Figure figure = neck();
    fl::Aim aim = at({0.6f, 0.8f, 0});
    aim.bone = "head";
    aim.above = 2;  // neck and the hips stay: the neck turns
    aim.reach = true;
    aim.free = true;
    std::vector<fl::Mat4> pose = fl::bind_pose(figure);
    fl::aim(figure, pose, aim);
    const fl::Vec3 head{pose[2].m[0][3], pose[2].m[1][3], pose[2].m[2][3]};
    // Half a metre from the neck at (0, 0.5, 0), towards the thing.
    const fl::Vec3 wanted = fl::Vec3{0, 0.5f, 0} + fl::normalize(fl::Vec3{0.6f, 0.3f, 0}) * 0.5f;
    check(fl::length(head - wanted) < 0.02f,
          "as near as the neck lets it: " + std::to_string(fl::length(head - wanted)));
}

RE_TEST(a_scene_tells_who_looks_where_and_which_effect_runs) {
    const std::string source =
        "duration = 9\n"
        "entities = { { entity_name = \"Guest\", type = DEFORMABLE },\n"
        "  { entity_name = \"Spot\", type = MARKER, spatialprops = { pos = { 3, 1, 4 } } },\n"
        "  { entity_name = \"Smoke\", type = PSYS, template_name = \"x\", psysprops = { sparam = 0.2 } } }\n"
        "events = {\n"
        "  { 1, START_IK, { \"Guest\", \"Spot\" }, { duration = 2, end_effector = \"Body_Head\", count_to_root = 1,\n"
        "      front = Z_AXIS, up = NEG_Y_AXIS, point_at = 1, event_flags = 128, transition_duration = 1,\n"
        "      target_type = ROOT } },\n"
        "  { 1, START_PSYS, { \"Smoke\" }, { duration = 3 } },\n"
        "  { 2, START_PSYS_PROP_ANIM, { \"Smoke\" }, { duration = 1, psysprops = { sparam = 1 } } },\n"
        "}\n";
    const fl::MotionSet none;
    fl::SceneRun run(fl::read_scene_script(fl::parse_script(fl::Bytes(source.begin(), source.end()))), none);
    const auto run_to = [&](double seconds) {
        while (run.time() < seconds - 1e-6) run.step();
    };
    check(run.aims("guest").empty() && !run.shine("smoke").on, "nothing yet");
    run_to(1.5);
    auto aims = run.aims("guest");
    check(aims.size() == 1 && aims[0].bone == "body_head" && aims[0].above == 0 && aims[0].free && !aims[0].reach,
          "a look of the head alone: one joint counted, none above it");
    check(aims.size() == 1 && aims[0].front == 2 && aims[0].up == 4 && std::fabs(aims[0].share - 0.5f) < 0.02f,
          "half way there");
    check(aims.size() == 1 && fl::length(aims[0].target - fl::Vec3{3, 1, 4}) < 0.01f, "at the spot");
    check(run.shine("smoke").on && std::fabs(run.shine("smoke").sparam - 0.2f) < 0.01f, "the smoke as it starts");
    run_to(3.5);
    aims = run.aims("guest");
    check(aims.size() == 1 && std::fabs(aims[0].share - 0.5f) < 0.02f, "lets go as slowly");
    check(std::fabs(run.shine("smoke").sparam - 1) < 0.01f, "fed more");
    run_to(4.2);
    check(run.aims("guest").empty() && !run.shine("smoke").on, "over");
}

RE_TEST(motions_of_a_room_blend_into_one_another) {
    fl::MotionSet motions;
    fl::Motion motion;
    motion.length = 1;
    motions.emplace("sit", std::make_shared<fl::Motion>(motion));
    motions.emplace("wave", std::make_shared<fl::Motion>(motion));
    const std::vector<fl::Cast::Cue> cues = {{0, "sit", 0.5}, {4, "wave", 2}};
    const auto at = [&](double seconds) { return fl::Cast::running(cues, motions, 8, seconds); };
    check(at(1).size() == 1 && at(1)[0].share == 1, "the first alone");
    check(at(5).size() == 2 && std::fabs(at(5)[1].share - 0.5f) < 0.01f, "the second half over");
    check(std::fabs(at(5)[0].at - 5) < 0.01 && std::fabs(at(5)[1].at - 1) < 0.01, "each where it is");
    // A new round begins out of the pose the last one ended in.
    const auto again = at(8.25);
    check(again.size() == 3 && again[1].share == 1 && std::fabs(again[2].share - 0.5f) < 0.01f,
          "across the start over");
}

// The first film of the campaign, in the bar of Manhattan: whoever is told to look at someone's head does so.
RE_TEST_DATA(data_heads_turn_to_the_speaker_in_the_bar_of_manhattan) {
    const fl::Install install = fl::open_install(game_dir);
    const std::string path = fl::resolve(install.data_dir, "scripts/story/s003x_nrml_manhtn_bar_li_01_Bar_01.thn");
    const fl::Stage stage;
    fl::SceneView view(install, stage, path);
    const fl::SceneRun& run = view.run();
    // The face of a head is where its head bone's z axis points (bodies as made look along -z).
    const auto face = [&](const std::string& who, fl::Vec3 to, float& degrees) {
        fl::Mat4 head;
        if (!view.find(who, "body_head", head)) return false;
        const fl::Mat4 world = run.world(who) * head;
        const fl::Vec3 ahead = fl::transform_direction(world, {0, 0, 1});
        const fl::Vec3 there = fl::normalize(to - fl::Vec3{world.m[0][3], world.m[1][3], world.m[2][3]});
        degrees = std::acos(std::fmin(1.0f, fl::dot(ahead, there))) / kDegree;
        return true;
    };
    int looks = 0;
    float worst = 0;
    std::map<std::string, double> checked;
    while (!run.over()) {
        view.step();
        for (const fl::SceneEntity& entity : run.script().entities) {
            const auto aims = run.aims(entity.name);
            // Only a look of the head that has taken over fully and is the only one of it.
            const fl::SceneAim* head = nullptr;
            int of_head = 0;
            for (const fl::SceneAim& aim : aims)
                if (aim.bone == "body_head") head = &aim, ++of_head;
            if (of_head != 1 || head->share < 1 || !head->free || run.time() < checked[entity.name] + 1) continue;
            float degrees = 0;
            if (!face(entity.name, head->target, degrees)) continue;
            checked[entity.name] = run.time();
            ++looks;
            worst = std::max(worst, degrees);
        }
    }
    std::printf("looks checked %d, worst %.1f degrees\n", looks, worst);
    check(looks > 10, "looks in the film: " + std::to_string(looks));
    check(worst < 8, "off by " + std::to_string(worst) + " degrees");
}

RE_TEST_DATA(data_a_head_turn_leaves_the_neck_seam_on_the_body) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Person person;
    person.body = fl::resolve(install.data_dir, "characters/bodies/pl_female2_journeyman_body.dfm");
    person.head = fl::resolve(install.data_dir, "characters/heads/ge_male1_head.dfm");
    fl::RoomAssets assets;
    fl::Puppet puppet(person, assets);
    const auto head = assets.figure(person.head);
    const auto draw_head = [&] {
        fl::Scene scene;
        puppet.draw(scene, {}, {}, {});
        std::vector<std::optional<fl::Vec3>> points(head->figure.vertices.size());
        for (const auto& group : head->figure.groups) {
            if (group.indices.empty()) continue;
            const auto draw = std::find_if(scene.draws.begin(), scene.draws.end(),
                                           [&](const fl::Draw& item) { return item.indices == group.indices.data(); });
            if (draw == scene.draws.end()) throw std::runtime_error("the head is drawn");
            for (const auto index : group.indices)
                points[group.vertices.first + index] = fl::transform_point(draw->world, draw->vertices[index].position);
        }
        return points;
    };
    const auto rest = draw_head();
    fl::Aim look = at({2, 1.5f, -2});
    look.bone = "body_head";
    look.above = 0;
    look.free = true;
    puppet.aim({look});
    const auto turned = draw_head();
    size_t seam = 0;
    float seam_motion = 0, face_motion = 0;
    for (size_t i = 0; i < rest.size(); ++i) {
        const auto span = head->figure.spans[i];
        const auto& before = rest[i];
        const auto& after = turned[i];
        if (span.second != 1 || !before || !after) continue;
        const int bone = head->figure.weights[static_cast<size_t>(span.first)].bone;
        const float distance = fl::length(*after - *before);
        if (bone == 3) {
            ++seam;
            seam_motion = std::max(seam_motion, distance);
        }
        if (bone == 2) face_motion = std::max(face_motion, distance);
    }
    check(seam > 0, "vertices fully weighted to the neck");
    check(seam_motion < 0.0001f, "the neck seam stays with the chest: " + std::to_string(seam_motion));
    check(face_motion > 0.03f, "the face follows the head turn: " + std::to_string(face_motion));
}

// Scenes start the effects of the effect table by their names.
RE_TEST_DATA(data_scene_effects_of_the_game_run) {
    const fl::Install install = fl::open_install(game_dir);
    fl::EffectLibrary effects(install);
    int named = 0, known = 0;
    std::set<std::string> unknown;
    for (const char* folder : {"scripts/story", "scripts/bases"}) {
        for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, folder))) {
            if (fl::extension(path) != ".thn") continue;
            const fl::SceneScript script = fl::read_scene_script(fl::parse_script(fl::read_file(path)));
            for (const fl::SceneEntity& entity : script.entities) {
                if (entity.kind != fl::SceneEntityKind::Effect) continue;
                ++named;
                if (effects.find(fl::lower(entity.template_name)))
                    ++known;
                else
                    unknown.insert(entity.template_name);
            }
        }
    }
    std::string rest;
    for (const std::string& name : unknown) rest += " " + name;
    std::printf("effects of the scenes: %d of %d, without particles:%s\n", known, named, rest.c_str());
    check(named > 500 && known * 10 > named * 9, "most have particles");

    const fl::Stage stage;
    fl::SceneView view(install, stage, fl::resolve(install.data_dir, "scripts/bases/br_03_cityscape_ambi_day_01.thn"));
    size_t most = 0;
    for (int tick = 0; tick < 60 * 5 && !view.run().over(); ++tick) {
        view.step();
        most = std::max(most, view.particles());
    }
    check(most > 0, "particles in the smoke over the city: " + std::to_string(most));
}

RE_TEST_DATA(data_returning_to_the_trader_reads_no_motion_files) {
    const fl::Install install = fl::open_install(game_dir);
    constexpr bool kGerman = false;
    fl::Visit visit(install, "Li01_01_base", kGerman);
    check(visit.go("Trader"), "enter Manhattan's trader");
    const size_t files = install.motions->files_opened();
    const size_t bytes = install.motions->bytes_read();
    check(files > 0 && bytes > 0 && bytes < 48 * 1024 * 1024, "only the UTF index and the requested motions were read");

    check(visit.go("Cityscape") && visit.go("Trader"), "return to the trader");
    check(install.motions->files_opened() == files && install.motions->bytes_read() == bytes,
          "returning to the same cast requires no motion-file I/O");
}
