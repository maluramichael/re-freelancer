#include "game/cast.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "core/files.h"
#include "core/text.h"
#include "data/script.h"

namespace fl {
namespace {

constexpr float kChest = 1.3f;  // metres above the floor, where the light on a figure is measured

std::uint32_t argb(Vec3 colour) {
    const auto channel = [](float value) { return static_cast<std::uint32_t>(std::clamp(value, 0.0f, 1.0f) * 255); };
    return 0xFF000000u | channel(colour.x) << 16 | channel(colour.y) << 8 | channel(colour.z);
}

// When which motion begins: the START_MOTION events of the script.
std::vector<std::pair<double, std::string>> read_cues(const std::string& path, double& length) {
    std::vector<std::pair<double, std::string>> cues;
    const ScriptValue script = parse_script(read_file(path));
    const ScriptValue* duration = script.find("duration");
    length = duration ? duration->number : 0;
    const ScriptValue* events = script.find("events");
    if (!events) return cues;
    for (const ScriptValue& event : events->items) {
        if (event.items.size() < 4) continue;
        const ScriptValue* animation = event.items[3].find("animation");
        if (animation) cues.emplace_back(event.items[0].number, lower(animation->text));
    }
    std::sort(cues.begin(), cues.end());
    return cues;
}

}  // namespace

void Cast::add_part(Actor& actor, const std::string& path, const char* joint) {
    if (path.empty()) return;
    auto part = std::make_unique<Part>();
    const Utf utf = Utf::parse(read_file(path));
    part->figure = load_figure(utf);
    part->materials.add(utf);
    part->joint = joint;
    actor.parts.push_back(std::move(part));
}

Cast::Cast(const Install& install, const Stage& stage, const std::vector<Person>& people) {
    std::set<std::string> wanted;
    for (const Person& person : people) {
        const auto marker = stage.markers.find(lower(person.marker));
        if (marker == stage.markers.end() || person.body.empty()) continue;
        try {
            Actor actor;
            actor.place = marker->second;
            add_part(actor, person.body, "");
            add_part(actor, person.head, "hp_neck");
            add_part(actor, person.left, "hp_left b");
            add_part(actor, person.right, "hp_right b");
            actor.cues = read_cues(person.script, actor.length);
            for (const auto& cue : actor.cues) wanted.insert(cue.second);
            actors_.push_back(std::move(actor));
        } catch (const std::exception& error) {
            std::printf("figure %s: %s\n", person.body.c_str(), error.what());
        }
    }
    if (actors_.empty()) return;
    for (const std::string& path : motion_files(install)) add_motions(Utf::parse(read_file(path)), wanted, motions_);
    for (const Actor& actor : actors_) light(stage, actor);
}

// One shade for the whole figure: the light in front of its chest.
void Cast::light(const Stage& stage, const Actor& actor) {
    const Vec3 point = transform_point(actor.place, {0, kChest, 0});
    const Vec3 towards = normalize(transform_point(stage.camera.world, {}) - point);
    shades_.push_back(light_at(stage, point, towards));
}

std::vector<Layer> Cast::begun(const Actor& actor, double seconds) const {
    const double time = actor.length > 0 ? std::fmod(seconds, actor.length) : 0;
    // ponytail: every motion that has begun, without blending one into the next.
    std::vector<Layer> layers;
    for (const auto& cue : actor.cues) {
        const auto found = motions_.find(cue.second);
        if (cue.first <= time && found != motions_.end()) layers.push_back({&found->second, time - cue.first});
    }
    return layers;
}

void Cast::draw_part(Scene& scene, Part& part, const Mat4& place, std::uint32_t shade) {
    for (Vertex& vertex : part.posed) vertex.color = shade;
    for (const FigureGroup& group : part.figure.groups) {
        if (group.indices.empty()) continue;
        Draw draw;
        draw.vertices = part.posed.data();
        draw.vertex_count = part.posed.size();
        draw.indices = group.indices.data();
        draw.index_count = group.indices.size();
        draw.world = place;
        draw.two_sided = true;
        draw.prelit = true;
        if (const Material* material = part.materials.material(group.material)) {
            draw.texture = part.materials.texture(material->texture);
            draw.color = material->color;
        }
        scene.draws.push_back(draw);
    }
}

void Cast::add(Scene& scene, double seconds) {
    for (size_t i = 0; i < actors_.size(); ++i) {
        Actor& actor = actors_[i];
        const std::vector<Layer> layers = begun(actor, seconds);
        std::vector<Mat4> body;
        for (const auto& part : actor.parts) {
            Mat4 place = actor.place;
            const std::vector<Mat4> bones = pose(part->figure, layers);
            if (part->joint.empty()) {
                body = bones;
            } else {
                Mat4 there, here;
                if (!hardpoint_at(actor.parts.front()->figure, body, part->joint, there) ||
                    !hardpoint_at(part->figure, bones, part->joint, here))
                    continue;
                place = actor.place * there * inverse_rigid(here);
            }
            skin(part->figure, bones, part->posed);
            draw_part(scene, *part, place, argb(shades_[i]));
        }
    }
}

}  // namespace fl
