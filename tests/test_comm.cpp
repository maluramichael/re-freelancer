// The radio: the queue without game data, then every line the first story mission names, from the player's files. No
// sound card: the mixer is mixed here.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "assets/ini.h"
#include "audio/mixer.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/texts.h"
#include "data/voices.h"
#include "game/comm.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/soft_renderer.h"

using re::test::check;

namespace {

constexpr size_t kBlock = 4410;  // a tenth of a second
constexpr double kTick = 0.1;

// A mission names who says a line by the object; its [NPC] names the voice and the number of the name.
struct Speaker {
    std::string voice;
    std::uint32_t name = 0;
};

using Spoken = std::set<std::pair<std::string, std::string>>;  // voice and line, in lower case

std::uint32_t number_of(const fl::IniValue& value) {
    return static_cast<std::uint32_t>(fl::number(value));
}

std::map<std::string, Speaker> speakers(const std::vector<fl::IniSection>& mission) {
    std::map<std::string, Speaker> npcs, objects;
    for (const fl::IniSection& section : mission) {
        if (!fl::same_name(section.name, "NPC")) continue;
        const fl::IniEntry* name = fl::find_entry(section, "individual_name");
        npcs[fl::lower(fl::text_value(section, "nickname"))] = {fl::lower(fl::text_value(section, "voice")),
                                                                name ? number_of(name->values.front()) : 0};
    }
    for (const fl::IniSection& section : mission)
        if (fl::same_name(section.name, "MsnShip"))
            objects[fl::lower(fl::text_value(section, "nickname"))] = npcs[fl::lower(fl::text_value(section, "NPC"))];
    // The player is no ship of the mission; that he speaks with this voice is assumed.
    objects["player"] = {"trent_voice", 0};
    return objects;
}

// Act_SendComm and a dialog's Line name the sender first and the line third, Act_EtherComm the voice itself first, the
// number of the name second and the line fourth.
Spoken spoken(const std::vector<fl::IniSection>& mission, std::set<std::uint32_t>& names) {
    std::map<std::string, Speaker> objects = speakers(mission);
    Spoken lines;
    for (const fl::IniSection& section : mission)
        for (const fl::IniEntry& entry : section.entries) {
            const std::vector<fl::IniValue>& v = entry.values;
            if (fl::same_name(entry.name, "Act_EtherComm") && v.size() > 3) {
                lines.insert({fl::lower(v[0].text), fl::lower(v[3].text)});
                names.insert(number_of(v[1]));
            } else if ((fl::same_name(entry.name, "Act_SendComm") || fl::same_name(entry.name, "Line")) &&
                       v.size() > 2) {
                const Speaker& speaker = objects[fl::lower(v[0].text)];
                lines.insert({speaker.voice, fl::lower(v[2].text)});
                if (speaker.name) names.insert(speaker.name);
            }
        }
    return lines;
}

std::vector<fl::IniSection> first_mission(const fl::Install& install) {
    return fl::parse_ini(fl::read_file(fl::resolve(install.data_dir, "MISSIONS/M01A/m01a.ini")));
}

int loudness(const std::vector<std::int16_t>& samples) {
    int peak = 0;
    for (const std::int16_t sample : samples) peak = std::max(peak, std::abs(static_cast<int>(sample)));
    return peak;
}

// The names of the nodes in a voice's file, in lower case; none without a file.
std::set<std::string> node_names(const fl::Install& install, const std::string& voice) {
    std::set<std::string> names;
    const std::string path = fl::resolve(install.data_dir, "AUDIO/" + voice + ".utf");
    if (path.empty()) return names;
    const fl::Utf utf = fl::Utf::parse(fl::read_file(path));
    for (const fl::UtfNode& node : utf.root().children) names.insert(fl::lower(node.name));
    return names;
}

fl::Install no_game() {
    fl::Install install;
    install.data_dir = "no-such-folder";
    return install;
}

}  // namespace

RE_TEST(comm_says_lines_one_after_another) {
    fl::Voices voices(no_game());
    const fl::Texts texts;
    fl::Comm comm(voices, texts, nullptr);
    check(!comm.busy(), "quiet at the start");
    comm.say({"nobody", "first", 0});
    comm.say({"nobody", "second", 0});
    comm.update(kTick, 1.0f);
    comm.update(fl::Comm::kMissingSeconds - kTick, 1.0f);
    check(comm.busy() && comm.take_finished().empty(), "a missing line still takes its time");
    comm.update(2 * kTick, 1.0f);
    check(comm.take_finished() == std::vector<std::string>{"first"}, "the first line has ended");
    check(comm.busy(), "the second is being said");
    comm.update(fl::Comm::kMissingSeconds, 1.0f);
    check(comm.take_finished() == std::vector<std::string>{"second"}, "then the second ends");
    check(!comm.busy() && comm.take_finished().empty(), "nothing is told twice");
}

// The video of the story runs faster than its sound (-showcase-speed).
RE_TEST(mixer_run_ahead_neither_cuts_nor_stacks) {
    const auto line =
        std::make_shared<const fl::Clip>(fl::Clip{fl::Mixer::kRate, 1, std::vector<std::int16_t>(kBlock, 1000)});
    const auto other = std::make_shared<const fl::Clip>(*line);
    fl::Mixer played, ahead;
    ahead.run_ahead();
    for (fl::Mixer* mixer : {&played, &ahead}) {
        const int first = mixer->say(line, 1.0f);
        const int second = mixer->say(other, 1.0f);
        mixer->hush(first);
        const bool fast = mixer == &ahead;
        check(mixer->playing(first) == fast, "a line is cut only where the sound keeps up");
        check((second == 0) == fast, "one line at a time where it runs ahead");
    }
    constexpr bool kOnce = false, kLoop = true;
    check(ahead.play(line, 1.0f, kOnce) == 0 && ahead.voices() == 1, "a clip that plays is not begun again");
    check(ahead.play(line, 1.0f, kLoop) != 0, "a loop is not held back");
    std::vector<std::int16_t> samples(2 * kBlock);
    ahead.mix(samples.data(), kBlock);
    check(ahead.say(other, 1.0f) != 0, "the next line when the one before has ended");
}

RE_TEST(comm_forgets_what_is_cleared) {
    fl::Voices voices(no_game());
    const fl::Texts texts;
    fl::Comm comm(voices, texts, nullptr);
    comm.say({"nobody", "first", 0});
    comm.say({"nobody", "second", 0});
    comm.update(kTick, 1.0f);
    comm.clear();
    comm.update(fl::Comm::kMissingSeconds, 1.0f);
    check(!comm.busy() && comm.take_finished().empty(), "nothing of it counts as finished");
}

// Our own window with a made-up name; with FREELANCER_PICTURES=<folder> the picture is written there.
RE_TEST(comm_window_names_the_speaker) {
    fl::Voices voices(no_game());
    fl::Texts texts;
    texts.names[1] = "Testpilot Beispiel";
    fl::Comm comm(voices, texts, nullptr);
    fl::TextCache cache([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::Scene silent, talking;
    fl::Painter before(silent, cache, 1280, 720), during(talking, cache, 1280, 720);
    comm.draw(before);
    comm.say({"nobody", "first", 1});
    comm.update(kTick, 1.0f);
    comm.update(1.0, 1.0f);
    comm.draw(during);
    const fl::Image empty = fl::render_software(silent, 1280, 720);
    const fl::Image picture = fl::render_software(talking, 1280, 720);
    check(picture.pixels != empty.pixels, "the window shows while a line is said");
    check(cache.size() == 1, "with the name of the speaker");
    if (const char* folder = std::getenv("FREELANCER_PICTURES"))
        fl::write_bmp(std::string(folder) + "/comm-window.bmp", picture);
}

RE_TEST_DATA(data_m01a_lines_are_found_and_decode) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Voices voices(install);
    const fl::Texts texts = fl::load_texts(install);
    std::set<std::uint32_t> names;
    const Spoken lines = spoken(first_mission(install), names);

    size_t found = 0, quieter = 0;
    double total = 0, shortest = 1e9, longest = 0;
    for (const auto& line : lines) {
        const fl::VoiceLine said = voices.find(line.first, line.second);
        const bool heard = said.clip && loudness(said.clip->samples) > 0;
        if (!heard) {
            check(heard, "no sound for " + line.first + " " + line.second);
            continue;
        }
        ++found;
        quieter += said.gain < 1;
        total += said.seconds();
        shortest = std::min(shortest, said.seconds());
        longest = std::max(longest, said.seconds());
    }
    std::printf("     %u of %u lines, %.1f to %.1f s, %.0f s in all, %u quieter\n", static_cast<unsigned>(found),
                static_cast<unsigned>(lines.size()), shortest, longest, total, static_cast<unsigned>(quieter));
    check(lines.size() > 80 && found == lines.size(), "every line of the mission");
    check(shortest > 0.2 && longest < 40, "lengths that a spoken line can have");
    check(quieter > 0, "the voice files' attenuation is applied");
    for (const std::uint32_t name : names)
        if (name > 1) check(!texts.name(name).empty(), "name of speaker " + std::to_string(name));
}

RE_TEST_DATA(data_comm_plays_a_line_for_its_length) {
    const fl::Install install = fl::open_install(game_dir);
    fl::Voices voices(install);
    const fl::Texts texts = fl::load_texts(install);
    std::set<std::uint32_t> names;
    const Spoken lines = spoken(first_mission(install), names);
    const auto& first = *lines.begin();
    const double length = voices.find(first.first, first.second).seconds();

    fl::Mixer mixer;
    fl::Comm comm(voices, texts, &mixer);
    comm.say({first.first, first.second, 0});
    comm.update(0, 1.0f);
    std::vector<std::int16_t> heard(kBlock * 2), all;
    int ticks = 0;
    for (; comm.busy() && ticks < 1000; ++ticks) {
        mixer.mix(heard.data(), kBlock);
        all.insert(all.end(), heard.begin(), heard.end());
        comm.update(kTick, 1.0f);
    }
    check(loudness(all) > 0, "the line is heard");
    check(ticks * kTick >= length && ticks * kTick < length + 2 * kTick, "it ends after its length");
    check(comm.take_finished() == std::vector<std::string>{first.second}, "and says so");
    mixer.mix(heard.data(), kBlock);
    check(!loudness(heard), "nothing is left in the mixer");
}

// The proof of line_id: every line of every voices file Freelancer.ini lists is a node of its voice's file.
RE_TEST_DATA(data_every_voice_line_is_named_by_its_id) {
    const fl::Install install = fl::open_install(game_dir);
    std::map<std::string, std::set<std::string>> nodes;  // by voice, names in lower case
    size_t lines = 0, found = 0;
    for (const fl::DataFile& file : install.data_files) {
        if (file.key != "voices" || file.path.empty()) continue;
        std::string voice;
        for (const fl::IniSection& section : fl::parse_ini(fl::read_file(file.path))) {
            if (fl::same_name(section.name, "Voice")) {
                voice = fl::lower(fl::text_value(section, "nickname"));
                if (voice.empty()) voice = fl::lower(fl::text_value(section, "extend"));
                if (!nodes.count(voice)) nodes[voice] = node_names(install, voice);
            } else if (fl::same_name(section.name, "Sound")) {
                char name[11];
                std::snprintf(name, sizeof name, "0x%08x",
                              static_cast<unsigned>(fl::line_id(fl::text_value(section, "msg"))));
                ++lines;
                found += nodes[voice].count(name);
            }
        }
    }
    std::printf("     %u of %u lines in %u voices\n", static_cast<unsigned>(found), static_cast<unsigned>(lines),
                static_cast<unsigned>(nodes.size()));
    check(lines > 20000 && found == lines, "every line of the voices files");
}
