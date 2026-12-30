// Sound, films, settings and the way from the start of the program through the menu. Nothing opens a window or makes a
// sound: the mixer is read by the test, keys and clicks go straight into the front end.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "assets/wave.h"
#include "audio/mixer.h"
#include "config/keys.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/mission.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/soft_renderer.h"
#include "video/movie.h"

namespace {

using re::test::check;

#if defined(_WIN32) || defined(FREELANCER_LIBAV)
constexpr int kStartFilms = 3;
#else
constexpr int kStartFilms = 0;  // built without a decoder (engine/video/movie_none.cpp)
#endif

fl::Clip load(const std::string& path) {
    const fl::Bytes bytes = fl::read_file(path);
    return fl::decode_wave({bytes.data(), bytes.size()});
}

std::unique_ptr<fl::FrontEnd> front_end(const std::string& game, fl::IniFile& ini, fl::Mixer& mixer) {
    return std::make_unique<fl::FrontEnd>(fl::open_install(game), ini, mixer, [](const std::string& text, int height) {
        return fl::render_text(text, height, "Arial");
    });
}

void click_item(fl::FrontEnd& front, size_t index, int width, int height) {
    const fl::MenuItem& item = front.items()[index];
    const int x = static_cast<int>((item.left + item.right) * 0.5f * static_cast<float>(width));
    const int y = static_cast<int>((item.top + item.bottom) * 0.5f * static_cast<float>(height));
    front.move(x, y);
    front.click(x, y);
}

// With FREELANCER_PICTURES=<folder> the pictures of a test are written there, to look at them.
void keep(fl::FrontEnd& front, const char* name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::write_bmp(std::string(folder) + "/" + name + ".bmp",
                  fl::render_software(front.frame(0.0, 1280, 720), 1280, 720));
}

// A new game begins the first mission in space; this lets its prologue run to the planet and closes the windows that
// open on the way.
void play_prologue(fl::FrontEnd& front) {
    check(front.voyage() && front.voyage()->docked().empty(), "a new game begins the first mission in space");
    keep(front, "new-game");
    for (int i = 0; i < 1200; ++i) {
        const bool paused = front.voyage()->story()->paused();
        if (paused)
            front.key(re::kVkReturn);
        else if (i % 20 == 0 && !front.voyage()->docked().empty())
            break;
        front.frame(0.1, 640, 360);
    }
    check(!front.voyage()->docked().empty(), "and lands on the planet");
}

// The last scene of the story: into the bar of Manhattan, the film, and out of it, until the story is over.
void win_the_last_mission(fl::FrontEnd& front) {
    fl::Voyage& voyage = *front.voyage();
    fl::PlayerState player = voyage.player();
    player.done = {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06", "M07", "M08", "M09", "M10", "M11", "M12"};
    voyage.set_player(player);
    voyage.resume_mission("M13", "enter_bar", nullptr);
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    voyage.enter_room("Bar");
    for (int i = 0; i < 6000 && front.screen() == fl::Screen::Space; ++i) {
        if (voyage.story() && (voyage.story()->paused() || voyage.story()->film())) front.key(re::kVkReturn);
        if (i % 50 == 49 && voyage.story()) voyage.enter_room(i % 100 == 99 ? "Bar" : "Cityscape");
        front.frame(0.1, 640, 360);
    }
}

}  // namespace

RE_TEST(mixer_resamples_loops_and_ends) {
    const auto tone = std::make_shared<fl::Clip>(fl::Clip{22050, 1, {1000, 2000, 3000, 4000}});
    fl::Mixer mixer;
    constexpr bool kOnce = false, kLoop = true;
    const int once = mixer.play(tone, 1.0f, kOnce);
    std::vector<std::int16_t> out(24, -1);
    mixer.mix(out.data(), 12);
    check(out[0] == 1000 && out[1] == 1000, "mono on both sides");
    check(out[2] == 1500 && out[4] == 2000, "half the rate: every second sample between two");
    check(out[18] == 0 && !mixer.playing(once), "silence after the end, the voice is gone");

    const int loop = mixer.play(tone, 0.5f, kLoop);
    mixer.mix(out.data(), 12);
    check(out[16] == 500 && mixer.playing(loop), "a loop starts again, at half the volume");
    mixer.stop(loop);

    const int stream = mixer.open_stream(44100, 2, 1.0f);
    mixer.push(stream, {10, 20, 30, 40});
    mixer.mix(out.data(), 4);
    check(out[0] == 10 && out[1] == 20 && out[2] == 30 && out[4] == 0, "a stream plays what came, then waits");
    mixer.push(stream, {50, 60});
    mixer.mix(out.data(), 1);
    check(out[0] == 50 && out[1] == 60, "and goes on with what comes later");
    mixer.stop(stream);

    const int first = mixer.play(tone, 1.0f, kLoop);
    mixer.mix(out.data(), 1);
    mixer.hold();
    mixer.mix(out.data(), 4);
    check(out[0] == 0 && out[6] == 0 && mixer.playing(first), "a held voice is silent and stays");
    const int beside = mixer.play(tone, 1.0f, kLoop);
    mixer.mix(out.data(), 1);
    check(out[0] == 1000, "one begun afterwards plays");
    mixer.stop(beside);
    mixer.resume();
    mixer.mix(out.data(), 1);
    check(out[0] == 1500, "it goes on where it was");
    mixer.hold();
    mixer.drop_held();
    check(!mixer.playing(first) && !mixer.voices(), "dropped");
}

RE_TEST(wave_rejects_damaged_files) {
    for (const std::string& text : {std::string(""), std::string("RIFF"), std::string("RIFF\4\0\0\0WAVE", 12)}) {
        bool thrown = false;
        try {
            fl::decode_wave({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
        } catch (const std::exception&) {
            thrown = true;
        }
        check(thrown, "an exception, not a read outside the data");
    }
}

RE_TEST(settings_keep_what_they_do_not_know) {
    fl::IniFile ini("; mine\r\n[display]\r\nwidth = 1600\r\ncolour = blue\r\n[other]\r\nx=1\r\n");
    fl::Settings s = fl::read_settings(ini);
    check(s.width == 1600 && s.height == 720 && !s.borderless && s.skip_intro, "values and defaults");
    ini.write("Display", "Width", "1920");
    ini.write("display", "window", "borderless");
    ini.write("game", "skip_intro", "0");
    s = fl::read_settings(fl::IniFile(ini.text()));
    check(s.width == 1920 && s.borderless && !s.skip_intro, "written values come back");
    check(ini.text().find("; mine") == 0 && ini.text().find("colour = blue") != std::string::npos &&
              ini.text().find("x=1") != std::string::npos,
          "unknown lines stay");
    check(fl::read_settings(fl::IniFile("[audio]\nmusic = loud\nsound = 900\n")).music_volume == 70,
          "nonsense is the default");
}

// Every sound of the game decodes; the lengths follow the chunks of the files.
RE_TEST_DATA(data_all_sounds_decode) {
    const fl::Install install = fl::open_install(game_dir);
    int total = 0, bad = 0;
    long long frames = 0, channels = 0, rates = 0;
    for (const std::string& path : fl::list_files(fl::resolve(install.data_dir, "audio"))) {
        if (fl::extension(path) != ".wav") continue;
        ++total;
        try {
            const fl::Clip clip = load(path);
            if (!clip.frames()) ++bad;
            frames += static_cast<long long>(clip.frames());
            channels += clip.channels;
            rates += clip.rate;
        } catch (const std::exception& error) {
            std::printf("     %s: %s\n", path.c_str(), error.what());
            ++bad;
        }
    }
    std::printf("     %d of %d sounds, sums: %lld frames, %lld channels, %lld Hz\n", total - bad, total, frames,
                channels, rates);
    check(total > 1500 && bad == 0, "all sounds");
    const fl::Clip rollover = load(fl::resolve(install.data_dir, "audio/sounds/ui/ui_rollover.wav"));
    check(rollover.rate == 22050 && rollover.channels == 1 && rollover.frames() == 4337, "cut to the length of fact");
}

// The three films of the start, read to their end.
RE_TEST_DATA(data_films_decode) {
    const fl::Install install = fl::open_install(game_dir);
    // What ffmpeg 7.1.1 decodes from the files. Their headers promise about 6 seconds more for the two logos. Windows
    // fills gaps between pictures of the second film, ffmpeg does not: between 450 and 487.
    static constexpr struct {
        const char* name;
        int width;
        double seconds;
        int fewest, most;
    } kFilms[] = {{"movies/mgs_logo_final.wmv", 640, 10.08, 300, 304},
                  {"movies/da_logo_final.wmv", 720, 16.25, 450, 490},
                  {"movies/fl_intro.wmv", 720, 227.23, 6600, 6616}};
    for (const auto& film : kFilms) {
        std::string why;
        const auto movie = fl::Movie::open(fl::resolve(install.data_dir, film.name), why);
        if (!movie) {
            std::printf("     no film: %s\n", why.c_str());
#ifdef FREELANCER_LIBAV
            check(false, "the FFmpeg libraries open the film");
#endif
            return;  // a Windows without the Media Player, or a build without a decoder
        }
        fl::Image picture;
        std::vector<std::int16_t> sound;
        size_t samples = 0;
        movie->advance(0, picture, sound);
        // Without this lead a slow frame leaves the device without sound, and picture and sound drift apart.
        check(sound.size() >= static_cast<size_t>(movie->sound_rate()) * static_cast<size_t>(movie->sound_channels()),
              "a second of sound is ahead of the picture");
        samples = sound.size();
        double at = 0.5;
        for (bool more = true; more && at < film.seconds + 10; at += 0.5) {
            sound.clear();
            more = movie->advance(at, picture, sound);
            samples += sound.size();
        }
        const double heard = static_cast<double>(samples) / movie->sound_channels() / movie->sound_rate();
        std::printf("     %s: %d pictures, %.2f s of sound\n", film.name, movie->frames_read(), heard);
        check(movie->width() == film.width && picture.width == film.width && picture.height == 480, "size");
        check(movie->frames_read() >= film.fewest && movie->frames_read() <= film.most, "all pictures");
        check(std::abs(heard - film.seconds) < 1.0, "all of the sound");
    }
}

#if defined(_WIN32) || defined(FREELANCER_LIBAV)
// The program on its real start path (app/play.cpp): films on, no window, the sound device muted by the background
// mode of the tests. Three seconds into the first film its sound must have gone through the mixer. Only half a second
// is asked for: on a busy machine the audio thread gets its turns late.
RE_TEST_DATA(data_program_start_plays_the_film_sound) {
    const std::string call = std::string("\"") + FREELANCER_EXE + "\" -data \"" + game_dir + "\" -skipintro 0 -after 3";
#ifdef _WIN32
    std::FILE* program = _popen(("\"" + call + "\"").c_str(), "r");
    const auto close = _pclose;
#else
    std::FILE* program = popen(call.c_str(), "r");
    const auto close = pclose;
#endif
    check(program != nullptr, "the program starts");
    if (!program) return;
    double handed = 0, mixed = 0;
    char line[512];
    while (std::fgets(line, sizeof line, program)) {
        std::printf("     %s", line);
        const std::string text = line;
        const std::string before = "film sound: ", between = " s handed over, ";
        const size_t middle = text.find(between);
        if (text.rfind(before, 0) != 0 || middle == std::string::npos) continue;
        handed = std::atof(text.c_str() + before.size());
        mixed = std::atof(text.c_str() + middle + between.size());
    }
    check(close(program) == 0, "and ends by itself");
    check(handed > 2.0 && mixed > 0.5, "the sound of the film is mixed");
}
#endif

// Films, menu, options, the game and back, only with keys and clicks.
RE_TEST_DATA(data_front_end_leads_through_the_menu) {
    fl::IniFile ini("[game]\nskip_intro = 0\n");
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    int films = 0;
    for (; front->screen() == fl::Screen::Film && films < 5; ++films) {
        front->frame(0.1, 640, 360);
        if (films == 2) {
            front->frame(40.0, 1280, 720);  // somewhere in the intro
            keep(*front, "film");
            front->frame(0.0, 640, 360);
        }
        front->key(re::kVkEscape);
    }
    check(films == kStartFilms && front->screen() == fl::Screen::Menu,
          "the films, each skipped by a key, then the menu");
    check(front->items().size() == 5 && front->items()[0].label == "NEUES SPIEL", "the labels of the game");

    check(front->selected() == 0, "new game is chosen");
    front->key(re::kVkDown);
    check(front->selected() == 3, "greyed entries are passed over");
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Options, "options");
    keep(*front, "options");
    front->frame(0.0, 640, 360);
    front->key(re::kVkDown);
    front->key(re::kVkDown);
    front->key(re::kVkDown);
    front->key(re::kVkDown);
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Menu, "Escape leads back");

    front->key(re::kVkF10);
    check(front->screen() == fl::Screen::Options, "F10 opens the options");
    front->key(re::kVkRight);  // window: windowed -> borderless
    check(front->settings_changed() && front->settings().borderless, "a change reaches the settings");
    check(ini.read("display", "window") == "borderless", "and the ini");
    front->key(re::kVkF10);

    front->frame(0.0, 640, 360);
    click_item(*front, 1, 640, 360);
    check(front->screen() == fl::Screen::Menu, "a greyed entry does nothing");
    click_item(*front, 0, 640, 360);
    check(front->screen() == fl::Screen::Space, "new game, by the mouse");
    play_prologue(*front);
    const int pictures = front->generation();
    front->key('2');
    check(front->generation() != pictures, "the second button leads to another room");
    keep(*front, "room");
    front->key(re::kVkReturn);  // the chosen button launches
    check(front->voyage()->docked().empty(), "the ship is in space");
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Menu, "back to the menu");
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Space, "and on with the flight");
    front->key(re::kVkEscape);
    front->key(re::kVkUp);
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Quit, "exit");
}

RE_TEST_DATA(data_front_end_skip_films_by_switch) {
    fl::IniFile ini("[game]\nskip_intro = 0\n");
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    check(front->screen() == fl::Screen::Menu, "-skipintro leads to the menu");
}

// A flight as the command line starts it: autopilot and time factor, a snapshot, Escape for the autopilot first.
RE_TEST_DATA(data_front_end_flies) {
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->frame(0.0, 640, 360);
    front->fly({"Li01_01_Base", "Li01_02_Base", 8});
    fl::Space& space = front->voyage()->space();
    for (int frame = 0; frame < 50; ++frame) front->frame(0.1, 640, 360);
    check(std::abs(space.time() - 40.0) < 0.1, "five seconds of pictures, eight times as much flight");
    check(space.current_order() != fl::Order::None, "the autopilot has given an order");
    keep(*front, "flight");
    std::vector<std::int16_t> heard(8820);
    mixer.mix(heard.data(), heard.size() / 2);  // the music of the menu has stopped
    check(std::any_of(heard.begin(), heard.end(), [](std::int16_t s) { return s != 0; }), "the flight is heard");
    front->key(re::kVkF5);
    const fl::Vec3 kept = space.ship().position;
    for (int frame = 0; frame < 20; ++frame) front->frame(0.1, 640, 360);
    front->key(re::kVkF9);
    check(fl::length(space.ship().position - kept) < 1.0f, "the snapshot brings the ship back");
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Space && space.current_order() == fl::Order::None, "Escape stops the order");
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Menu, "and then leads to the menu");
}

// The default: no film, straight into the menu, with its music and a picture that shows the entries.
RE_TEST_DATA(data_front_end_starts_in_the_menu) {
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    check(front->screen() == fl::Screen::Menu, "no switch, no ini: the menu");
    std::vector<std::int16_t> out(44100);
    mixer.mix(out.data(), 22050);
    size_t loud = 0;
    for (const std::int16_t s : out) loud += s != 0;
    check(loud > out.size() / 2, "the music plays");

    const fl::Scene scene = front->frame(0.0, 640, 360);
    const fl::Image with = fl::render_software(scene, 640, 360);
    fl::Scene bare = scene;
    bare.overlay.clear();
    const fl::Image without = fl::render_software(bare, 640, 360);
    size_t drawn = 0;
    for (size_t i = 0; i < with.pixels.size(); ++i) drawn += with.pixels[i] != without.pixels[i];
    check(drawn > with.pixels.size() / 20, "logo and entries lie over the scene");
}

// The settings screen: keys are bound by pressing them, the ini gets them, a key that another action had swaps, Escape
// leaves the old one, and the page with the mouse and the way back to the defaults.
RE_TEST_DATA(data_front_end_sets_the_keys) {
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->frame(0.0, 640, 360);
    front->key(re::kVkF10);
    check(front->screen() == fl::Screen::Options, "the settings open");
    for (int tab = 0; tab < 3; ++tab) front->key(re::kVkNext);  // video, audio, general, then the keys of the flight
    keep(*front, "keys-flight");
    front->key(re::kVkReturn);
    front->key('Q');
    check(ini.read("controls", "throttle_up") == "Q",
          "a key is bound by pressing it: " + ini.read("controls", "throttle_up"));
    front->key(re::kVkReturn);
    front->key('S');
    check(ini.read("controls", "throttle_up") == "S" && ini.read("controls", "throttle_down") == "Q",
          "S was the other throttle: the two swap");
    for (int row = 0; row < 10; ++row) front->key(re::kVkDown);  // the cruise
    front->key(re::kVkReturn);
    front->key(re::kVkShift);
    front->key('H');
    front->release(re::kVkShift);
    check(ini.read("controls", "cruise") == "Shift+H",
          "a modifier goes with the key: " + ini.read("controls", "cruise"));
    front->key(re::kVkReturn);
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Options && ini.read("controls", "cruise") == "Shift+H",
          "Escape keeps the key");
    for (int tab = 0; tab < 2; ++tab) front->key(re::kVkNext);  // the keys of the fight, then the rest
    keep(*front, "keys-other");
    for (int row = 0; row < 9; ++row) front->key(re::kVkDown);  // the mouse
    front->key(re::kVkRight);
    check(front->settings().mouse_sensitivity == 60 && ini.read("controls", "mouse_sensitivity") == "60",
          "the mouse sensitivity");
    front->key(re::kVkDown);  // the way back
    front->key(re::kVkReturn);
    check(ini.read("controls", "throttle_up") == "W" && ini.read("controls", "cruise") == "Shift+W",
          "back to the defaults");
    check(fl::read_bindings(ini).key(0) == 'W', "which the flight reads");
}

// "Load game" with a save point goes into the mission, not onto a base.
RE_TEST_DATA(data_front_end_loads_a_save_point) {
    const std::string save = "freelancer-test-point.fl";
    const fl::Install install = fl::open_install(game_dir);
    const std::string trigger = fl::load_mission(install, "M01a").triggers.front().nickname;
    {
        std::ofstream file(save, std::ios::binary);
        file << "[Player]\nmoney = 321\n[Story]\nmission = M01a\nresume = " << trigger << "\n";
    }
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_file(save);
    check(front->items()[1].enabled, "a save point is something to load");
    front->frame(0.0, 640, 360);
    click_item(*front, 1, 640, 360);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == 321, "the money is kept");
    check(front->voyage()->story() && front->voyage()->story()->saved() == trigger,
          "in the mission, at its save point");
    std::remove(save.c_str());
}

// Buys at the trader of Manhattan; a second start loads that game.
RE_TEST_DATA(data_front_end_trades_and_loads) {
    const std::string save = "freelancer-test-save.fl";
    std::remove(save.c_str());
    fl::IniFile ini;
    fl::Mixer mixer;
    int money = 0;
    {
        const auto front = front_end(game_dir, ini, mixer);
        front->skip_films();
        front->set_save_file(save);
        check(!front->items()[1].enabled, "nothing to load yet");
        front->key(re::kVkReturn);
        check(front->voyage()->player().money == 500, "the money of a new game");
        play_prologue(*front);
        for (int button = '2'; button <= '6' && front->voyage()->player().money == 500; ++button) {
            front->key(button);
            front->key(re::kVkAdd);
        }
        money = front->voyage()->player().money;
        check(money < 500, "one unit bought at the trader");
        keep(*front, "trader");
    }
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_file(save);
    check(front->items()[1].enabled, "there is a game to load");
    front->frame(0.0, 640, 360);
    click_item(*front, 1, 640, 360);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == money, "the money is kept");
    check(!front->voyage()->docked().empty() && !front->voyage()->player().cargo.empty(), "docked, with cargo");
    front->key('1');  // the first button of a room launches
    check(front->voyage()->docked().empty(), "not in space after the launch");
    std::remove(save.c_str());
}

// A card of our own, in the markup of the game's: a centred title, a bold heading, a name and an empty line.
RE_TEST(credits_take_their_lines_from_infocards) {
    fl::Texts texts;
    texts.infocards[fl::Credits::kFirstCard] =
        "<RDL><PUSH/><TRA data=\"25\" mask=\"25\" def=\"-26\"/><JUST loc=\"center\"/><TEXT>A Title</TEXT><PARA/>"
        "<TRA data=\"1\" mask=\"25\" def=\"-2\"/><JUST loc=\"left\"/><TEXT>Heading &amp; more</TEXT><PARA/>"
        "<TRA data=\"0\" mask=\"25\" def=\"-1\"/><TEXT>Somebody</TEXT><PARA/><TEXT></TEXT><PARA/><POP/></RDL>";
    fl::Credits credits(fl::Install{}, texts);
    const std::vector<fl::CardLine>& lines = credits.lines();
    check(lines.size() == 4, "one line for every paragraph: " + std::to_string(lines.size()));
    check(lines[0].text == "A Title" && lines[0].large && lines[0].bold && lines[0].centered, "the title");
    check(lines[1].text == "Heading & more" && lines[1].bold && !lines[1].large && !lines[1].centered, "a heading");
    check(lines[2].text == "Somebody" && !lines[2].bold && lines[3].text.empty(), "a name, then a gap");
    check(!credits.over(), "they have just begun");
    credits.advance(credits.seconds() - 0.1);
    check(!credits.over(), "the last line is still there");
    credits.advance(0.2);
    check(credits.over(), "and gone");
}

RE_TEST_DATA(data_credits_run_after_the_last_mission) {
    fl::IniFile ini("");
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    fl::FlightStart start;
    start.place = "Li01_01_Base";
    front->fly(start);
    win_the_last_mission(*front);
    check(front->screen() == fl::Screen::Credits && front->credits(), "the credits run after the last mission");
    check(front->credits()->lines().size() > 100, "with the names of the game");
    check(front->credits()->music() != nullptr, "and their music");
    for (int i = 0; i < 100; ++i) front->frame(0.1, 640, 360);
    check(!front->frame(0.0, 640, 360).overlay.empty(), "there is something to see");
    keep(*front, "credits");
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Space && !front->credits(), "a key ends them");
    check(!front->voyage()->docked().empty() && !front->voyage()->story(), "on the base, in free play");
    front->frame(0.1, 640, 360);
    check(front->screen() == fl::Screen::Space, "and they do not come again");
}
