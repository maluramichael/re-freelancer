// The voyage's part in the story: what follows a mission that has succeeded, the free flight until the player is worth
// enough for the next one, and how that stands on the screen. What is heard in the rooms, between and under the scenes.
#include <algorithm>

#include "core/text.h"
#include "game/outfit.h"
#include "game/voyage.h"

namespace fl {

void Voyage::note_outcome() {
    if (!story_ || story_->runner().outcome() != MissionOutcome::Succeeded) return;
    for (const std::string& done : player_.done)
        if (same_name(done, story_->name())) return;
    player_.done.push_back(story_->name());
    // The rank of the next mission, one less while the player has to earn it first (content.dll 0x06f47a30).
    const std::string next = next_mission(story_->name());
    player_.rank = std::max(player_.rank, rank_in_mission(next) - (worth_before(next) > 0 ? 1 : 0));
    pay(story_->runner().mission().reward);  // the original pays it on success, on top of what the triggers pay
    save();
}

void Voyage::follow_on() {
    if (!story_ || story_->runner().outcome() != MissionOutcome::Succeeded) return;
    const std::string next = next_mission(story_->name());
    const int asked = next.empty() ? 0 : worth_before(next);
    if (!next.empty() && asked == 0) {
        start_story(next);
        return;
    }
    leave_story();
    credits_due_ = next.empty();
    if (asked > 0) {
        player_.worth_due = worth() + asked;  // content.dll 0x06ea6280: from what the player is worth now
        to_go_ = asked;
        notify(word("Free flight: take jobs until the next mission", "Freier Flug: Jobs bis zur nächsten Mission"));
    }
    save();
}

void Voyage::start_story(const std::string& mission) {
    clear_population();
    auto story = std::make_unique<Story>(*this, install_, texts_, mission, mixer_);
    story->set_german(german_);
    story->set_volume(volume_, music_volume_);
    if (story_) story_->finish();
    story_ = std::move(story);
    player_.worth_due = 0;
    player_.rank = std::max(player_.rank, rank_in_mission(mission));
    save();
}

void Voyage::leave_story() {
    story_->finish();
    story_.reset();
}

int Voyage::worth() {
    return player_worth(player_, catalog());
}

// content.dll 0x06ea5f90: enough worth and no mission from a board, then the next one of the story begins.
void Voyage::go_on_with_story() {
    if (story_ || player_.done.empty()) return;
    const std::string next = next_mission(player_.done.back());
    if (next.empty()) {  // free play: content.dll 0x06f49440, the rank follows the worth, only upwards
        player_.rank = std::max(player_.rank, rank_for_worth(catalog(), worth()));
        return;
    }
    if (player_.worth_due <= 0) return;
    to_go_ = std::max(0, player_.worth_due - worth());
    if (to_go_ == 0 && !job_) start_story(next);
}

void Voyage::set_volume(float sound, float music) {
    volume_ = sound;
    music_volume_ = music;
    if (story_) story_->set_volume(sound, music);
}

void Voyage::hear_with(Mixer* mixer) {
    mixer_ = mixer;
    if (!mixer || room_sound_) return;
    try {
        room_sound_ = std::make_unique<RoomSound>(install_, *mixer);
        space_sound_ = std::make_unique<SpaceSound>(install_, *mixer);
    } catch (const std::exception& error) {
        std::printf("rooms and space without music: %s\n", error.what());
    }
}

void Voyage::park_ship() {
    if (!visit_) return;
    visit_->set_ship(own_ship(view_.ship(), effects_.flames(player_.ship, player_.equipment),
                              attachments_.of(view_.ship()->model, player_.equipment, LevelsBy::Model)));
    ++pictures_;
}

SceneView* Voyage::film() const {
    if (story_ && story_->film()) return story_->film();
    return visit_ && visit_->entrance() ? visit_->entrance()->film() : nullptr;
}

bool Voyage::skip_film() {
    if (story_ && story_->skip_film()) return true;
    if (story_ && story_->paused()) return false;  // time stands still behind its window, which needs the keys
    if (!visit_ || !visit_->entrance() || !visit_->entrance()->skip()) return false;
    if (!visit_->entrance()->film()) end_entrance();
    return true;
}

void Voyage::end_entrance() {
    ++pictures_;
    if (visit_->plays() == Visit::Play::Launch) undock();
}

// Once a tick. The original leaves it out where a scene of the story is about to begin, and for a player without a ship
// (freelancer.exe 0x0044a540). That is so in M01a, whose own script stands ship and goods there. Where nobody watches
// (show_films) the carts stand there at once, as in the original with its option to skip the transitions. A landing
// gives way to a scene of the story in the same way, but not to a script that runs beside the player.
void Voyage::tick_entrance() {
    if (!visit_) return;
    const bool taken =
        story_ && (story_->film() || (visit_->plays() == Visit::Play::Entrance && story_->ambient_here()));
    if (visit_->entrance_waits()) {
        if (taken) return visit_->pass_entrance();
        visit_->start_entrance(films_ ? mixer_ : nullptr);
        ++pictures_;
    }
    RoomEntrance* entrance = visit_->entrance();
    if (!entrance || !entrance->film()) return;
    if (taken || !films_)
        visit_->pass_entrance();
    else
        entrance->step(volume_, music_volume_);
    if (!entrance->film()) end_entrance();
}

Scene Voyage::show_room(Visit& visit, float aspect, Culling culling) {
    Scene scene = visit.scene(aspect, room_time_, film(), culling);
    if (story_) story_->draw_ambient(scene);
    visit.add_effects(scene);
    return scene;
}

void Voyage::sound_surroundings(double seconds) {
    if (room_sound_)
        room_sound_->update(visit_ ? visit_->room_data() : nullptr, story_ ? story_->room_levels() : nullptr, seconds,
                            {volume_, music_volume_});
    // A film brings its own music, also one that plays in space (assumption: the original is not read on this).
    if (!space_sound_) return;
    if (story_ && space_sound_->ended()) story_->end_music();
    const Situation now{skirmish_.take_clash(), passage_left_ > 0, space_.ship().position,
                        [this] { return skirmish_.hostile_on_scanner(space_); }};
    space_sound_->update(docked_.empty() && !film() ? space_.sector().system : std::string(),
                         story_ ? story_->music() : MissionMusic(), now, {seconds, music_volume_});
}

bool Voyage::looks_away() const {
    StageCamera camera;
    return films_ && story_ && story_->camera(camera);
}

}  // namespace fl
