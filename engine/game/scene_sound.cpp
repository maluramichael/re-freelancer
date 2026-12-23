#include "game/scene_sound.h"

#include <algorithm>

#include "core/text.h"

namespace fl {
namespace {

// How much of a sound right beside the listener the far ear loses (assumed).
constexpr float kFarEar = 0.75f;

}  // namespace

SceneSound::SceneSound(const Install& install, const SceneRun& run, const Room* room, Mixer& mixer)
    : mixer_(mixer), bank_(install) {
    // The room keeps sounding under the scene, which only makes it quieter or louder.
    std::map<std::string, std::string> background;
    if (room) background = {{"backgroundmusic", room->music}, {"backgroundambient", room->ambience}};
    for (const SceneEntity& entity : run.script().entities) {
        if (entity.kind != SceneEntityKind::Sound || entity.reference) continue;
        const auto own = background.find(lower(entity.template_name));
        if (own == background.end()) {
            bank_.clip(entity.template_name);
            continue;
        }
        if (!own->second.empty()) start({nullptr, &entity}, own->second);
        own->second.clear();  // one voice, however many entities name it
    }
}

SceneSound::~SceneSound() {
    for (const Voice& voice : voices_) mixer_.stop(voice.number);
}

// Silent until set_level.
void SceneSound::start(const SceneSounding& what, const std::string& nickname) {
    const bool loops = !what.event || what.event->loops;
    const double from = what.event ? number_in(&what.event->props, "start_time", 0) / 1000.0 : 0;
    voices_.push_back({what, nickname, mixer_.play(bank_.clip(nickname), 0, loops, from)});
}

void SceneSound::set_level(const Voice& voice, const SceneRun& run, float sound, float music) {
    const SceneEntity& entity = *voice.what.entity;
    const SceneLevel level = run.level(entity.name);
    const SoundDef* known = bank_.find(voice.nickname);
    const float volume = (known && known->music ? music : sound) * bank_.gain(voice.nickname) *
                         decibel(std::min(0.0f, level.attenuation));
    float left = volume, right = volume;
    if (entity.spatial) {
        const Vec3 to = transform_point(inverse_rigid(run.lens().world), transform_point(run.world(entity.name), {}));
        const float distance = length(to);
        const float gain = entity.near_by > 0 && distance > entity.near_by
                               ? entity.near_by / std::min(distance, std::max(entity.near_by, entity.far_off))
                               : 1.0f;
        const float side = distance > 0 ? to.x / distance : 0.0f;
        left *= gain * (1 - kFarEar * std::max(0.0f, side));
        right *= gain * (1 - kFarEar * std::max(0.0f, -side));
    } else {
        left *= decibel(-std::max(0.0f, level.pan));
        right *= decibel(std::min(0.0f, level.pan));
    }
    mixer_.set_sides(voice.number, left, right);
}

void SceneSound::update(const SceneRun& run, float sound, float music) {
    const std::vector<SceneSounding>& now = run.sounds();
    for (size_t i = voices_.size(); i-- > 0;) {
        const SceneEvent* event = voices_[i].what.event;
        if (!event || std::any_of(now.begin(), now.end(), [&](const SceneSounding& s) { return s.event == event; }))
            continue;
        mixer_.stop(voices_[i].number);
        voices_.erase(voices_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    for (const SceneSounding& what : now) {
        const std::string name = lower(what.entity->template_name);
        if (name == "backgroundmusic" || name == "backgroundambient") continue;
        if (std::none_of(voices_.begin(), voices_.end(), [&](const Voice& v) { return v.what.event == what.event; }))
            start(what, name);
    }
    for (const Voice& voice : voices_) set_level(voice, run, sound, music);
}

}  // namespace fl
