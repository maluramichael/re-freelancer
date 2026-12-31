// The scripts a mission runs beside the player in a room of a base (Act_AddAmbient, until Act_RemoveAmbient): the
// ship on its cushion and the goods at Manhattan's equipment dealer, the music and noises of a place. They run while
// the player stands there, under the scenes of the room too; the mission goes on meanwhile.
#include <algorithm>
#include <cstdio>

#include "core/files.h"
#include "core/text.h"
#include "game/story.h"
#include "game/voyage.h"

namespace fl {
namespace {

bool same_script(const std::string& a, const std::string& b) {
    return same_name(plain_path(a), plain_path(b));
}

// How long until everything in it is over: the events run longer than the "duration" of some scripts.
double whole_length(const SceneScript& script) {
    double end = script.length;
    for (const SceneEvent& event : script.events) end = std::max(end, event.time + event.duration);
    return end;
}

}  // namespace

void Story::add_ambient(const std::string& file, const std::string& room, const std::string& base) {
    remove_ambient(file);
    Ambient ambient;
    ambient.file = file;
    ambient.room = room;
    ambient.base = base;
    ambient_.push_back(std::move(ambient));
}

void Story::remove_ambient(const std::string& file) {
    for (size_t i = ambient_.size(); i-- > 0;) {
        if (!same_script(ambient_[i].file, file)) continue;
        stop(ambient_[i]);
        ambient_.erase(ambient_.begin() + static_cast<std::ptrdiff_t>(i));
    }
}

bool Story::here(const Ambient& ambient) const {
    Visit* visit = voyage_.visit();
    return visit && same_name(ambient.base, voyage_.docked()) && same_name(ambient.room, visit->room());
}

void Story::stop(Ambient& ambient) {
    if (!ambient.view) return;
    ambient.sound.reset();
    ambient.view.reset();
    voyage_.pictures_changed();
}

void Story::start(Ambient& ambient) {
    try {
        const std::string path = resolve(install_.data_dir, plain_path(ambient.file));
        ambient.view =
            std::make_unique<SceneView>(install_, voyage_.visit()->stage(), path,
                                        SceneRole{{}, true, nullptr, false, nullptr, voyage_.visit()->assets()});
        ambient.length = whole_length(ambient.view->run().script());
        voyage_.pictures_changed();
        if (mixer_) ambient.sound = std::make_unique<SceneSound>(install_, ambient.view->run(), *mixer_);
    } catch (const std::exception& error) {  // a room without it is still a room
        std::printf("ambient scene %s: %s\n", ambient.file.c_str(), error.what());
        ambient.broken = true;
    }
}

// Once a tick. One that is over begins again: the mission says when it ends (what the original does after the last
// event of a script is not read, assumed). Leaving the room drops it, the next visit begins it anew.
void Story::step_ambient() {
    for (Ambient& ambient : ambient_) {
        const bool stands_there = here(ambient);
        if (!stands_there || (ambient.view && ambient.view->run().time() >= ambient.length)) stop(ambient);
        if (!stands_there || ambient.broken) continue;
        if (!ambient.view) start(ambient);
        if (!ambient.view) continue;
        ambient.view->step();
        if (ambient.sound) ambient.sound->update(ambient.view->run(), volume_, music_volume_);
    }
}

void Story::draw_ambient(Scene& scene) {
    for (const Ambient& ambient : ambient_)
        if (ambient.view && here(ambient)) ambient.view->add(scene);
}

bool Story::ambient_here() const {
    return std::any_of(ambient_.begin(), ambient_.end(), [this](const Ambient& ambient) { return here(ambient); });
}

const SceneView* Story::ambient(const std::string& file) const {
    for (const Ambient& ambient : ambient_)
        if (same_script(ambient.file, file)) return ambient.view.get();
    return nullptr;
}

}  // namespace fl
