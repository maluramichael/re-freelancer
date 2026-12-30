#include <algorithm>
#include <string>
#include <vector>

#include "assets/ini.h"
#include "audio/mixer.h"
#include "core/text.h"
#include "data/fields.h"
#include "data/install.h"
#include "data/sounds.h"
#include "data/texts.h"
#include "data/universe.h"
#include "game/voyage.h"
#include "re/test.h"
#include "story_test.h"

using fltest::called;
using re::test::check;

namespace {

constexpr bool kGerman = false;

bool silent(fl::Mixer& mixer) {
    std::vector<std::int16_t> out(fl::Mixer::kRate * 2);
    mixer.mix(out.data(), fl::Mixer::kRate);
    for (const std::int16_t sample : out)
        if (sample) return false;
    return true;
}

void fly(fl::Voyage& voyage, double seconds) {
    for (int i = 0; i < seconds * 60; ++i) voyage.advance(1.0 / 60);
}

}  // namespace

RE_TEST(system_music_is_read_from_its_section) {
    const std::string text =
        "[SystemInfo]\n[Music]\nspace = music_li_space\ndanger = music_li_danger\n"
        "battle = music_li_battle\n";
    const fl::SystemMusic music = fl::read_system_music(fl::parse_ini(fl::Bytes(text.begin(), text.end())));
    check(music.space == "music_li_space" && music.danger == "music_li_danger" && music.battle == "music_li_battle",
          "the three tracks of [Music]");
    check(fl::read_system_music({}).space.empty(), "a system without music names none");
}

namespace {

// Steps of a tenth of a second.
void wait(fl::MusicMood& mood, const fl::Situation& now, double seconds) {
    for (int i = 0; i < seconds * 10; ++i) mood.step(now, {}, 0.1);
}

enum class Around { Nobody, Enemy, Shots, EnemyAndShots };

fl::Situation with(Around around) {
    fl::Situation now;
    now.clash = around == Around::Shots || around == Around::EnemyAndShots;
    now.danger = [around] { return around == Around::Enemy || around == Around::EnemyAndShots; };
    return now;
}

const fl::SystemMusic of_system{"space", "danger", "battle"};

}  // namespace

RE_TEST(space_music_goes_up_at_once_and_down_after_a_wait) {
    fl::MusicMood mood;
    mood.step(with(Around::Enemy), {}, 0.1);
    check(mood.mood() == fl::Mood::Danger, "somebody hostile on the scanner: at once");
    wait(mood, with(Around::EnemyAndShots), 9.5);
    check(mood.mood() == fl::Mood::Danger, "a battle within 10 s of that waits too");
    wait(mood, with(Around::EnemyAndShots), 1);
    check(mood.mood() == fl::Mood::Battle, "then it is heard");
    wait(mood, with(Around::Shots), 20);
    wait(mood, with(Around::Nobody), 9.5);
    check(mood.mood() == fl::Mood::Battle, "it goes on for 10 s after the last shot");
    wait(mood, with(Around::Nobody), 1);
    check(mood.mood() == fl::Mood::Space, "then calm");
    wait(mood, with(Around::Shots), 9);
    check(mood.mood() == fl::Mood::Space, "which stays for 10 s as well");
}

RE_TEST(space_music_looks_at_the_scanner_every_two_seconds) {
    fl::MusicMood mood;
    int looks = 0;
    fl::Situation now;
    now.danger = [&] { return ++looks < 0; };
    wait(mood, now, 9.9);
    check(looks >= 4 && looks <= 6, std::to_string(looks) + " looks in ten seconds");
}

RE_TEST(space_music_is_silent_in_the_tunnel) {
    fl::MusicMood mood;
    fl::Situation now;
    now.jumping = true;
    mood.step(now, {}, 0.1);
    check(mood.mood() == fl::Mood::Silence && fl::track_for(of_system, {}, "zone", mood.mood()).empty(), "nothing");
    wait(mood, {}, 9);
    check(mood.mood() == fl::Mood::Silence, "also for a while in the new system");
    wait(mood, {}, 2);
    check(mood.mood() == fl::Mood::Space, "then its music");
}

RE_TEST(space_music_prefers_battle_over_zone) {
    check(fl::track_for(of_system, {}, "zone", fl::Mood::Battle) == "battle", "battle");
    check(fl::track_for(of_system, {}, "zone", fl::Mood::Danger) == "danger", "danger");
    check(fl::track_for(of_system, {}, "zone", fl::Mood::Space) == "zone", "the zone before the system");
    check(fl::track_for(of_system, {}, "", fl::Mood::Space) == "space", "outside of every zone");
}

RE_TEST(space_music_of_a_mission_goes_first) {
    fl::MissionMusic mission;
    mission.tracks = {"its space", "", "its battle"};
    check(fl::track_for(of_system, mission, "zone", fl::Mood::Space) == "its space", "before the zone");
    check(fl::track_for(of_system, mission, "zone", fl::Mood::Battle) == "its battle", "its own for a battle");
    check(fl::track_for(of_system, mission, "zone", fl::Mood::Danger) == "danger",
          "what it leaves out is the system's");
    mission.motif = "motif";
    fl::MusicMood mood;
    mood.step(with(Around::Shots), {}, 0.1);
    mood.step(with(Around::Shots), mission, 0.1);
    check(mood.mood() == fl::Mood::Motif, "the motif waits for nothing and goes before a battle");
    check(fl::track_for(of_system, mission, "zone", mood.mood()) == "motif", "and is what plays");
    mood.step(with(Around::Nobody), mission, 0.1);
    mood.step(with(Around::Nobody), {}, 0.1);
    check(mood.mood() == fl::Mood::Space, "over at once");
}

RE_TEST_DATA(data_space_music_of_new_york) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.hear_with(&mixer);
    const fl::SpaceSound* sound = voyage.space_sound();
    if (!sound) return check(false, "a mixer brings the music of space");
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    fly(voyage, 0.1);
    check(sound->voice() == 0, "none on Manhattan");
    voyage.launch("Li01_01_Base");
    fly(voyage, 0.1);
    const int voice = sound->voice();
    check(sound->track() == "music_li_space" && mixer.playing(voice), "New York: " + sound->track());
    fly(voyage, 1);
    check(sound->voice() == voice, "the same voice a second later");
}

RE_TEST_DATA(data_space_music_changes_with_the_system) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.hear_with(&mixer);
    const fl::SpaceSound* sound = voyage.space_sound();
    if (!sound) return check(false, "a mixer brings the music of space");
    voyage.launch("Li01_01_Base");
    fly(voyage, 0.1);
    const int voice = sound->voice();
    voyage.launch("Li02_01_Base");
    fly(voyage, 0.1);
    check(sound->voice() == voice, "California has the music of New York: it goes on");

    // Through the jump gate of New York into a system with other music.
    voyage.launch("Li01_01_Base");
    voyage.space().enter("Li01");  // ends the launch, which would carry the ship away
    const fl::Sector& sector = voyage.space().sector();
    int gate = -1;
    for (size_t i = 0; i < sector.things.size() && gate < 0; ++i)
        if (fl::same_name(sector.things[i].object.goto_system, "Iw03")) gate = static_cast<int>(i);
    if (gate < 0) return check(false, "New York has a gate to Iw03");
    const fl::Vec3 at = sector.things[static_cast<size_t>(gate)].object.position;
    voyage.space().undock(gate);
    voyage.space().ship().position = at + (voyage.space().ship().position - at) * 3.0f;
    voyage.space().select(gate);
    voyage.space().order(fl::Order::Dock);
    for (int i = 0; i < 90 * 10 && !fl::same_name(sector.system, "Iw03"); ++i) voyage.advance(0.1);
    fly(voyage, 3.1);  // the cross-fade
    // The gate there stands in an ice cloud with music of its own.
    check(sound->track() == "zone_nebula_barrier" && mixer.playing(sound->voice()),
          "after the jump: " + sound->track());
    check(!mixer.playing(voice), "the old one is over");
}

RE_TEST_DATA(data_space_music_of_a_zone) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.hear_with(&mixer);
    const std::vector<fl::Zone> zones = fl::read_music_zones(fl::read_system(install, "Li01"));
    check(zones.size() == 9, "New York has nine zones with music");
    for (const fl::Zone& zone : zones)
        check(!fl::zone_music(zones, zone.position).empty(), "each is heard in its middle: " + zone.music);
    size_t missing = 0, all = 0;
    const fl::SoundBank bank(install);
    for (const char* system : {"Li01", "Br03", "Ku02", "Rh04", "Bw05"})
        for (const fl::Zone& zone : fl::read_music_zones(fl::read_system(install, system))) {
            ++all;
            if (!bank.find(zone.music)) ++missing;
        }
    check(all > 25 && !missing, std::to_string(missing) + " of " + std::to_string(all) + " name no sound");

    const fl::SpaceSound* sound = voyage.space_sound();
    if (!sound) return check(false, "a mixer brings the music of space");
    voyage.launch("Li01_01_Base");
    voyage.space().enter("Li01");  // ends the launch, which would carry the ship away
    const auto field =
        std::find_if(zones.begin(), zones.end(), [](const fl::Zone& z) { return z.music == "zone_field_debris"; });
    if (field == zones.end()) return check(false, "a debris field");
    fly(voyage, 0.1);
    check(sound->track() == "music_li_space", "outside: " + sound->track());
    const int before = sound->voice();
    voyage.space().ship().position = field->position;
    fly(voyage, 0.1);
    check(sound->track() == fl::zone_music(zones, field->position), "in the field: " + sound->track());
    check(mixer.playing(before) && mixer.playing(sound->voice()), "one fades into the other");
    fly(voyage, 3.1);
    check(!mixer.playing(before), "for three seconds");
}

// A pirate that neither wins nor loses fights the player.
RE_TEST_DATA(data_space_music_turns_to_battle) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.hear_with(&mixer);
    const fl::SpaceSound* sound = voyage.space_sound();
    if (!sound) return check(false, "a mixer brings the music of space");
    voyage.launch("Li01_01_Base");
    voyage.space().enter("Li01");  // ends the launch, which would carry the ship away
    voyage.space().ship().position = {0, 20000, 0};
    fly(voyage, 0.1);
    check(sound->track() == "music_li_space", "alone: " + sound->track());

    fl::Skirmish& skirmish = voyage.skirmish();
    skirmish.join(voyage.space());
    fl::ShipState behind = voyage.space().ship();
    behind.position = behind.position + fl::Vec3{0, 0, 800};
    const int pirate = skirmish.add("li_elite", "li_n_li_elite_loadout01", fl::kEnemySide, behind);
    for (const int id : {pirate, skirmish.player()}) skirmish.battle().protect(id, 1);
    skirmish.battle().attack(pirate, skirmish.player());
    fly(voyage, 2.5);
    check(sound->track() == "music_li_danger", "somebody hostile on the scanner: " + sound->track());
    fly(voyage, 6);
    check(sound->track() == "music_li_danger", "held for ten seconds");
    double seconds = 0;
    for (; seconds < 60 && sound->track() == "music_li_danger"; seconds += 0.1) fly(voyage, 0.1);
    check(sound->track() == "music_li_battle", "shots: " + sound->track() + " after " + std::to_string(seconds) + " s");
    skirmish.battle().remove(pirate);
    fly(voyage, 9);
    check(sound->track() == "music_li_battle", "it goes on after the last hit");
    fly(voyage, 3);
    check(sound->track() == "music_li_space", "then calm: " + sound->track());
}

RE_TEST_DATA(data_space_music_is_silent_at_volume_zero) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.hear_with(&mixer);
    voyage.launch("Li01_01_Base");
    fly(voyage, 0.1);
    check(!silent(mixer), "heard at full volume");
    voyage.set_volume(1, 0);
    fly(voyage, 0.1);
    check(silent(mixer), "and not at all at zero");
}

// The first act of M01a names its motif in the prologue; what a mission asked for ends when the player comes into
// space.
RE_TEST_DATA(data_story_plays_its_music) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01a", &mixer);
    const fl::SpaceSound* sound = voyage.space_sound();
    if (!sound) return check(false, "a mixer brings the music of space");
    fltest::Autopilot pilot = fltest::pilot_m01_m02(voyage);
    while (pilot.time < 600 && voyage.story()->music().motif.empty()) pilot.step();
    fly(voyage, 0.1);
    const fl::MissionMusic& music = voyage.story()->music();
    check(music.motif == "music_srtc_initial_cue" && music.fade == 3 && !music.once, "the first act: " + music.motif);
    check(sound->track() == music.motif && mixer.playing(sound->voice()), "is what plays: " + sound->track());
    while (pilot.time < fltest::kLongest &&
           (!voyage.docked().empty() || !fl::same_name(voyage.space().sector().system, "Li01")))
        pilot.step();
    fly(voyage, 0.1);
    check(music.motif.empty() && sound->track() == "music_li_space", "launched in New York: " + sound->track());
}

RE_TEST_DATA(data_music_of_a_mission_gives_way_to_the_system) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    fl::Mixer mixer;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.begin_mission("M01b", &mixer);
    const fl::SpaceSound* sound = voyage.space_sound();
    if (!sound) return check(false, "a mixer brings the music of space");
    voyage.launch("Li01_01_Base");
    fly(voyage, 0.1);
    const auto play = [&](const std::vector<std::string>& args) {
        voyage.story()->act(called(fl::MissionActKind::Music, args));
        fly(voyage, 0.1);
        return sound->track();
    };
    check(play({"music_br_space", "none", "none", "none", "5"}) == "music_br_space", "its track for space");
    // The motif of the prologue has just ended, and nothing changes within 10 s of that.
    check(play({"none", "music_br_danger", "none"}) == "music_br_space", "which stays for a while");
    fly(voyage, 10);
    check(sound->track() == "music_li_space", "none: the system's");
    check(play({"music_br_space", "none", "none", "music_victory", "3", "true"}) == "music_victory", "the motif first");
    std::vector<std::int16_t> out(fl::Mixer::kRate * 2);
    int seconds = 0;
    for (; seconds < 300 && !sound->ended(); ++seconds) mixer.mix(out.data(), fl::Mixer::kRate);
    check(seconds < 300, "played once it runs out");
    fly(voyage, 0.1);
    check(sound->track() == "music_li_space" && mixer.playing(sound->voice()), "then all of it is over");
    fly(voyage, 10);
    check(play({"music_br_space"}) == "music_br_space", "another one");
    check(play({"no_params"}) == "music_li_space", "no_params takes it back");
}
