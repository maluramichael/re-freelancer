#include "game/scene_run.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/text.h"
#include "game/flight.h"

namespace fl {
namespace {

// The flags of the events as thorn.dll numbers them.
constexpr unsigned kPosition = 2, kOrientation = 4, kLookAt = 8, kEntityRelative = 0x20, kParentChild = 0x40,
                   kOrientationRelative = 0x80;
constexpr int kMotionLoops = 2;
constexpr float kDegrees = 3.14159265f / 180.0f;

unsigned flags_of(const ScriptValue& props) {
    static const std::pair<const char*, unsigned> names[] = {
        {"POSITION", kPosition},        {"ORIENTATION", kOrientation},
        {"LOOK_AT", kLookAt},           {"ENTITY_RELATIVE", kEntityRelative},
        {"PARENT_CHILD", kParentChild}, {"ORIENTATION_RELATIVE", kOrientationRelative}};
    const ScriptValue* value = props.find("flags");
    if (!value) return 0;
    if (value->text.empty()) return static_cast<unsigned>(value->number);
    unsigned flags = 0;
    const std::string text = "+" + value->text + "+";
    for (const auto& name : names)
        if (text.find("+" + std::string(name.first) + "+") != std::string::npos) flags |= name.second;
    return flags;
}

Vec3 place_of(const Mat4& m) {
    return {m.m[0][3], m.m[1][3], m.m[2][3]};
}

Mat4 turn_of(Mat4 m) {
    for (int i = 0; i < 3; ++i) m.m[i][3] = 0;
    return m;
}

void set_place(Mat4& m, Vec3 place) {
    m.m[0][3] = place.x;
    m.m[1][3] = place.y;
    m.m[2][3] = place.z;
}

void set_turn(Mat4& m, const Mat4& turn) {
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) m.m[i][j] = turn.m[i][j];
}

// "front" and "up" of a look: the name of an axis, or its number.
int axis_of(const ScriptValue* value, int fallback) {
    static const char* const names[] = {"X_AXIS", "Y_AXIS", "Z_AXIS", "NEG_X_AXIS", "NEG_Y_AXIS", "NEG_Z_AXIS"};
    if (!value) return fallback;
    for (int i = 0; i < 6; ++i)
        if (value->text.empty() ? value->number == i : same_name(value->text, names[i])) return i;
    return fallback;
}

// "axisrot": an angle in degrees and the name of an axis.
Mat4 axis_turn(const ScriptValue& value, float share) {
    if (value.items.size() < 2) return {};
    const std::string axis = lower(value.items[1].text);
    const float angle = static_cast<float>(value.items[0].number) * kDegrees * share * (axis[0] == 'n' ? -1.0f : 1.0f);
    if (axis.find("x_axis") != std::string::npos) return rotation_x(angle);
    if (axis.find("y_axis") != std::string::npos) return rotation_y(angle);
    return rotation_z(angle);
}

// The way from the second to the third of four points.
Vec3 between(const std::array<Vec3, 4>& p, float t) {
    const Vec3 a = p[0], b = p[1], c = p[2], d = p[3];
    return (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * (t * t) + (b * 3 - a - c * 3 + d) * (t * t * t)) * 0.5f;
}

// Catmull-Rom through the points, each stretch taking the same time (assumed).
Mat4 on_path(const std::vector<ScenePathPoint>& path, float share) {
    const int last = static_cast<int>(path.size()) - 1;
    if (last < 1) return last < 0 ? Mat4() : translation(path[0].place) * to_matrix(path[0].turn);
    const float along = std::clamp(share, 0.0f, 1.0f) * static_cast<float>(last);
    const int i = std::min(static_cast<int>(along), last - 1);
    const float t = along - static_cast<float>(i);
    const auto point = [&](int at) -> const ScenePathPoint& {
        return path[static_cast<size_t>(std::clamp(at, 0, last))];
    };
    return translation(between({point(i - 1).place, point(i).place, point(i + 1).place, point(i + 2).place}, t)) *
           to_matrix(slerp(point(i).turn, point(i + 1).turn, t));
}

}  // namespace

SceneRun::SceneRun(SceneScript script, const std::map<std::string, Motion>& motions, const Stage& set, Finder finder)
    : script_(std::move(script)),
      motions_(motions),
      finder_(std::move(finder)),
      lighting_{set.lights, set.ambient},
      set_camera_(set.camera) {
    for (const auto& marker : set.markers) {
        Thing thing;
        thing.camera.world = marker.second;
        index_[marker.first] = static_cast<int>(things_.size());
        things_.push_back(thing);
    }
    for (const SceneEntity& entity : script_.entities) {
        Thing thing;
        thing.entity = &entity;
        thing.camera = entity.camera;
        thing.floor = entity.floor;
        thing.level = entity.level;
        add_lamp(thing);
        thing.sparam = entity.sparam;
        index_[lower(entity.name)] = static_cast<int>(things_.size());
        things_.push_back(thing);
    }
    update();
}

// A light the script only refers to is the set's of that name; any other is added to them.
void SceneRun::add_lamp(Thing& thing) {
    const SceneEntity& entity = *thing.entity;
    // A scene's ambient takes the room's place, it does not add to it (measured against the original's bar of
    // Manhattan). Assumption: a black one leaves the room's.
    if (entity.kind == SceneEntityKind::Scene && length(entity.light.ambient) > 0)
        lighting_.ambient = entity.light.ambient;
    if (entity.kind != SceneEntityKind::Light) return;
    const auto named = std::find_if(lighting_.lights.begin(), lighting_.lights.end(),
                                    [&](const StageLight& light) { return same_name(light.name, entity.name); });
    if (entity.reference && named != lighting_.lights.end()) {
        thing.lamp = static_cast<int>(named - lighting_.lights.begin());
        return;
    }
    thing.lamp = static_cast<int>(lighting_.lights.size());
    thing.carries = true;
    lighting_.lights.push_back(entity.light);
}

void SceneRun::anchor(const Mat4& world) {
    for (Thing& thing : things_)
        if (thing.entity && thing.entity->anchor) thing.camera.world = world;
    // ponytail: three rounds settle a camera on a path tied to the object, whatever the order of the events
    for (int round = 0; round < 3; ++round)
        for (Running& run : running_) apply(run);
}

double SceneRun::time() const {
    return static_cast<double>(ticks_) / 60;
}

int SceneRun::index_of(const std::string& name) const {
    const auto found = index_.find(lower(name));
    return found == index_.end() ? -1 : found->second;
}

StageCamera SceneRun::lens() const {
    const SceneEntity* entity = camera();
    return entity ? things_[static_cast<size_t>(index_of(entity->name))].camera : set_camera_;
}

Mat4 SceneRun::world(const std::string& name) const {
    const int index = index_of(name);
    return index < 0 ? Mat4() : things_[static_cast<size_t>(index)].camera.world;
}

const std::vector<Layer>& SceneRun::layers(const std::string& name) const {
    static const std::vector<Layer> none;
    const int index = index_of(name);
    return index < 0 ? none : things_[static_cast<size_t>(index)].layers;
}

SceneLevel SceneRun::level(const std::string& name) const {
    const int index = index_of(name);
    return index < 0 ? SceneLevel() : things_[static_cast<size_t>(index)].level;
}

void SceneRun::step() {
    ++ticks_;
    update();
}

void SceneRun::update() {
    for (; next_ < script_.events.size() && script_.events[next_].time <= time(); ++next_) begin(script_.events[next_]);
    play_motions();
    for (Running& run : running_) apply(run);
    running_.erase(std::remove_if(running_.begin(), running_.end(),
                                  [&](const Running& run) { return time() >= run.event->time + run.event->duration; }),
                   running_.end());
    sounding_.erase(std::remove_if(sounding_.begin(), sounding_.end(),
                                   [&](const SceneSounding& sound) {
                                       return over() || time() >= sound.event->time + sound.event->duration;
                                   }),
                    sounding_.end());
    // The height of a person is that of the floor; what a marker says about it does not count.
    for (Thing& thing : things_)
        if (thing.entity && thing.entity->kind == SceneEntityKind::Person) thing.camera.world.m[1][3] = thing.floor;
    for (const Thing& thing : things_) {
        if (!thing.carries) continue;
        StageLight& light = lighting_.lights[static_cast<size_t>(thing.lamp)];
        light.turn = thing.camera.world;
        light.position = place_of(thing.camera.world);
    }
    // What has been let go of for good, or has been taken over fully by a later look of the same joint.
    for (size_t i = reaching_.size(); i-- > 0;) {
        const Reaching& old = reaching_[i];
        const bool gone = time() >= old.event->time + old.event->duration + old.blend;
        const bool covered = std::any_of(
            reaching_.begin() + static_cast<std::ptrdiff_t>(i) + 1, reaching_.end(), [&](const Reaching& later) {
                return later.who == old.who && later.aim.bone == old.aim.bone && share(later) >= 1;
            });
        if (gone || covered) reaching_.erase(reaching_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

// A look comes over "transition_duration" and goes as long again after its end (assumed).
float SceneRun::share(const Reaching& reaching) const {
    const double gone = time() - reaching.event->time, over = gone - reaching.event->duration;
    if (reaching.blend <= 0) return over < 0 ? 1.0f : 0.0f;
    const double in = std::min(1.0, gone / reaching.blend), out = over > 0 ? 1 - over / reaching.blend : 1;
    return static_cast<float>(std::max(0.0, std::min(in, out)));
}

void SceneRun::begin_reach(const SceneEvent& event, int who) {
    Reaching reaching;
    reaching.event = &event;
    reaching.who = who;
    reaching.whom = event.targets.size() > 1 ? index_of(event.targets[1]) : -1;
    if (reaching.whom < 0) return;
    if (!is_kind(event.props.find("target_type"), "ROOT", -1)) reaching.part = text_in(&event.props, "target_part");
    SceneAim& aim = reaching.aim;
    aim.bone = lower(text_in(&event.props, "end_effector"));
    // "count_to_root" counts the joints that turn, the end among them (freelancer.exe 0x0044fa60).
    aim.above = std::max(0, static_cast<int>(number_in(&event.props, "count_to_root", 1)) - 1);
    aim.front = axis_of(event.props.find("front"), 2);
    aim.up = axis_of(event.props.find("up"), 1);
    // A joint alone cannot come nearer to anything: it faces the target, whatever "move_to" says.
    aim.reach = number_in(&event.props, "move_to", 0) != 0 && aim.above > 0;
    aim.free = (static_cast<int>(number_in(&event.props, "event_flags", 0)) & 128) != 0;
    reaching.blend = number_in(&event.props, "transition_duration", 0);
    reaching_.push_back(std::move(reaching));
}

std::vector<SceneAim> SceneRun::aims(const std::string& name) const {
    std::vector<SceneAim> out;
    const int who = index_of(name);
    for (const Reaching& reaching : reaching_) {
        if (reaching.who != who) continue;
        const float now = share(reaching);
        if (now <= 0) continue;
        SceneAim aim = reaching.aim;
        aim.target = place_of(part_of(reaching.whom, reaching.part));
        aim.share = now;
        out.push_back(std::move(aim));
    }
    return out;
}

SceneShine SceneRun::shine(const std::string& name) const {
    const int index = index_of(name);
    if (index < 0) return {};
    const Thing& thing = things_[static_cast<size_t>(index)];
    return {time() < thing.glows_until, thing.sparam};
}

void SceneRun::begin(const SceneEvent& event) {
    const int who = event.targets.empty() ? -1 : index_of(event.targets[0]);
    if (who < 0) return;
    if (event.kind == SceneEventKind::Motion) begin_motion(event, who);
    if (event.kind == SceneEventKind::Sound) begin_sound(event, who);
    if (event.kind == SceneEventKind::Reach) begin_reach(event, who);
    if (event.kind == SceneEventKind::Effect)
        things_[static_cast<size_t>(who)].glows_until = event.time + event.duration;
    if (event.kind != SceneEventKind::Move && event.kind != SceneEventKind::Attach &&
        event.kind != SceneEventKind::Path && event.kind != SceneEventKind::Connect &&
        event.kind != SceneEventKind::Lens && event.kind != SceneEventKind::Floor &&
        event.kind != SceneEventKind::AudioChange && event.kind != SceneEventKind::LightChange &&
        event.kind != SceneEventKind::EffectChange)
        return;
    Running run;
    run.event = &event;
    run.who = who;
    run.whom = event.targets.size() > 1 ? index_of(event.targets[1]) : -1;
    // Tied to something that is not there: nothing happens.
    if (run.whom < 0 && (event.targets.size() > 1 || event.kind == SceneEventKind::Attach ||
                         event.kind == SceneEventKind::Path || event.kind == SceneEventKind::Connect))
        return;
    run.flags = flags_of(event.props);
    if (!is_kind(event.props.find("target_type"), "ROOT", -1)) run.part = text_in(&event.props, "target_part");
    if (event.kind == SceneEventKind::Connect) run.part = text_in(&event.props, "parent_hardpoint");
    const ScriptValue* curve = event.props.find("param_curve");
    if (const ScriptValue* points = curve ? curve->find("points") : nullptr) {
        for (const ScriptValue& point : points->items) {
            if (point.items.size() < 4) continue;
            const auto number = [&](size_t i) { return static_cast<float>(point.items[i].number); };
            run.curve.push_back({number(0), number(1), number(2), number(3)});
        }
    }
    run.period = number_in(&event.props, "pcurve_period", 0) / 1000.0;
    const Thing& thing = things_[static_cast<size_t>(who)];
    if (run.whom >= 0) run.relative = inverse_rigid(target(run)) * thing.camera.world;
    run.lens = thing.camera;
    take_lens(run.lens, event.props.find("cameraprops"));
    run.floor = number_in(&event.props, "floor_height", thing.floor);
    const ScriptValue* audio = event.props.find("audioprops");
    run.from = thing.level;
    run.to = {number_in(audio, "attenuation", run.from.attenuation), number_in(audio, "pan", run.from.pan)};
    if (thing.lamp >= 0) run.lit = lighting_.lights[static_cast<size_t>(thing.lamp)];
    run.sparam_from = thing.sparam;
    run.sparam_to = number_in(event.props.find("psysprops"), "sparam", thing.sparam);
    running_.push_back(std::move(run));
}

// An entity is one sound: started again, it begins anew.
void SceneRun::begin_sound(const SceneEvent& event, int who) {
    const SceneEntity* entity = things_[static_cast<size_t>(who)].entity;
    if (!entity || entity->kind != SceneEntityKind::Sound || entity->reference) return;
    sounding_.erase(std::remove_if(sounding_.begin(), sounding_.end(),
                                   [entity](const SceneSounding& sound) { return sound.entity == entity; }),
                    sounding_.end());
    sounding_.push_back({&event, entity});
}

void SceneRun::begin_motion(const SceneEvent& event, int who) {
    const auto found = motions_.find(lower(text_in(&event.props, "animation")));
    if (found == motions_.end()) return;
    Playing playing;
    playing.who = who;
    playing.motion = &found->second;
    playing.begin = event.time;
    playing.end = event.time + event.duration;
    playing.from = playing.root = number_in(&event.props, "start_time", 0);
    playing.scale = number_in(&event.props, "time_scale", 1);
    playing.blend = number_in(&event.props, "trans_time", 0);
    playing.weight = number_in(&event.props, "weight", 1);
    playing.loops = (static_cast<int>(number_in(&event.props, "event_flags", 0)) & kMotionLoops) != 0;
    // One that moves the same bones and has taken over fully ends the earlier ones for good.
    playing_.push_back(playing);
}

// Seconds into the motion, not yet wrapped. After its end the last pose stays (assumed).
double SceneRun::at(const Playing& playing) const {
    return playing.from + (std::min(time(), playing.end) - playing.begin) * playing.scale;
}

void SceneRun::play_motions() {
    const auto same_bones = [](const Motion& a, const Motion& b) {
        return a.bones.size() == b.bones.size() &&
               std::equal(a.bones.begin(), a.bones.end(), b.bones.begin(),
                          [](const auto& x, const auto& y) { return x.first == y.first; });
    };
    const auto share = [this](const Playing& p) {
        return p.weight * (p.blend > 0 ? static_cast<float>(std::min(1.0, (time() - p.begin) / p.blend)) : 1.0f);
    };
    for (size_t i = playing_.size(); i-- > 0;) {
        const bool covered = std::any_of(
            playing_.begin() + static_cast<std::ptrdiff_t>(i) + 1, playing_.end(), [&](const Playing& later) {
                return later.who == playing_[i].who && share(later) >= 1 &&
                       (later.motion == playing_[i].motion || same_bones(*later.motion, *playing_[i].motion));
            });
        if (covered) playing_.erase(playing_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    for (Thing& thing : things_) thing.layers.clear();
    std::map<int, Playing*> walking;  // of each person the latest motion that moves the root
    for (Playing& playing : playing_) {
        double seconds = at(playing);
        const double length = playing.motion->length;
        if (playing.loops && length > 0) seconds = std::fmod(seconds, length);
        things_[static_cast<size_t>(playing.who)].layers.push_back({playing.motion, seconds, share(playing)});
        if (playing.motion->bones.count("root")) walking[playing.who] = &playing;
    }
    for (const auto& entry : walking) walk(things_[static_cast<size_t>(entry.first)], *entry.second);
}

// The way and the turn the root made since the last step carry the person along for good.
void SceneRun::walk(Thing& thing, Playing& playing) {
    const Motion& motion = *playing.motion;
    const double now = at(playing);
    Mat4 way;
    while (playing.root < now) {
        double from = playing.root, to = now;
        if (playing.loops && motion.length > 0) {
            const double rounds = std::floor(from / motion.length + 1e-9);
            to = std::min(now, (rounds + 1) * motion.length);
            from = std::max(0.0, from - rounds * motion.length);
            playing.root = to;
            to -= rounds * motion.length;
        } else {
            playing.root = now;
        }
        Mat4 a, b;
        if (root_at(motion, from, a) && root_at(motion, to, b)) way = way * inverse_rigid(a) * b;
    }
    const Mat4 moved = thing.camera.world * way;
    thing.camera.world = moved;
    set_turn(thing.camera.world, to_matrix(to_quaternion(moved)));
}

Mat4 SceneRun::target(const Running& run) const {
    return run.whom < 0 ? Mat4() : part_of(run.whom, run.part);
}

Mat4 SceneRun::part_of(int index, const std::string& name) const {
    const Thing& whom = things_[static_cast<size_t>(index)];
    Mat4 part;
    if (!name.empty() && finder_ && whom.entity && finder_(whom.entity->name, name, part))
        return whom.camera.world * part;
    return whom.camera.world;
}

void SceneRun::apply(Running& run) {
    const double duration = run.event->duration, gone = time() - run.event->time;
    const bool done = gone >= duration;
    // A curve without a period runs once over the duration, one with a period starts over.
    double x = done || duration <= 0 ? 1.0 : gone / duration;
    if (run.period > 0) x = std::fmod(gone, run.period) / run.period;
    auto share = static_cast<float>(x);
    if (!run.curve.empty()) {
        const auto next = std::find_if(run.curve.begin(), run.curve.end(),
                                       [share](const CurvePoint& point) { return point.at > share; });
        if (next == run.curve.begin())
            share = next->value;
        else if (next == run.curve.end())
            share = run.curve.back().value;
        else {  // Hermite
            const CurvePoint &a = *(next - 1), &b = *next;
            const float width = b.at - a.at, t = (share - a.at) / width, t2 = t * t, t3 = t2 * t;
            share = (3 * t2 - 2 * t3) * b.value + (2 * t3 - 3 * t2 + 1) * a.value + (t3 - t2) * b.in * width +
                    (t3 - 2 * t2 + t) * a.out * width;
        }
    }
    // What is left of the way is shared out anew every step, so a target that moves is still reached.
    const float left = share >= 1 || run.before >= 1 ? 1.0f : (share - run.before) / (1 - run.before);
    Thing& thing = things_[static_cast<size_t>(run.who)];
    switch (run.event->kind) {
        case SceneEventKind::Move:
            move(run, share, left);
            break;
        case SceneEventKind::Attach:
            attach(run);
            break;
        case SceneEventKind::Path:
            follow_path(run, share);
            break;
        case SceneEventKind::Connect:
            connect(run);
            break;
        case SceneEventKind::Floor:
            thing.floor += (run.floor - thing.floor) * left;
            break;
        case SceneEventKind::AudioChange:  // from what it was at the start, whatever else happens to it
            if (run.to.attenuation != run.from.attenuation)
                thing.level.attenuation = run.from.attenuation + (run.to.attenuation - run.from.attenuation) * share;
            if (run.to.pan != run.from.pan) thing.level.pan = run.from.pan + (run.to.pan - run.from.pan) * share;
            break;
        case SceneEventKind::LightChange:
            change_light(run, share);
            break;
        case SceneEventKind::EffectChange:
            thing.sparam = run.sparam_from + (run.sparam_to - run.sparam_from) * share;
            break;
        case SceneEventKind::Lens:
            thing.camera.half_width_degrees += (run.lens.half_width_degrees - thing.camera.half_width_degrees) * left;
            thing.camera.near_plane += (run.lens.near_plane - thing.camera.near_plane) * left;
            thing.camera.far_plane += (run.lens.far_plane - thing.camera.far_plane) * left;
            break;
        default:
            break;
    }
    run.before = share;
}

// What the event names goes from what it was at the start to what the event says, or, with a second light, to what
// that one is now. Switching on or off happens when the way is done. thorn.dll 0x06f45890.
void SceneRun::change_light(const Running& run, float share) {
    const int lamp = things_[static_cast<size_t>(run.who)].lamp;
    const ScriptValue* named = run.event->props.find("lightprops");
    if (lamp < 0 || !named) return;
    StageLight to = run.lit;
    const int other = run.whom >= 0 ? things_[static_cast<size_t>(run.whom)].lamp : -1;
    if (other >= 0)
        to = lighting_.lights[static_cast<size_t>(other)];
    else
        take_light(to, named);
    StageLight& light = lighting_.lights[static_cast<size_t>(lamp)];
    const StageLight& from = run.lit;
    const auto mix = [share](auto a, auto b) { return a + (b - a) * share; };
    for (const ScriptValue& value : named->items) {
        const std::string key = lower(value.key);
        if (key == "diffuse") light.color = mix(from.color, to.color);
        if (key == "ambient") light.ambient = mix(from.ambient, to.ambient);
        if (key == "direction") light.direction = mix(from.direction, to.direction);
        if (key == "atten") light.attenuation = mix(from.attenuation, to.attenuation);
        if (key == "range") light.range = mix(from.range, to.range);
        if (key == "theta") light.theta = mix(from.theta, to.theta);
        if (key == "cutoff") light.phi = mix(from.phi, to.phi);
        if (key == "on" && share >= 1) light.on = to.on;
    }
}

void SceneRun::move(Running& run, float share, float left) {
    const ScriptValue* spatial = run.event->props.find("spatialprops");
    if (!spatial) return;
    Mat4& world = things_[static_cast<size_t>(run.who)].camera.world;
    // The place of a second entity counts, not the numbers beside it. The turns written there are no quaternions at
    // all but the beginning of a matrix, so without a second entity nothing is known about the turn.
    const Mat4 goal = run.whom >= 0 ? target(run) : placed(spatial);
    if (spatial->find("pos")) {
        const Vec3 from = place_of(world);
        set_place(world, from + (place_of(goal) - from) * left);
    }
    const bool turns = spatial->find("orient") || (run.whom >= 0 && spatial->find("q_orient"));
    if (turns) set_turn(world, to_matrix(slerp(to_quaternion(world), to_quaternion(goal), left)));
    if (const ScriptValue* turn = spatial->find("axisrot")) {
        const Vec3 place = place_of(world);
        world = turn_of(world) * axis_turn(*turn, share - run.before);
        set_place(world, place);
    }
}

void SceneRun::attach(const Running& run) {
    Mat4& world = things_[static_cast<size_t>(run.who)].camera.world;
    const Mat4 goal = target(run);
    if (run.flags & kParentChild) {
        world = goal * run.relative;
        return;
    }
    if (run.flags & kPosition) {
        const Vec3 offset = vector_in(&run.event->props, "offset", {});
        set_place(world, place_of(goal) + (run.flags & kEntityRelative ? transform_direction(goal, offset) : offset));
    }
    if (run.flags & kOrientation)
        set_turn(world, run.flags & kOrientationRelative ? turn_of(goal) * turn_of(run.relative) : goal);
    const Vec3 towards = place_of(goal) - place_of(world);
    if (run.flags & kLookAt && length(towards) > 0) set_turn(world, heading(towards));
}

void SceneRun::follow_path(const Running& run, float share) {
    const Thing& path = things_[static_cast<size_t>(run.whom)];
    if (!path.entity || path.entity->path.empty()) return;
    const float from = number_in(&run.event->props, "start_percent", 0),
                to = number_in(&run.event->props, "stop_percent", 1);
    const Mat4 place = path.camera.world * on_path(path.entity->path, from + (to - from) * share);
    Mat4& world = things_[static_cast<size_t>(run.who)].camera.world;
    if (run.flags & kPosition) set_place(world, place_of(place));
    if (run.flags & kOrientation) set_turn(world, place);
}

// Two hardpoints on one another: a bottle in a hand.
void SceneRun::connect(const Running& run) {
    Thing& thing = things_[static_cast<size_t>(run.who)];
    Mat4 own;
    const std::string name = text_in(&run.event->props, "hardpoint");
    if (thing.entity && finder_ && !name.empty()) finder_(thing.entity->name, name, own);
    thing.camera.world = target(run) * inverse_rigid(own);
}

}  // namespace fl
