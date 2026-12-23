#include "game/cast.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "core/files.h"
#include "core/text.h"
#include "data/script.h"
#include "game/scene_view.h"

namespace fl {
namespace {

constexpr float kChest = 1.3f;  // metres above the floor, where the light on a figure is measured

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

Cast::Cast(const Install& install, const Stage& stage, const std::vector<Person>& people) {
    std::set<std::string> wanted;
    for (const Person& person : people) {
        const auto marker = stage.markers.find(lower(person.marker));
        if (marker == stage.markers.end() || person.body.empty()) continue;
        try {
            Actor actor;
            actor.place = marker->second;
            actor.marker = marker->first;
            actor.puppet = std::make_unique<Puppet>(person);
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

void Cast::add(Scene& scene, double seconds, const SceneView* film) {
    for (size_t i = 0; i < actors_.size(); ++i) {
        const Actor& actor = actors_[i];
        if (film && film->takes(actor.marker)) continue;
        actor.puppet->pose(begun(actor, seconds), false);
        actor.puppet->draw(scene, actor.place, argb(shades_[i]));
    }
}

}  // namespace fl
