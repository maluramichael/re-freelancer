#include "game/cast.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

#include "core/files.h"
#include "core/text.h"
#include "data/script.h"
#include "data/script_values.h"
#include "game/scene_view.h"

namespace fl {
namespace {

// When which motion begins: the START_MOTION events of the script.
std::vector<Cast::Cue> read_cues(const std::string& path, double& length) {
    std::vector<Cast::Cue> cues;
    const ScriptValue script = parse_script(read_file(path));
    const ScriptValue* duration = script.find("duration");
    length = duration ? duration->number : 0;
    const ScriptValue* events = script.find("events");
    if (!events) return cues;
    for (const ScriptValue& event : events->items) {
        if (event.items.size() < 4) continue;
        const ScriptValue* animation = event.items[3].find("animation");
        if (animation)
            cues.push_back(
                {event.items[0].number, lower(animation->text), number_in(&event.items[3], "trans_time", 0)});
    }
    std::stable_sort(cues.begin(), cues.end(), [](const Cast::Cue& a, const Cast::Cue& b) { return a.at < b.at; });
    return cues;
}

}  // namespace

Cast::Cast(const Install& install, const Stage& stage, const std::vector<Person>& people) {
    std::set<std::string> wanted;
    for (size_t index = 0; index < people.size(); ++index) {
        const Person& person = people[index];
        const auto marker = stage.markers.find(lower(person.marker));
        if (marker == stage.markers.end() || person.body.empty()) continue;
        try {
            Actor actor;
            actor.place = marker->second;
            actor.marker = marker->first;
            actor.person = index;
            actor.puppet = std::make_unique<Puppet>(person);
            actor.cues = read_cues(person.script, actor.length);
            for (const Cue& cue : actor.cues) wanted.insert(cue.motion);
            actors_.push_back(std::move(actor));
        } catch (const std::exception& error) {
            std::printf("figure %s: %s\n", person.body.c_str(), error.what());
        }
    }
    if (actors_.empty()) return;
    for (const std::string& path : motion_files(install)) add_motions(Utf::parse(read_file(path)), wanted, motions_);
}

std::vector<Layer> Cast::running(const std::vector<Cue>& cues, const std::map<std::string, Motion>& motions,
                                 double length, double seconds) {
    const double time = length > 0 ? std::fmod(seconds, length) : 0;
    std::vector<Layer> layers;
    const auto add = [&](const Cue& cue, double at) {
        const auto found = motions.find(cue.motion);
        if (found == motions.end()) return;
        const float share = cue.blend > 0 ? static_cast<float>(std::min(1.0, at / cue.blend)) : 1.0f;
        layers.push_back({&found->second, at, share});
    };
    // What ran in the round before is still there to blend out of.
    if (length > 0 && seconds >= length)
        for (const Cue& cue : cues) add(cue, time + length - cue.at);
    for (const Cue& cue : cues)
        if (cue.at <= time) add(cue, time - cue.at);
    return layers;
}

void Cast::add(Scene& scene, double seconds, const Lighting& lighting, const SceneView* film) {
    LitBy by;  // as the scripts of all guests and dealers have it
    by.ambient = false;
    for (Actor& actor : actors_) {
        actor.drawn = !(film && film->takes(actor.marker));
        if (!actor.drawn) continue;
        actor.puppet->pose(running(actor.cues, motions_, actor.length, seconds), false);
        actor.puppet->draw(scene, actor.place, lighting, by);
    }
}

bool Cast::bounds(size_t person, Vec3& low, Vec3& high) const {
    for (const Actor& actor : actors_) {
        if (actor.person != person || !actor.drawn) continue;
        low = actor.puppet->low();
        high = actor.puppet->high();
        return true;
    }
    return false;
}

}  // namespace fl
