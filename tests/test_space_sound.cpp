#include <vector>

#include "assets/ini.h"
#include "audio/mixer.h"
#include "core/text.h"
#include "data/install.h"
#include "data/sounds.h"
#include "data/texts.h"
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
    fly(voyage, 0.1);
    check(sound->track() == "music_iw_space" && mixer.playing(sound->voice()), "after the jump: " + sound->track());
    check(!mixer.playing(voice), "the old one is over");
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
    check(play({"none", "music_br_danger", "none"}) == "music_li_space", "none: the system's");
    check(play({"music_br_space", "none", "none", "music_victory", "3", "true"}) == "music_victory", "the motif first");
    std::vector<std::int16_t> out(fl::Mixer::kRate * 2);
    int seconds = 0;
    for (; seconds < 300 && !sound->ended(); ++seconds) mixer.mix(out.data(), fl::Mixer::kRate);
    check(seconds < 300, "played once it runs out");
    fly(voyage, 0.1);
    check(sound->track() == "music_li_space" && mixer.playing(sound->voice()), "then all of it is over");
    play({"music_br_space"});
    check(play({"no_params"}) == "music_li_space", "no_params takes it back");
}
