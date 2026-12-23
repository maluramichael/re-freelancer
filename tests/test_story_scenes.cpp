// Every scene the story missions name, called the way a trigger calls it: a room script plays once to its end with its
// offer accepted and once skipped with the offer declined, a camera script in space once to its end and once skipped.
#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "data/scene_script.h"
#include "data/script.h"
#include "data/texts.h"
#include "game/story.h"
#include "game/voyage.h"
#include "re/test.h"
#include "render/scene.h"
#include "story_test.h"
#include "ui/painter.h"

namespace {

using re::test::check;

constexpr int kEnter = 0x0D, kEscape = 0x1B;
constexpr double kStep = 1.0 / 60;

using Named = std::vector<std::pair<std::string, std::string>>;  // mission, file

// The files the missions name in actions of that name, each once, with the mission that names it first.
Named named(const fl::Install& install, const std::string& action) {
    Named out;
    std::set<std::string> seen;
    for (std::string mission = "M01a"; !mission.empty(); mission = fl::next_mission(mission)) {
        for (const fl::MissionTrigger& trigger : fl::load_mission(install, mission).triggers) {
            for (const fl::MissionCall& call : trigger.actions) {
                if (!fl::same_name(call.name, action) || call.args.empty()) continue;
                std::string file;  // "//missions\\m01a\\x" as some missions write it
                for (const char c : fl::lower(call.args[0].text)) {
                    const char next = c == '\\' ? '/' : c;
                    if (next != '/' || (!file.empty() && file.back() != '/')) file += next;
                }
                if (seen.insert(file).second) out.emplace_back(mission, file);
            }
        }
    }
    return out;
}

fl::MissionAct called(fl::MissionActKind kind, const std::vector<std::string>& args) {
    fl::MissionAct act;
    act.kind = kind;
    for (const std::string& arg : args) {
        fl::IniValue value;
        value.text = arg;
        act.args.push_back(value);
    }
    return act;
}

// What a room script says about its scene.
struct RoomFile {
    std::string file, base, room, person;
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
        voyage.press(kEnter);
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

// Plays what the room script starts and says which of its parts were seen, "offer decision accept". `skip`: every film
// is skipped after its first second and the offer declined.
std::string play_room(fl::Voyage& voyage, const RoomFile& scene, const Named& others, bool skip) {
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
    if (!scene.autoplay) {
        voyage.advance(kStep * 2);
        voyage.story()->choose(scene.person);
    }
    std::string seen, part;
    double at = 0, length = 0;
    int idle = 0;
    size_t bars = 0;
    const auto ended = [&] {
        if (part.empty() || part == "decision") return;
        if (skip && length > 2)  // a shorter one is over before a key counts
            check(at < length - 1, scene.file + " " + part + ": skipped, but it ran to its end");
        else if (!skip)
            check(at > length - 0.1,
                  scene.file + " " + part + ": over after " + std::to_string(at) + " s of " + std::to_string(length));
    };
    // 20 minutes of game time: the longest room script with its offer and answer runs 7.
    for (int i = 0; i < 60 * 60 * 20 && idle < 120; ++i) {
        voyage.advance(kStep);
        fl::Story* story = voyage.story();
        if (story->film() && story->film_file().size() &&
            fl::lower(story->film_file()).find(scene.file.substr(scene.file.rfind('/') + 1)) != std::string::npos) {
            if (story->film_part() != part) {
                ended();
                // answered: what comes now is the mission offering it again
                if (part == "accept" || part == "reject") return seen;
                part = story->film_part();
                seen += (seen.empty() ? "" : " ") + part;
            }
            const fl::SceneRun& run = story->film()->run();
            at = run.time() + kStep;
            length = run.script().length;
            if (part == "offer" && !bars) bars = drawn(voyage);
            if (part == "decision") {
                if (run.time() > 1) check(drawn(voyage) > bars, scene.file + ": no window over the decision");
                if (run.time() > 1) voyage.press(skip ? kEscape : kEnter);
            } else if (skip && run.time() > 1 && length > 2) {
                voyage.press(' ');
            }
            idle = 0;
        } else {
            if (!seen.empty() && !story->film()) break;
            if (!pass_by(voyage)) ++idle;
        }
    }
    ended();
    return seen;
}

}  // namespace

FL_LONG_FLIGHT(data_story_scenes_on_bases) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    std::unique_ptr<fl::Voyage> voyage;
    std::string mission, wrong;
    const auto rooms = named(install, "AddRTC");
    check(rooms.size() > 60, "room scripts of the missions: " + std::to_string(rooms.size()));
    for (const auto& [of, file] : rooms) {
        const RoomFile scene = read_room_file(install, file);
        for (const bool skip : {false, true}) {
            if (of != mission || !voyage) {
                mission = of;
                voyage = std::make_unique<fl::Voyage>(install, texts, kGerman);
                voyage->show_films(true);
                voyage->begin_mission(of, nullptr);
            }
            std::string expected = scene.offer ? "offer decision" : "action";
            if (scene.offer && !skip) expected += " accept";
            if (scene.offer && skip && scene.refuses) expected += " reject";
            const std::string seen = play_room(*voyage, scene, rooms, skip);
            std::printf("%s%s: %s\n", file.c_str(), skip ? " (skipped)" : "", seen.c_str());
            if (seen != expected) wrong += "\n" + file + (skip ? " (skipped): " : ": ") + seen;
            voyage.reset();  // each on its own: a scene that stays behind would play into the next one
        }
    }
    check(wrong.empty(), "not played as the room script says:" + wrong);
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
        voyage.press(kEnter);
        check(!voyage.story()->camera(camera), file + " is skipped with Enter");
    }
}

// Scenes a mission puts into a room to run beside the player (Act_AddAmbient) are not played (yet); they read.
RE_TEST_DATA(data_story_scenes_ambient_scripts_read) {
    const fl::Install install = fl::open_install(game_dir);
    const auto scripts = named(install, "AddAmbient");
    check(!scripts.empty(), "ambient scripts of the missions");
    for (const auto& [mission, file] : scripts) {
        const fl::SceneScript script =
            fl::read_scene_script(fl::parse_script(fl::read_file(fl::resolve(install.data_dir, file))));
        check(script.length > 0, file + " (" + mission + ")");
    }
}
