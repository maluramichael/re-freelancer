// Every scene the story missions name, called the way a trigger calls it: a room script plays once to its end with its
// offer accepted and once skipped with the offer declined, a camera script in space once to its end and once skipped.
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "audio/mixer.h"
#include "campaign.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/room.h"
#include "data/scene_script.h"
#include "data/script.h"
#include "data/texts.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/scene.h"
#include "story_test.h"
#include "ui/painter.h"

namespace {

using fltest::called;
using re::test::check;

constexpr double kStep = 1.0 / 60;

using Named = std::vector<std::pair<std::string, std::string>>;  // mission, file

// "//missions\\m01a\\x" as some missions write it, the way the files of the installation are named.
std::string plain_path(const std::string& written) {
    std::string out;
    for (const char c : fl::lower(written)) {
        const char next = c == '\\' ? '/' : c;
        if (next != '/' || (!out.empty() && out.back() != '/')) out += next;
    }
    return out;
}

// The files the missions name in actions of that name, each once, with the mission that names it first.
Named named(const fl::Install& install, const std::string& action) {
    Named out;
    std::set<std::string> seen;
    const auto take = [&](const std::string& mission, const fl::MissionCall& call) {
        if (!fl::same_name(call.name, action) || call.args.empty()) return;
        const std::string file = plain_path(call.args[0].text);
        if (seen.insert(file).second) out.emplace_back(mission, file);
    };
    for (std::string mission = "M01a"; !mission.empty(); mission = fl::next_mission(mission))
        for (const fl::MissionTrigger& trigger : fl::load_mission(install, mission).triggers)
            for (const fl::MissionCall& call : trigger.actions) take(mission, call);
    return out;
}

// What a room script says about its scene.
struct RoomFile {
    std::string mission, file, base, room, person;
    bool offer = false, autoplay = false, refuses = false;
};

RoomFile read_room_file(const fl::Install& install, const std::string& file) {
    RoomFile out;
    out.file = file;
    for (const fl::IniSection& section : fl::parse_ini(fl::read_file(fl::resolve(install.data_dir, file)))) {
        if (fl::same_name(section.name, "Char") && out.person.empty()) out.person = fl::text_value(section, "npc");
        if (!fl::same_name(section.name, "CharacterEncounter")) continue;
        const fl::IniEntry* location = fl::find_entry(section, "Location");
        check(location && location->values.size() > 1, file + " names no room");
        out.base = location->values[0].text;
        out.room = location->values[1].text;
        out.offer = fl::find_entry(section, "offer") != nullptr;
        out.autoplay = fl::find_entry(section, "autoplay") != nullptr;
        out.refuses = fl::find_entry(section, "reject") || fl::find_entry(section, "decline");
    }
    return out;
}

// How much is drawn over the picture: the bars of a film, and the window of an offer on top of them.
size_t drawn(fl::Voyage& voyage) {
    fl::Scene scene = voyage.show(16.0f / 9);
    fl::TextCache texts([](const std::string&, int) { return fl::Image{1, 1, {0u}}; });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    return scene.overlay.size();
}

// Gets out of the way what the mission does by itself: its windows are accepted, its scenes skipped. False if there
// was nothing.
bool pass_by(fl::Voyage& voyage) {
    if (voyage.story()->paused())
        voyage.press(re::kVkReturn);
    else if (voyage.story()->film())
        voyage.press(' ');
    else
        return false;
    return true;
}

void settle(fl::Voyage& voyage) {
    for (int i = 0, quiet = 0; i < 60 * 600 && quiet < 30; ++i) {
        voyage.advance(kStep);
        quiet = pass_by(voyage) ? 0 : quiet + 1;
    }
}

// Calls the room script the way a mission does, in its room.
void call_room(fl::Voyage& voyage, const RoomFile& scene, const Named& others) {
    // First what the mission itself has in store for this room, else it could take the script away again (an accepted
    // offer removes its second one).
    voyage.land(scene.base);
    voyage.enter_room(scene.room);
    settle(voyage);
    voyage.land(scene.base);
    voyage.enter_room(scene.room);
    // A second offer only comes once the first is gone: only the script under test waits.
    for (const auto& [mission, file] : others) voyage.story()->act(called(fl::MissionActKind::RemoveScene, {file}));
    voyage.story()->act(called(fl::MissionActKind::AddScene, {scene.file}));
    if (scene.autoplay) return;
    voyage.advance(kStep * 2);
    voyage.story()->choose(scene.person);
}

// Watches the films of one room script and answers its offer. `skip`: every film is skipped after its first second and
// the offer declined.
class Watched {
public:
    Watched(fl::Voyage& voyage, const RoomFile& scene, bool skip) : voyage_(voyage), scene_(scene), skip_(skip) {}

    // Which of its parts were seen, "offer decision accept".
    std::string play() {
        // 20 minutes of game time: the longest room script with its offer and answer runs 7.
        for (int i = 0; i < 60 * 60 * 20 && idle_ < 120; ++i) {
            voyage_.advance(kStep);
            if (ours()) {
                if (!look()) return seen_;
            } else if (!seen_.empty() && !voyage_.story()->film()) {
                break;
            } else if (!pass_by(voyage_)) {
                ++idle_;
            }
        }
        ended();
        return seen_;
    }

private:
    bool ours() const {
        const fl::Story& story = *voyage_.story();
        const std::string name = scene_.file.substr(scene_.file.rfind('/') + 1);
        return story.film() && fl::lower(story.film_file()).find(name) != std::string::npos;
    }

    // The part that was on is over: did it last as long as it should?
    void ended() const {
        if (part_.empty() || part_ == "decision") return;
        const std::string what = scene_.file + " " + part_;
        if (skip_ && length_ > 2)  // a shorter one is over before a key counts
            check(at_ < length_ - 1, what + ": skipped, but it ran to its end");
        else if (!skip_)
            check(at_ > length_ - 0.1,
                  what + ": over after " + std::to_string(at_) + " s of " + std::to_string(length_));
    }

    // One tick of one of its films; false once the offer is answered and the mission makes it again.
    bool look() {
        const std::string part = voyage_.story()->film_part();
        if (part != part_) {
            ended();
            if (part_ == "accept" || part_ == "reject") return false;
            part_ = part;
            seen_ += (seen_.empty() ? "" : " ") + part;
        }
        const fl::SceneRun& run = voyage_.story()->film()->run();
        at_ = run.time() + kStep;
        length_ = run.script().length;
        idle_ = 0;
        press(run.time());
        return true;
    }

    void press(double time) {
        if (part_ == "offer" && !bars_) bars_ = drawn(voyage_);
        if (time <= 1) return;
        if (part_ == "decision") {
            check(drawn(voyage_) > bars_, scene_.file + ": no window over the decision");
            voyage_.press(skip_ ? re::kVkEscape : re::kVkReturn);
        } else if (skip_ && length_ > 2) {
            voyage_.press(' ');
        }
    }

    fl::Voyage& voyage_;
    const RoomFile& scene_;
    bool skip_;
    std::string seen_, part_;
    double at_ = 0, length_ = 0;
    int idle_ = 0;
    size_t bars_ = 0;
};

// A new game in that mission, the script called and watched: what went otherwise than the script says, "" if nothing.
std::string wrong_with(fl::Voyage& voyage, const RoomFile& scene, const Named& others, bool skip) {
    voyage.show_films(true);
    voyage.begin_mission(scene.mission, nullptr);
    call_room(voyage, scene, others);
    const std::string seen = Watched(voyage, scene, skip).play();
    std::string expected = scene.offer ? "offer decision" : "action";
    if (scene.offer && !skip) expected += " accept";
    if (scene.offer && skip && scene.refuses) expected += " reject";
    const std::string line = scene.file + (skip ? " (skipped): " : ": ") + seen;
    std::printf("%s\n", line.c_str());
    return seen == expected ? "" : "\n" + line;
}

// The mission that names the script in an Act_AddAmbient, and that line: script, room, base.
std::pair<std::string, fl::MissionAct> ambient_line(const fl::Install& install, const std::string& script) {
    for (std::string mission = "M01a"; !mission.empty(); mission = fl::next_mission(mission))
        for (const fl::MissionTrigger& trigger : fl::load_mission(install, mission).triggers)
            for (const fl::MissionCall& call : trigger.actions) {
                if (!fl::same_name(call.name, "AddAmbient") || call.args.size() < 3 ||
                    plain_path(call.args[0].text).find(script) == std::string::npos)
                    continue;
                fl::MissionAct act;
                act.kind = fl::MissionActKind::AddAmbient;
                act.args = call.args;
                return {mission, act};
            }
    check(false, "no mission adds " + script);
    return {};
}

void wait(fl::Voyage& voyage, double seconds) {
    for (int i = 0; i < static_cast<int>(seconds * 10); ++i) voyage.advance(0.1);
}

struct Heard {
    size_t draws = 0, voices = 0;
};

enum class Brings { Nothing, Things, Sounds };

// The script of an Act_AddAmbient runs in its room beside the player until Act_RemoveAmbient.
void check_ambient(const std::string& game_dir, const std::string& name, Brings brings) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const auto [mission, add] = ambient_line(install, name);
    const std::string file = add.args[0].text, room = add.args[1].text, base = add.args[2].text;
    const fl::MissionAct remove = called(fl::MissionActKind::RemoveAmbient, {file});
    fl::Mixer mixer;
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission(mission, &mixer);
    voyage.land(base);
    voyage.enter_room(room);
    settle(voyage);
    // Comes in with the script there: the room then leaves out its own entrance, as on the visits compared below.
    voyage.story()->act(add);
    voyage.land(base);
    voyage.enter_room(room);
    settle(voyage);
    voyage.story()->act(remove);
    wait(voyage, 3);
    const auto heard = [&] {
        // The smoke and cushions of the room itself come and go from picture to picture: not counted.
        fl::Scene room_effects;
        voyage.visit()->add_effects(room_effects);
        return Heard{voyage.show(16.0f / 9, fl::Culling::None).draws.size() - room_effects.draws.size(),
                     mixer.voices()};
    };
    const Heard before = heard();

    voyage.story()->act(add);
    wait(voyage, 1);
    const fl::SceneView* view = voyage.story()->ambient(file);
    check(view && view->run().time() > 0.5, name + " does not run in " + room);
    const Heard with = heard();
    check(brings == Brings::Things ? with.draws > before.draws : with.draws == before.draws,
          name + " draws " + std::to_string(with.draws) + ", the room alone " + std::to_string(before.draws));
    check(brings == Brings::Sounds ? with.voices > before.voices : with.voices == before.voices,
          name + " sounds " + std::to_string(with.voices) + ", the room alone " + std::to_string(before.voices));

    voyage.enter_room("Bar");
    wait(voyage, 0.2);
    check(!voyage.story()->ambient(file), name + " follows the player into another room");
    voyage.enter_room(room);
    wait(voyage, 0.2);
    view = voyage.story()->ambient(file);
    check(view && view->run().time() < 1, name + " does not begin anew on the next visit");

    voyage.story()->act(remove);
    wait(voyage, 0.2);
    check(!voyage.story()->ambient(file), name + " is not taken away");
    check(heard().draws == before.draws, name + " is still drawn");
    check(mixer.voices() == before.voices, name + " is still heard");
}

}  // namespace

// The room scripts go to the cases below by their number, so that the runner spreads them over its processes: one case
// with all of them took longer than the rest of the suite together.
namespace {

constexpr size_t kRoomParts = 8;

void play_room_part(const std::string& game_dir, size_t part) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    std::string wrong;
    const auto rooms = named(install, "AddRTC");
    check(rooms.size() > 60, "room scripts of the missions: " + std::to_string(rooms.size()));
    for (size_t i = part; i < rooms.size(); i += kRoomParts) {
        const auto& [mission, file] = rooms[i];
        RoomFile scene = read_room_file(install, file);
        scene.mission = mission;
        for (const bool skip : {false, true}) {
            // Each on its own: a scene that stays behind would play into the next one.
            fl::Voyage voyage(install, texts, kGerman);
            wrong += wrong_with(voyage, scene, rooms, skip);
        }
    }
    check(wrong.empty(), "not played as the room script says:" + wrong);
}

}  // namespace

FL_LONG_FLIGHT(data_story_scenes_on_bases_part0) {
    play_room_part(game_dir, 0);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part1) {
    play_room_part(game_dir, 1);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part2) {
    play_room_part(game_dir, 2);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part3) {
    play_room_part(game_dir, 3);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part4) {
    play_room_part(game_dir, 4);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part5) {
    play_room_part(game_dir, 5);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part6) {
    play_room_part(game_dir, 6);
}
FL_LONG_FLIGHT(data_story_scenes_on_bases_part7) {
    play_room_part(game_dir, 7);
}

// A script is in no part when a part is missing above or kRoomParts is not the number of them.
RE_TEST(data_story_scenes_on_bases_cover) {
    const std::string prefix = "data_story_scenes_on_bases_part";
    size_t registered = 0;
    for (const re::test::Entry& entry : re::test::registry())
        if (std::string(entry.name).rfind(prefix, 0) == 0) ++registered;
#ifdef FREELANCER_CHECK_BUILD
    constexpr bool kCheckBuild = true;  // FL_LONG_FLIGHT registers nothing there
#else
    constexpr bool kCheckBuild = false;
#endif
    check(kCheckBuild || registered == kRoomParts,
          std::to_string(registered) + " room parts registered for " + std::to_string(kRoomParts));
}

// Where the mission hangs a camera script is its business; here each one hangs on a place.
RE_TEST_DATA(data_story_scenes_in_space) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.show_films(true);
    voyage.begin_mission("M01a", nullptr);
    // Only a trigger that waits for a loss that cannot happen: the mission calls nothing of its own.
    std::string quiet;
    for (const fl::MissionTrigger& trigger : fl::load_mission(install, "M01a").triggers)
        if (quiet.empty() && trigger.conditions.size() == 1 && fl::same_name(trigger.conditions[0].name, "Destroyed"))
            quiet = trigger.nickname;
    check(voyage.story()->restore(quiet), "a trigger that only waits: " + quiet);
    const auto cameras = named(install, "CallThorn");
    check(cameras.size() > 50, "camera scripts of the missions: " + std::to_string(cameras.size()));
    for (const auto& [mission, file] : cameras) {
        const fl::SceneScript script =
            fl::read_scene_script(fl::parse_script(fl::read_file(fl::resolve(install.data_dir, file))));
        const fl::MissionAct act = called(fl::MissionActKind::Scene, {file, "0", "0", "0"});
        fl::StageCamera camera;
        voyage.story()->act(act);
        double seconds = 0;
        while (voyage.story()->camera(camera) && seconds < script.length + 5) {
            voyage.advance(kStep);
            seconds += kStep;
        }
        check(std::fabs(seconds - script.length) < 0.2, file + " (" + mission + "): the camera looks " +
                                                            std::to_string(seconds) + " s of " +
                                                            std::to_string(script.length));
        voyage.story()->act(act);
        voyage.advance(kStep);
        check(voyage.story()->camera(camera), file + " plays again");
        voyage.press(re::kVkReturn);
        check(!voyage.story()->camera(camera), file + " is skipped with Enter");
    }
    voyage.story()->act(called(fl::MissionActKind::StaticCamera, {"0", "0", "0", "1", "0", "0", "0"}));
    fl::StageCamera still;
    check(voyage.story()->camera(still) && still.half_width_degrees == 35, "a standing camera sees 70 degrees wide");
    voyage.story()->act(called(fl::MissionActKind::RevertCamera, {}));
    check(!voyage.story()->camera(still), "and gives the flight view back");
}

// No mission file names it: the engine adds it to the mission itself, as the original's code does.
RE_TEST_DATA(data_story_scenes_king_on_pittsburgh) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.show_films(true);
    voyage.begin_mission("M01b", nullptr);
    voyage.land("Li01_02_base");
    for (int i = 0; i < 60 * 10 && !voyage.story()->film(); ++i) voyage.advance(kStep);
    check(voyage.story()->film() && fl::lower(voyage.story()->film_file()).find("s006x") != std::string::npos,
          "King speaks on the landing pad");
}

// As `freelancer -story` plays it: Juni's offer ends in another room, which the mission has to notice at once, else
// it waits for that room for good.
RE_TEST_DATA(data_story_scenes_first_mission_with_films) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.show_films(true);
    voyage.begin_mission("M01a", nullptr);
    fltest::Autopilot pilot(voyage);
    std::string what = "not flown";
    fltest::play_story(install, pilot, "M01a", [&](const std::string&, const fltest::Verdict& verdict) {
        what = verdict.ok ? "" : verdict.what;
    });
    check(what.empty(), "M01a with its films: " + what);
}

// The offer of M01a and the second one after a "no" are repeatable room scripts. The mission takes the first one away
// itself; the second one stays when declined and comes back on the next visit of its room.
RE_TEST_DATA(data_story_scenes_declined_offer_comes_back) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", nullptr);
    // The mission begins in space and puts the player on Manhattan itself.
    for (int i = 0; i < 60 * 300 && voyage.docked().empty(); ++i) {
        voyage.advance(kStep);
        pass_by(voyage);
    }
    settle(voyage);
    voyage.enter_room("Bar");
    settle(voyage);
    voyage.story()->choose("juni");
    settle(voyage);
    // On a visit of the equipment dealer the offer opens its window; `key` answers it. false: nothing is offered.
    const auto visit = [&](int key) {
        voyage.enter_room("Equipment");
        for (int i = 0; i < 60 && !voyage.story()->paused(); ++i) voyage.advance(kStep);
        if (!voyage.story()->paused()) return false;
        voyage.advance(1);
        voyage.press(key);
        for (int i = 0; i < 120; ++i) voyage.advance(kStep);
        return true;
    };
    check(visit(re::kVkEscape), "Juni makes the offer");
    for (const char* time : {"once", "twice"}) {
        check(!voyage.story()->paused(), std::string("declined ") + time + ", not asked again in the same room");
        voyage.enter_room("Cityscape");
        settle(voyage);
        check(visit(re::kVkEscape), std::string("asked again after being declined ") + time);
    }
    voyage.enter_room("Cityscape");
    settle(voyage);
    check(visit(re::kVkReturn), "accepted at last");
    voyage.enter_room("Cityscape");
    settle(voyage);
    check(!visit(re::kVkReturn), "an accepted offer is gone");
}

RE_TEST_DATA(data_story_scenes_ambient_cityscape) {
    // It only moves what Manhattan's set moves anyway: nothing more to see.
    check_ambient(game_dir, "li_01_cityscape_gamestart_01", Brings::Nothing);
}

RE_TEST_DATA(data_story_scenes_ambient_equipment_music) {
    check_ambient(game_dir, "li_01_equipment_ambi_s005_music", Brings::Sounds);
}

RE_TEST_DATA(data_story_scenes_ambient_equipment_ship) {
    check_ambient(game_dir, "li_01_equipment_ambi_s005_ship_01", Brings::Things);
    // The fighter, the three carts and the eleven goods on them all have their models.
    const fl::Install install = fl::open_install(game_dir);
    const std::map<std::string, fl::Archetype> templates = fl::load_templates(install);
    const auto [mission, add] = ambient_line(install, "li_01_equipment_ambi_s005_ship_01");
    const fl::SceneScript script = fl::read_scene_script(
        fl::parse_script(fl::read_file(fl::resolve(install.data_dir, plain_path(add.args[0].text)))));
    size_t models = 0;
    for (const fl::SceneEntity& entity : script.entities) {
        if (entity.kind != fl::SceneEntityKind::Model) continue;
        const std::string look = fl::lower(entity.template_name);
        check(templates.count(look) > 0, "no model for " + entity.name);
        ++models;
    }
    check(models == 15, "models of the script: " + std::to_string(models));
}

RE_TEST_DATA(data_story_scenes_ambient_deck_music) {
    check_ambient(game_dir, "li_05_deck_ambi_s067_music", Brings::Sounds);
}

// Some scripts end before the mission takes them away: they begin again.
RE_TEST_DATA(data_story_scenes_ambient_begins_again) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    const auto [mission, add] = ambient_line(install, "li_05_deck_ambi_s067_music");
    const std::string file = add.args[0].text;
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission(mission, nullptr);
    voyage.land(add.args[2].text);
    voyage.enter_room(add.args[1].text);
    settle(voyage);
    voyage.story()->act(add);
    wait(voyage, 299);
    const fl::SceneView* view = voyage.story()->ambient(file);
    check(view && view->run().time() > 250, "it runs to its end");
    wait(voyage, 3);
    view = voyage.story()->ambient(file);
    check(view && view->run().time() < 10, "and begins again");
}
