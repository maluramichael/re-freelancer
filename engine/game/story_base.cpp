// The mission on a base and at the keys: room scripts, offers, dialog windows, people to talk to, choosing a ship.
#include <algorithm>
#include <cstdio>
#include <set>

#include "core/files.h"
#include "core/text.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/vk.h"

namespace fl {
namespace {

// The two buttons of a window, in shares of the picture.
constexpr float kButtonTop = 0.70f, kButtonHigh = 0.065f, kAccept = 0.33f, kReject = 0.53f, kButtonWide = 0.14f;

bool on_button(Point share, float left) {
    return share.x >= left && share.x < left + kButtonWide && share.y >= kButtonTop &&
           share.y < kButtonTop + kButtonHigh;
}

// The script of `part` in a scene file of a room ("" if it has none), and the spots it names into `taken`.
std::string script_of(const std::string& file, const std::string& part, std::set<std::string>& taken) {
    std::string script;
    for (const IniSection& section : parse_ini(read_file(file))) {
        for (const IniEntry& entry : section.entries) {
            if (entry.values.empty()) continue;
            const bool named = same_name(entry.name, part) || (part == "reject" && same_name(entry.name, "decline"));
            if (named && script.empty()) script = entry.values[0].text;
            if (same_name(entry.name, "spot")) taken.insert(lower(entry.values[0].text));
        }
    }
    return script;
}

}  // namespace

std::string plain_path(const std::string& path) {
    std::string out;
    for (const char c : path) {
        const char next = c == '\\' ? '/' : c;
        if (next != '/' || out.empty() || out.back() != '/') out += next;
    }
    return out;
}

// [CharacterEncounter] of a room script: where it plays, whether by itself and whether it is an offer.
void Story::add_scene(const std::string& file) {
    remove_scene(file);
    const std::string path = resolve(install_.data_dir, plain_path(file));
    if (path.empty()) return;
    for (const IniSection& section : parse_ini(read_file(path))) {
        if (same_name(section.name, "Char") && !scenes_.empty() && same_name(scenes_.back().file, file))
            scenes_.back().people.push_back(text_value(section, "npc"));
        if (!same_name(section.name, "CharacterEncounter")) continue;
        const IniEntry* location = find_entry(section, "Location");
        if (!location || location->values.size() < 2) continue;
        RoomScene scene;
        scene.file = file;
        scene.base = location->values[0].text;
        scene.room = location->values[1].text;
        scene.relocate = text_value(section, "relocate_player");
        const IniEntry* relocate = find_entry(section, "relocate_player");
        if (relocate && relocate->values.size() > 1) scene.relocate_base = relocate->values[1].text;
        scene.start = text_value(section, "start_room");
        scene.offer = find_entry(section, "offer") != nullptr;
        scene.autoplay = find_entry(section, "autoplay") != nullptr;
        scenes_.push_back(scene);
    }
}

void Story::remove_scene(const std::string& file) {
    for (size_t i = scenes_.size(); i-- > 0;) {
        if (!same_name(plain_path(scenes_[i].file), plain_path(file))) continue;
        played_.erase(scenes_[i].file);
        scenes_.erase(scenes_.begin() + i);
        if (film_ && i == filmed_) end_film();  // its film goes with it
        if (i < filmed_) --filmed_;
    }
    offering_ = -1;
}

bool Story::repeatable(const std::string& file) const {
    for (const MissionTrigger& trigger : runner_.mission().triggers)
        for (const MissionCall& action : trigger.actions)
            if (same_name(action.name, "AddRTC") && action.args.size() > 1 &&
                same_name(action.args[1].text, "repeatable") &&
                same_name(plain_path(action.args[0].text), plain_path(file)))
                return true;
    return false;
}

// The original never marks a repeatable script as done (content.dll 0x06eba350): it stays until Act_RemoveRTC, so a
// declined offer can be asked again. One that plays by itself waits for the next visit of its room (assumed).
void Story::retire(size_t at) {
    if (repeatable(scenes_[at].file))
        played_.insert(scenes_[at].file);
    else
        scenes_.erase(scenes_.begin() + static_cast<std::ptrdiff_t>(at));
}

// A script that plays by itself begins once the player stands in its room. Where nobody watches (Voyage::show_films)
// the films are passed over.
void Story::play_scenes() {
    for (size_t i = 0; i < scenes_.size(); ++i) {
        const RoomScene& scene = scenes_[i];
        if (played_.count(scene.file) || (refused_ && scene.offer)) continue;
        if (scene.autoplay && !scene.offer && !scene.start.empty() && voyage_.visit() &&
            same_name(scene.base, docked_) && !same_name(scene.room, room_) &&
            // a counter in another room is no room of its own to wait for
            (!voyage_.visit()->go(scene.room) || !same_name(voyage_.visit()->room(), scene.room))) {
            finish_scene(i);
            post(MissionEvent::Type::RoomExit, scene.room, scene.base);
            return;
        }
        if (!scene.autoplay || !same_name(scene.base, docked_) || !same_name(scene.room, room_)) continue;
        if (scene.offer)
            make_offer(i);
        else if (!voyage_.shows_films() || !start_film(i, "action"))
            finish_scene(i);
        return;  // one a tick
    }
}

// A room script names "decline" or "reject" for the same.
bool Story::start_film(size_t at, const std::string& part) {
    if (!voyage_.shows_films() || !voyage_.visit()) return false;
    end_film();
    std::string script;
    std::set<std::string> taken;  // [Reserve] spot and [Char] spot: the scene needs them for itself
    try {
        script = script_of(resolve(install_.data_dir, plain_path(scenes_[at].file)), part, taken);
        const std::string path = resolve(install_.data_dir, plain_path(script));
        if (script.empty() || path.empty()) return false;
        film_ = std::make_unique<SceneView>(
            install_, voyage_.visit()->stage(), SceneSource{path, landing_load_.scene(path)},
            SceneRole{std::move(taken), false, voyage_.visit()->ship(), false, nullptr, voyage_.visit()->assets()});
    } catch (const std::exception& error) {
        std::printf("scene %s: %s\n", script.c_str(), error.what());
        return false;
    }
    filmed_ = at;
    part_ = part;
    if (mixer_) {
        try {
            film_sound_ = std::make_unique<SceneSound>(install_, film_->run(), *mixer_);
        } catch (const std::exception& error) {  // a silent scene is still a scene
            std::printf("scene %s without sound: %s\n", script.c_str(), error.what());
        }
    }
    voyage_.pictures_changed();
    return true;
}

void Story::end_film() {
    if (!film_) return;
    film_sound_.reset();
    film_.reset();
    voyage_.pictures_changed();
}

bool Story::skip_film() {
    if (!film_ || offering_ >= 0) return false;
    if (film_->run().time() >= kNoSkip) film_over();
    return true;
}

// An offer: its scene (offer), the window over the scene of the waiting (decision), then what the answer says (accept,
// decline). The order is that of the keys of the room script; content.dll 0x06ea9640 hands all of them to the person
// (docs/original.md).
void Story::make_offer(size_t at) {
    if (!start_film(at, "offer")) open_window(at);
}

void Story::open_window(size_t at) {
    offering_ = static_cast<int>(at);
    start_film(at, "decision");
}

// ponytail: the decision script starts again when it is over, loaded anew each time (they run 10 to 120 s)
void Story::film_over() {
    if (part_ == "action")
        finish_scene(filmed_);
    else if (part_ == "offer") {
        end_film();
        open_window(filmed_);
    } else if (part_ == "decision") {
        start_film(filmed_, "decision");
    } else
        conclude(filmed_, accepted_);
}

bool Story::window_waits() const {
    return film_ && film_->run().time() < kNoSkip;
}

// A script that plays by itself ends with the player in the room (and on the base) it names (ponytail: also for a room
// the player cannot walk into, a place of the films: then the scene plays at once and the room is left in the same
// tick; that "relocate_player" is meant like this for all scripts, not only those with a room to start in, is assumed).
void Story::finish_scene(size_t at) {
    end_film();
    const RoomScene scene = scenes_[at];
    retire(at);
    post(MissionEvent::Type::SceneDone, scene.file);
    if (!scene.relocate.empty()) relocate_player(scene);
}

// The scene ends in another room, or on another base (the film cuts to it).
void Story::relocate_player(const RoomScene& scene) {
    if (!voyage_.visit()) return;
    if (!scene.relocate_base.empty() && !same_name(scene.relocate_base, voyage_.docked()))
        voyage_.land(scene.relocate_base);
    voyage_.enter_room(scene.relocate);
    watch_place();  // at once: a film's tick ends before it looks, and the player may walk on before the next one
}

void Story::answer(bool accept) {
    const auto at = static_cast<size_t>(offering_);
    offering_ = -1;
    end_film();
    accepted_ = accept;
    if (!start_film(at, accept ? "accept" : "reject")) conclude(at, accept);
}

void Story::conclude(size_t at, bool accept) {
    end_film();
    const RoomScene scene = scenes_[at];
    retire(at);
    refused_ = !accept;
    post(MissionEvent::Type::OfferAnswered, accept ? "accept" : "reject");
    post(MissionEvent::Type::SceneDone, scene.file);
    Visit* visit = voyage_.visit();
    if (accept && visit && !scene.relocate.empty()) relocate_player(scene);
}

void Story::open_popup(int title, int body) {
    StoryPopup popup{texts_.name(title), texts_.card(body)};
    if (popup.title.empty()) popup.title = texts_.card(title);
    if (popup.body.empty()) popup.body = texts_.name(body);
    popups_.push_back(popup);
}

void Story::close_popup() {
    popups_.pop_front();
    post(MissionEvent::Type::PopupClosed);
}

// Who the waiting triggers want the player to talk to here: "character, room, base".
std::vector<std::string> Story::characters() const {
    std::vector<std::string> out;
    for (const MissionTrigger* trigger : runner_.waiting()) {
        for (const MissionCall& condition : trigger->conditions) {
            if (!same_name(condition.name, "CharSelect") || condition.args.size() < 3) continue;
            if (!same_name(condition.args[1].text, room_) || !same_name(condition.args[2].text, docked_)) continue;
            const std::string& who = condition.args[0].text;
            if (std::none_of(out.begin(), out.end(), [&](const std::string& s) { return same_name(s, who); }))
                out.push_back(who);
        }
    }
    for (const RoomScene& scene : scenes_)
        if (!scene.autoplay && same_name(scene.base, docked_) && same_name(scene.room, room_))
            for (const std::string& who : scene.people)
                if (std::none_of(out.begin(), out.end(), [&](const std::string& s) { return same_name(s, who); }))
                    out.push_back(who);
    return out;
}

int Story::scene_of(const std::string& person) const {
    for (size_t i = 0; i < scenes_.size(); ++i) {
        const RoomScene& scene = scenes_[i];
        if (scene.autoplay || !same_name(scene.base, docked_) || !same_name(scene.room, room_)) continue;
        if (std::any_of(scene.people.begin(), scene.people.end(),
                        [&](const std::string& s) { return same_name(s, person); }))
            return static_cast<int>(i);
    }
    return -1;
}

bool Story::waited_for(const std::string& person) const {
    for (const MissionTrigger* trigger : runner_.waiting())
        for (const MissionCall& condition : trigger->conditions)
            if (same_name(condition.name, "CharSelect") && condition.args.size() >= 3 &&
                same_name(condition.args[0].text, person) && same_name(condition.args[1].text, room_) &&
                same_name(condition.args[2].text, docked_))
                return true;
    return false;
}

// A room script without autoplay waits for the player to talk to one of its people: an offer at once, another scene
// only if the mission itself does not wait for that talk (assumed order).
void Story::choose(const std::string& person) {
    const int at = scene_of(person);
    if (at >= 0 && scenes_[static_cast<size_t>(at)].offer) return make_offer(static_cast<size_t>(at));
    if (at >= 0 && !waited_for(person)) {
        if (!start_film(static_cast<size_t>(at), "action")) finish_scene(static_cast<size_t>(at));
        return;
    }
    post(MissionEvent::Type::CharacterSelected, person, room_, docked_);
}

// The next ship by name after the chosen one.
void Story::pick_next() {
    const std::vector<std::string> names = fleet_.names();
    if (names.empty()) return;
    const auto at = std::find(names.begin(), names.end(), picked_);
    picked_ = at == names.end() || at + 1 == names.end() ? names.front() : *(at + 1);
}

bool Story::press(int code) {
    if (offering_ >= 0) {
        if (window_waits()) return true;
        if (code == re::kVkReturn) answer(true);
        if (code == re::kVkBack || code == re::kVkEscape) answer(false);
        return true;
    }
    if (!popups_.empty()) {
        if (code == re::kVkReturn || code == re::kVkEscape) close_popup();
        return true;
    }
    if (!voyage_.docked().empty()) return false;
    if (code == 'Y') pick_next();
    if (code == re::kVkF4) form_up();
    return code == 'Y' || code == re::kVkF4;
}

bool Story::click(Point share) {
    if (offering_ >= 0) {
        if (window_waits()) return true;
        if (on_button(share, kAccept))
            answer(true);
        else if (on_button(share, kReject))
            answer(false);
        return true;
    }
    if (!popups_.empty()) {
        close_popup();
        return true;
    }
    if (!voyage_.docked().empty()) return false;
    for (const std::string& name : fleet_.names()) {
        float x = 0, y = 0;
        const Fighter* ship = fleet_.fighter(name);
        if (!ship || !voyage_.view().project(ship->ship.position, x, y)) continue;
        if (std::fabs(x - share.x) > 0.04f || std::fabs(y - share.y) > 0.04f) continue;
        picked_ = name;
        return true;
    }
    return false;
}

bool Story::cancel() {
    if (!paused()) return false;
    press(re::kVkEscape);
    return true;
}

}  // namespace fl
