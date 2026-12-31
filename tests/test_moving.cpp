// Moving parts of the models: joints and their channels, doors, what turns all the time, guns and the sets of the
// rooms.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/moving.h"
#include "data/room.h"
#include "data/ships.h"
#include "game/gun_view.h"
#include "game/moving.h"
#include "game/room_view.h"
#include "re/test.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"

namespace {

using re::test::check;
using Kind = fl::ModelJoint::Kind;

constexpr float kHalfTurn = 3.14159265f;

fl::Vec3 place(const fl::Mat4& m) {
    return fl::transform_point(m, {});
}

bool nearby(fl::Vec3 a, fl::Vec3 b) {
    return fl::length(a - b) < 0.001f;
}

// The longest way a corner of any part goes between two poses.
float travel(const fl::Model& model, const fl::ModelPose& from, const fl::ModelPose& to) {
    const std::vector<fl::Mat4> a = fl::pose_parts(model, from), b = fl::pose_parts(model, to);
    float most = 0;
    for (size_t i = 0; i < a.size(); ++i)
        for (const fl::Vec3 corner : {fl::Vec3{}, fl::Vec3{1, 0, 0}, fl::Vec3{0, 1, 0}, fl::Vec3{0, 0, 1}})
            most = std::max(most, fl::length(fl::transform_point(a[i], corner) - fl::transform_point(b[i], corner)));
    return most;
}

// With FREELANCER_PICTURES=<folder> the picture is written there.
fl::Image keep(const fl::Scene& scene, const std::string& name) {
    const fl::Image image = fl::render_software(scene, 960, 540);
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/moving-" + name + ".bmp", image);
    return image;
}

double changed(const fl::Image& a, const fl::Image& b) {
    size_t count = 0;
    for (size_t i = 0; i < a.pixels.size(); ++i) count += a.pixels[i] != b.pixels[i];
    return static_cast<double>(count) / static_cast<double>(a.pixels.size());
}

// A body of the sector, seen from `eye` in its own space.
fl::Scene look(const fl::Body& body, const fl::ModelPose& pose, fl::Vec3 eye, fl::Vec3 at) {
    fl::Scene scene;
    scene.view = fl::look_at(eye, at, {0, 1, 0});
    scene.projection = fl::perspective(0.9f, 16.0f / 9, 1, 20000);
    scene.lightings = {fl::grey_lighting(fl::normalize({0.4f, 0.6f, 0.7f}))};
    fl::add_model(scene, body.asset->model, body.asset->materials, {{}, pose});
    return scene;
}

size_t body_of(const fl::Sector& sector, const std::string& nickname) {
    const std::vector<fl::Body>& bodies = sector.scenery.bodies;
    for (size_t i = 0; i < bodies.size(); ++i)
        if (fl::same_name(bodies[i].nickname, nickname)) return i;
    throw std::runtime_error("no such body: " + nickname);
}

fl::Space space_in(const fl::Install& install, const std::string& system) {
    fl::Space space(install, fl::load_flight_stats(install, "ge_fighter", "msn_playerloadout"));
    space.enter(system);
    return space;
}

// Two parts: an arm that slides or turns on a hull that is turned itself, and a hand on the arm.
fl::Model arm(Kind kind) {
    fl::Model model;
    fl::ModelJoint joint;
    joint.parent = "hull";
    joint.origin = {10, 0, 0};
    joint.turn = fl::rotation_y(kHalfTurn / 2);
    joint.kind = kind;
    joint.axis = {0, 0, 1};
    model.joints["arm"] = joint;
    fl::ModelJoint hand;
    hand.parent = "arm";
    hand.origin = {0, 2, 0};
    model.joints["hand"] = hand;
    for (const char* name : {"Hull", "Arm", "Hand"}) {
        fl::ModelPart part;
        part.name = name;
        model.parts.push_back(part);
    }
    return model;
}

struct Tally {
    size_t models = 0, channels = 0, lost = 0, outside = 0, unread = 0;
};

bool beyond(const fl::ModelJoint& joint, const std::vector<fl::Key>& keys) {
    if (joint.kind != Kind::Turn && joint.kind != Kind::Slide) return false;
    return std::any_of(keys.begin(), keys.end(), [&](const fl::Key& key) {
        return key.angle < joint.low - 0.05f || key.angle > joint.high + 0.05f;
    });
}

void tally(const fl::Model& model, Tally& all) {
    all.models += model.motions.empty() ? 0 : 1;
    for (const auto& motion : model.motions) {
        for (const auto& bone : motion.second.bones) {
            const auto joint = model.joints.find(bone.first);
            ++all.channels;
            all.lost += joint == model.joints.end() ? 1 : 0;
            all.outside += joint != model.joints.end() && beyond(joint->second, bone.second) ? 1 : 0;
        }
    }
}

}  // namespace

// The axis of a joint is the parent's, whatever way the part itself is turned; what hangs on the part goes along.
RE_TEST(a_joint_moves_its_part_and_all_that_hangs_on_it) {
    fl::ModelPose pose;
    pose.angles["arm"] = 3;
    const std::vector<fl::Mat4> slid = fl::pose_parts(arm(Kind::Slide), pose);
    check(nearby(place(slid[0]), {0, 0, 0}) && nearby(place(slid[1]), {10, 0, 3}) && nearby(place(slid[2]), {10, 2, 3}),
          "three metres along the parent's z");
    pose.angles["arm"] = kHalfTurn / 2;
    const std::vector<fl::Mat4> turned = fl::pose_parts(arm(Kind::Turn), pose);
    check(nearby(place(turned[1]), {10, 0, 0}) && nearby(place(turned[2]), {8, 0, 0}),
          "a quarter around the parent's z");
}

// A wheel that goes on jumps from half a turn to minus half a turn: it must not whirl back in between.
RE_TEST(a_wheel_goes_on_over_the_half_turn) {
    std::vector<fl::Key> keys(2);
    keys[0].angle = kHalfTurn - 0.1f;
    keys[1].angle = -kHalfTurn + 0.1f;
    keys[1].time = 1;
    const bool turns = true;
    check(std::fabs(std::fabs(fl::sample(keys, 0.5, turns).angle) - kHalfTurn) < 0.001f, "half way is the half turn");
    check(std::fabs(fl::sample(keys, 0.5).angle) < 0.001f, "metres have no way round");
}

// A ball joint turns from its rest, not from nothing.
RE_TEST(a_ball_joint_turns_from_its_rest) {
    fl::Motion motion;
    motion.bones["arm"].resize(1);
    fl::ModelPose pose;
    pose.motions.push_back({&motion, 0});
    const std::vector<fl::Mat4> rest = fl::pose_parts(arm(Kind::Ball), pose);
    check(nearby(fl::transform_point(rest[1], {0, 0, 1}), {11, 0, 0}), "no turn is the rest");
    const float half = std::sqrt(0.5f);
    motion.bones["arm"][0].turn = {half, 0, half, 0};
    const std::vector<fl::Mat4> turned = fl::pose_parts(arm(Kind::Ball), pose);
    check(nearby(fl::transform_point(turned[1], {0, 0, 1}), {10, 0, -1}), "a quarter further");
}

RE_TEST(a_door_turns_round_on_its_way) {
    const bool open = true, shut = false;
    fl::Door door;
    for (int i = 0; i < 10; ++i) door.step(open, 3, 0.1, 0);
    check(std::fabs(door.at - 1) < 1e-6, "a second open");
    for (int i = 0; i < 5; ++i) door.step(shut, 3, 0.1, 0);
    check(std::fabs(door.at - 0.5) < 1e-6, "back from where it was");
    for (int i = 0; i < 50; ++i) door.step(open, 3, 0.1, 0);
    check(door.at == 3, "it stops open");
    fl::Door gate;
    gate.step(open, 1, 1, 5);
    for (int i = 0; i < 9; ++i) gate.step(shut, 1, 0.5, 5);
    check(gate.at == 1, "a gate waits five seconds");
    for (int i = 0; i < 4; ++i) gate.step(shut, 1, 0.5, 5);
    check(gate.at == 0, "and closes");
}

// All motions of all models: each moves a joint that is there, within what that joint allows.
RE_TEST_DATA(data_motions_of_all_models_keep_to_their_joints) {
    Tally all;
    for (const std::string& path : fl::list_files(game_dir)) {
        if (fl::extension(path) != ".cmp") continue;
        try {
            tally(fl::load_model(fl::Utf::parse(fl::read_file(path))), all);
        } catch (const std::exception&) {
            ++all.unread;
        }
    }
    std::printf("     %zu models with motions, %zu channels, %zu without a joint, %zu beyond limits, %zu unread\n",
                all.models, all.channels, all.lost, all.outside, all.unread);
    check(all.models > 150 && all.channels > 900, "the motions are read");
    check(all.lost * 50 < all.channels && all.outside * 50 < all.channels, "they fit the joints");
}

// The door of a station opens on the last leg into it and closes behind a ship that comes out.
RE_TEST_DATA(data_station_doors_open_for_the_player) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Space space = space_in(install, "Br02");
    const fl::Sector& sector = space.sector();
    const size_t body = body_of(sector, "Br02_03");
    const fl::Model& model = sector.scenery.bodies[body].asset->model;
    const int thing = sector.find("Br02_03");
    const std::string& opens = sector.scenery.bodies[body].opens;
    check(opens == "sc_open dock1" && model.motions.count(opens) == 1, "the first dock has a door: " + opens);
    fl::MovingParts parts;
    parts.update(space);
    const auto door_way = [&] {
        fl::ModelPose here, closed;
        for (const auto& running : parts.pose(sector, body).motions)
            if (running.motion == &model.motions.at(opens)) here.motions.push_back(running);
        return travel(model, closed, here);
    };
    check(door_way() == 0, "closed with nobody there");
    space.undock(thing);
    parts.update(space);
    const float open = door_way();
    std::printf("     the door goes %.1f m\n", open);
    check(open > 5, "open for the ship that comes out");
    for (int i = 0; i < 6000 && space.comes_from(thing); ++i) space.step({});
    for (int i = 0; i < 600; ++i) {
        fl::Controls full;
        full.throttle = 1;
        space.step(full);
        parts.update(space);
    }
    check(door_way() == 0, "closed behind it");
    space.select(thing);
    space.order(fl::Order::Dock);
    float widest = 0;
    for (int i = 0; i < 12000 && space.current_order() == fl::Order::Dock; ++i) {
        space.step({});
        parts.update(space);
        widest = std::max(widest, door_way());
    }
    check(widest > open * 0.99f, "wide open before the ship is in: " + std::to_string(widest));

    // Its picture, from in front of the dock.
    const fl::Body& station = sector.scenery.bodies[body];
    const fl::Thing& dock = sector.things[static_cast<size_t>(thing)];
    const fl::Mat4 inside = fl::inverse_rigid(station.world);
    const fl::Vec3 mount = fl::transform_point(inside, dock.mount);
    const fl::Vec3 out = fl::transform_direction(inside, dock.outward);
    const fl::Vec3 eye = mount + out * 220 + fl::Vec3{0, 40, 0};
    fl::ModelPose wide;
    wide.motions.push_back({&model.motions.at(opens), model.motions.at(opens).length});
    const fl::Image before = keep(look(station, {}, eye, mount), "door-closed");
    check(changed(before, keep(look(station, wide, eye, mount), "door-open")) > 0.01, "the open door is seen");
}

// The ring and the tower of a small station and the quarters of a platform turn for ever, as their loadout says.
RE_TEST_DATA(data_rings_and_towers_of_stations_turn) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Space space = space_in(install, "Br02");
    for (const char* name : {"Br02_03", "Br02_mplatform_1"}) {
        const size_t body = body_of(space.sector(), name);
        const fl::Body& station = space.sector().scenery.bodies[body];
        check(!station.lasting.empty(), std::string(name) + " has something that turns");
        fl::MovingParts parts;
        parts.update(space);
        const fl::ModelPose first = parts.pose(space.sector(), body);
        for (int i = 0; i < 1200; ++i) space.step({});
        parts.update(space);
        const fl::ModelPose later = parts.pose(space.sector(), body);
        check(first.motions.size() == station.lasting.size(), "all of it");
        check(travel(station.asset->model, first, later) > 0.5f, std::string(name) + " turns");
        fl::Vec3 middle;
        float radius = 0;
        fl::model_bounds(station.asset->model, middle, radius);
        const fl::Vec3 eye = middle + fl::normalize({0.6f, 0.25f, 0.9f}) * (radius * 1.9f);
        const std::string file = std::string("turns-") + name;
        const fl::Image before = keep(look(station, first, eye, middle), file + "-a");
        check(changed(before, keep(look(station, later, eye, middle), file + "-b")) > 0.001, "it is seen to turn");
    }
}

// A jump gate opens for the ship that jumps, and for the one that comes out.
RE_TEST_DATA(data_jump_gates_open) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Space space = space_in(install, "Li01");
    const fl::Sector& sector = space.sector();
    size_t body = sector.scenery.bodies.size();
    for (size_t i = 0; i < sector.scenery.bodies.size(); ++i)
        if (sector.scenery.bodies[i].gate) body = i;
    check(body < sector.scenery.bodies.size(), "New York has gates");
    const fl::Body& gate = sector.scenery.bodies[body];
    fl::MovingParts parts;
    parts.update(space);
    check(parts.pose(sector, body).rests(), "closed");
    space.undock(sector.find(gate.nickname));
    parts.update(space);
    const fl::ModelPose open = parts.pose(sector, body);
    const float way = travel(gate.asset->model, {}, open);
    // It stays open for five seconds behind the ship and closes at the speed it opened with.
    const int thing = sector.find(gate.nickname);
    const auto fly = [&](double seconds) {
        for (int i = 0; i < static_cast<int>(seconds / fl::kTick); ++i) {
            space.step({});
            parts.update(space);
        }
    };
    for (int i = 0; i < 200 && space.lets_through(thing); ++i) fly(0.1);
    check(!space.lets_through(thing) && parts.pose(sector, body).motions.back().at == open.motions.back().at,
          "still open behind the ship");
    fly(5 + open.motions.back().at + 0.5);
    check(parts.pose(sector, body).rests(), "closed after a while");
    check(way > 0.4f, "the arms are open for who comes out: " + std::to_string(way));
    const fl::Vec3 eye{0, 0, -900};
    const fl::Image before = keep(look(gate, {}, eye, {}), "gate-closed");
    fl::ModelPose half = open;
    half.motions.back().at *= 0.5;
    keep(look(gate, half, eye, {}), "gate-half");
    check(changed(before, keep(look(gate, open, eye, {}), "gate-open")) > 0.005, "the open gate is seen");
}

// The bay doors shiparch.ini names are in the models and move.
RE_TEST_DATA(data_bay_doors_of_the_ships_open) {
    const fl::Install install = fl::open_install(game_dir);
    size_t named = 0, moving = 0;
    for (const fl::DataFile& file : install.data_files) {
        if (file.key != "ships" || file.path.empty()) continue;
        for (const fl::IniSection& section : fl::parse_ini(fl::read_file(file.path))) {
            const std::string bay = fl::lower(fl::text_value(section, "bay_door_anim"));
            const std::string path = fl::resolve(install.data_dir, fl::text_value(section, "DA_archetype"));
            if (!fl::same_name(section.name, "Ship") || bay.empty() || path.empty()) continue;
            const fl::Model model = fl::load_model(fl::Utf::parse(fl::read_file(path)));
            ++named;
            const auto motion = model.motions.find(bay);
            if (motion == model.motions.end()) continue;
            fl::ModelPose open;
            open.motions.push_back({&motion->second, motion->second.length});
            moving += travel(model, {}, open) > 0.1f ? 1 : 0;
        }
    }
    std::printf("     %zu ships name a bay door, %zu of them move\n", named, moving);
    check(named > 30 && moving * 10 >= named * 8, "the bay doors move");
}

// The guns of a ship sit on their hardpoints, follow the aim no faster than they can and kick back with a shot.
RE_TEST_DATA(data_guns_turn_to_the_aim_and_kick) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Armory armory(install);
    const fl::ShipSpec spec = armory.spec("ge_fighter", "msn_playerloadout");
    check(!spec.guns.empty(), "the starting ship has guns");
    fl::GunView view(install);
    const auto draws = [&](const fl::Vec3* aim) {
        fl::Scene scene;
        view.add(scene, {1, spec, {}, aim});
        return scene.draws;
    };
    const auto moved = [](const std::vector<fl::Draw>& a, const std::vector<fl::Draw>& b) {
        float most = 0;
        for (size_t i = 0; i < a.size() && i < b.size(); ++i)
            for (const fl::Vec3 corner : {fl::Vec3{}, fl::Vec3{0, 0, -1}})
                most = std::max(most, fl::length(fl::transform_point(a[i].world, corner) -
                                                 fl::transform_point(b[i].world, corner)));
        return most;
    };
    const std::vector<fl::Draw> rest = draws(nullptr);
    check(rest.size() >= spec.guns.size(), "every gun is drawn: " + std::to_string(rest.size()) + " draws");
    for (const fl::Draw& draw : rest) check(fl::length(place(draw.world)) < spec.radius * 2, "on the ship");

    const fl::Vec3 aim{200, 60, -300};
    check(moved(rest, draws(&aim)) < 0.001f, "no turn without time");
    view.tick(0.1);
    const std::vector<fl::Draw> soon = draws(&aim);
    view.tick(5);
    const std::vector<fl::Draw> there = draws(&aim);
    check(moved(rest, soon) > 0.01f && moved(rest, there) > moved(rest, soon) * 1.5f, "it takes a moment");
    view.fired(1, spec.guns.front().weapon);
    view.tick(0.1);
    check(moved(there, draws(&aim)) > 0.01f, "a shot moves the barrel");
    view.tick(5);
    check(moved(there, draws(&aim)) < 0.001f, "and it comes back");

    // The ship with its guns turned.
    const fl::ShipArch arch = fl::find_ship(install, "ge_fighter");
    const fl::Utf utf = fl::Utf::parse(fl::read_file(arch.model));
    const fl::Model model = fl::load_model(utf);
    fl::MaterialLibrary materials;
    materials.add(utf);
    for (const std::string& path : arch.materials) materials.add(fl::Utf::parse(fl::read_file(path)));
    fl::Scene scene = fl::show_model(model, materials, 0, 16.0f / 9);
    keep(scene, "guns-without");
    view.add(scene, {1, spec, {}, &aim});
    keep(scene, "guns-with");
}

// [Room_Info] animation: fans, gears and dishes of the sets. No people here, so only the set can move.
RE_TEST_DATA(data_the_sets_of_the_rooms_move) {
    const fl::Install install = fl::open_install(game_dir);
    size_t moving = 0;
    for (const char* base : {"Li01_01_Base", "Li01_03_Base", "Rh01_01_Base", "Br01_01_Base"}) {
        for (const fl::Room& room : fl::load_base_rooms(install, base).rooms) {
            if (room.animation.empty()) continue;
            fl::RoomView view(install, room);
            const fl::Scene first = view.scene(16.0f / 9, 0, nullptr, fl::Culling::None);
            const fl::Scene later = view.scene(16.0f / 9, 1.5, nullptr, fl::Culling::None);
            check(first.draws.size() == later.draws.size(), "the same draws");
            const std::string name = std::string("room-") + base + "-" + room.nickname;
            const double share = changed(keep(first, name + "-a"), keep(later, name + "-b"));
            std::printf("     %s: %.2f %% of the picture\n", name.c_str(), share * 100);
            moving += share > 0 ? 1 : 0;
        }
    }
    check(moving >= 3, "sets that move: " + std::to_string(moving));
}
