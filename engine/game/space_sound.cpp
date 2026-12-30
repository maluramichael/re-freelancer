#include "game/space_sound.h"

#include "core/text.h"
#include "data/universe.h"

namespace fl {
namespace {

constexpr float kFade = 3;  // music_fade_time, freelancer.exe 0x006108d0

}  // namespace

bool MusicMood::step(const Situation& now, const MissionMusic& mission, double seconds) {
    const bool motif = !mission.motif.empty();
    if (mood_ == Mood::Battle && now.clash) {
        held_ = true;
        held_for_ = 0;
    }
    if (held_) held_for_ += seconds;
    if (held_ && held_for_ >= kHold) {
        held_ = false;
        since_look_ = kLook;
    }
    if (held_ && !motif) return false;
    held_ = false;
    since_look_ += seconds;
    if (since_look_ >= kLook) {
        danger_ = now.danger && now.danger();
        since_look_ = 0;
    }
    Mood next = now.jumping ? Mood::Silence : Mood::Space;
    if (danger_) next = Mood::Danger;
    if (now.clash) next = Mood::Battle;
    if (motif) next = Mood::Motif;
    if (next != mood_) {
        mood_ = next;
        held_ = true;
        held_for_ = 0;
    }
    return true;
}

std::string track_for(const SystemMusic& system, const MissionMusic& mission, const std::string& zone, Mood mood) {
    const auto first = [](const std::string& one, const std::string& other) { return one.empty() ? other : one; };
    switch (mood) {
        case Mood::Space:
            return first(mission.tracks.space, first(zone, system.space));
        case Mood::Danger:
            return first(mission.tracks.danger, system.danger);
        case Mood::Battle:
            return first(mission.tracks.battle, system.battle);
        case Mood::Motif:
            return mission.motif;
        case Mood::Silence:
            break;
    }
    return {};
}

void SpaceSound::enter(const std::string& system) {
    system_ = system;
    mood_ = MusicMood();
    if (system.empty()) {
        playing_.cut();
        track_.clear();
        return;
    }
    if (same_name(system, known_)) return;
    const std::vector<IniSection> file = read_system(install_, system);
    known_ = system;
    music_ = read_system_music(file);
    zones_ = read_music_zones(file);
    // Decoded now: a track takes about 100 ms, too long for the moment a fight begins.
    bank_.forget_clips();
    for (const std::string& track : {music_.space, music_.danger, music_.battle}) bank_.clip(track);
    for (const Zone& zone : zones_) bank_.clip(zone.music);
}

void SpaceSound::update(const std::string& system, const MissionMusic& mission, const Situation& now, Tick tick) {
    if (!same_name(system, system_)) enter(system);
    if (system.empty()) return;
    if (mood_.step(now, mission, tick.seconds)) {
        const std::string track = lower(track_for(music_, mission, zone_music(zones_, now.position), mood_.mood()));
        if (track != track_ || ended()) {
            playing_.play({bank_.clip(track), bank_.gain(track), !mission.once},
                          mission.fade < 0 ? kFade : mission.fade);
            track_ = track;
        }
    }
    playing_.step(tick.seconds, tick.volume);
}

}  // namespace fl
