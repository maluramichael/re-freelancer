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
#include "story_test.h"
#include "temp_folder.h"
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

void click_button(fl::FrontEnd& front, fl::SaveButton::Kind kind, int row = 0) {
    front.frame(0.0, 1280, 720);
    for (const fl::SaveButton& button : front.save_buttons()) {
        if (button.kind != kind || (kind == fl::SaveButton::Kind::Row && button.row != row)) continue;
        const int x = static_cast<int>((button.left + button.right) * 0.5f * 1280);
        const int y = static_cast<int>((button.top + button.bottom) * 0.5f * 720);
        front.move(x, y);
        front.click(x, y);
        return;
    }
    check(false, "the screen has that button");
}

// A save on a base, made at that many seconds after the first one of these tests.
void put_save(const std::string& path, const std::string& base, int money, int seconds) {
    fl::PlayerState player;
    player.base = base;
    player.money = money;
    player.time = 1'700'000'000 + seconds;
    check(fl::write_player(path, player), "written: " + path);
}

// Opens the list from the main menu.
void open_saves(fl::FrontEnd& front) {
    front.frame(0.0, 1280, 720);
    click_item(front, 1, 1280, 720);
    check(front.screen() == fl::Screen::Saves, "\"load game\" opens the list");
}

// Back into the main menu from a flight.
void leave_flight(fl::FrontEnd& front) {
    front.key(re::kVkEscape);
    check(front.screen() == fl::Screen::Menu, "the menu over the flight");
}

// The windows and scenes of the story that open in the room come before a launch: closes them all.
void hear_the_story_out(fl::FrontEnd& front) {
    for (int i = 0; i < 100; ++i) {
        const fl::Voyage& voyage = *front.voyage();
        if (voyage.film() || (voyage.story() && voyage.story()->paused())) front.key(re::kVkReturn);
        front.frame(0.1, 640, 360);
    }
}

// On Manhattan the button plays the scene in which the ship takes off. A key ends it, but not one still held.
void launch_by(fl::FrontEnd& front, int key) {
    hear_the_story_out(front);
    front.key(key);
    fl::Voyage& voyage = *front.voyage();
    check(voyage.film() && voyage.visit()->plays() == fl::Visit::Play::Launch, "the ship takes off");
    check(!voyage.docked().empty(), "in space before the scene is over");
    for (int i = 0; i < 10; ++i) front.frame(0.1, 640, 360);
    front.key(' ');
    check(voyage.docked().empty(), "not in space after the launch");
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

// F10, on to the tab Saves, and its row `id` chosen if it can be.
void open_saves_tab(fl::FrontEnd& front) {
    front.key(re::kVkF10);
    check(front.screen() == fl::Screen::Options, "F10 opens the options");
    const re::menu::Menu& menu = front.options();
    for (size_t i = 0; i < menu.tabs().size() && menu.tabs()[static_cast<size_t>(menu.tab())] != "saves"; ++i)
        front.key(re::kVkNext);
    check(menu.tabs()[static_cast<size_t>(menu.tab())] == "saves", "there is a tab Saves");
}

bool can_press(const fl::FrontEnd& front, const std::string& id) {
    for (const re::menu::Entry* row : front.options().rows())
        if (id == row->id) return front.options().enabled(*row);
    check(false, "the tab has the row " + id);
    return false;
}

void press_row(fl::FrontEnd& front, const std::string& id) {
    const re::menu::Menu& menu = front.options();
    check(can_press(front, id), id + " can be pressed");
    for (size_t i = 0; i < menu.rows().size() && id != menu.rows()[static_cast<size_t>(menu.row())]->id; ++i)
        front.key(re::kVkDown);
    front.key(re::kVkReturn);
}

// The saves made by hand in that folder.
std::vector<std::string> hand_saves(const std::string& folder) {
    std::vector<std::string> files;
    for (const fl::SaveSlot& slot : fl::list_saves(folder))
        if (!slot.autosave) files.push_back(slot.file);
    return files;
}

// On the planet Manhattan, with the ship and money of a new game.
std::unique_ptr<fl::FrontEnd> on_manhattan(const std::string& game, fl::IniFile& ini, fl::Mixer& mixer,
                                           const std::string& folder) {
    auto front = front_end(game, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    front->fly({});
    fl::Voyage& voyage = *front->voyage();
    voyage.set_player(fl::load_new_player(fl::open_install(game)));
    voyage.launch("Li01_01_Base");
    voyage.land("Li01_01_Base");
    hear_the_story_out(*front);
    return front;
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
    launch_by(*front, re::kVkReturn);  // the chosen button launches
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
    const std::string folder = empty_save_folder("front_loads_point");
    const fl::Install install = fl::open_install(game_dir);
    const std::string trigger = fl::load_mission(install, "M01a").triggers.front().nickname;
    {
        std::ofstream file(folder + "/autosave.fl", std::ios::binary);
        file << "[Player]\nmoney = 321\n[Story]\nmission = M01a\nresume = " << trigger << "\n";
    }
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    check(front->items()[1].enabled, "a save point is something to load");
    front->frame(0.0, 640, 360);
    click_item(*front, 1, 640, 360);
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == 321, "the money is kept");
    check(front->voyage()->story() && front->voyage()->story()->saved() == trigger,
          "in the mission, at its save point");
}

RE_TEST_DATA(data_front_end_lists_saves_and_loads_the_chosen_one) {
    const std::string folder = empty_save_folder("front_lists");
    put_save(folder + "/autosave.fl", "Li01_01_Base", 100, 0);
    put_save(folder + "/save-1.fl", "Li01_02_Base", 200, 10);
    put_save(folder + "/save-2.fl", "Li01_03_Base", 300, 20);
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    open_saves(*front);
    const fl::SaveList& list = front->save_list();
    check(list.slots.size() == 3 && list.slots[0].autosave, "the autosave first");
    check(list.slots[1].player.money == 300 && list.slots[2].player.money == 200, "then the newest");
    check(list.places[0] != "Li01_01_Base" && !list.places[0].empty(), "the name of the base: " + list.places[0]);
    keep(*front, "saves");

    front->key(re::kVkDown);
    front->key(re::kVkDown);
    check(list.row == 2, "down");
    front->key(re::kVkDown);
    check(list.row == 2, "not past the end");
    front->key(re::kVkPrior);
    check(list.row == 0, "page up");
    front->key(re::kVkNext);
    check(list.row == 2, "page down");
    front->key(re::kVkUp);
    front->key(re::kVkEscape);
    check(front->screen() == fl::Screen::Menu, "Escape goes back");
    open_saves(*front);
    check(list.row == 0, "it opens at the top");
    front->key(re::kVkDown);
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == 300, "Enter loads the chosen one");
    check(fl::same_name(front->voyage()->docked(), "Li01_03_Base"), "where it was saved");

    leave_flight(*front);
    open_saves(*front);
    click_button(*front, fl::SaveButton::Kind::Back);
    check(front->screen() == fl::Screen::Menu, "the mouse goes back");
    open_saves(*front);
    click_button(*front, fl::SaveButton::Kind::Row, 2);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == 200, "and loads with a click");
}

RE_TEST_DATA(data_front_end_loads_a_named_save) {
    const std::string folder = empty_save_folder("front_named");
    fl::PlayerState mine = fl::load_new_player(fl::open_install(game_dir));
    mine.money = 777;
    mine.base = "Li01_01_Base";
    const std::string named = fl::write_save(folder, mine, "Before the jump");
    const std::string before = fl::parse_player(fl::read_file(named)).description;
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    open_saves(*front);
    check(front->save_list().slots.at(0).description == "Before the jump", "listed by its description");
    keep(*front, "saves-named");
    front->key(re::kVkReturn);
    check(front->voyage()->player().money == 777 && !front->voyage()->docked().empty(), "loaded");

    front->voyage()->save();  // as at a launch or a landing
    const fl::PlayerState automatic = fl::parse_player(fl::read_file(folder + "/autosave.fl"));
    check(automatic.money == 777 && automatic.description.empty() && automatic.time > 0,
          "the autosave has its time and not the other one's words");
    check(before == fl::parse_player(fl::read_file(named)).description, "the named save stays");
    leave_flight(*front);
    open_saves(*front);
    check(front->save_list().slots.size() == 2 && front->save_list().slots[0].autosave, "both are listed");
}

RE_TEST_DATA(data_front_end_shows_an_autosave_of_an_older_version) {
    const std::string folder = empty_save_folder("front_older");
    const std::string older = folder.substr(0, folder.rfind('/') + 1) + "autosave.fl";
    put_save(older, "Li01_01_Base", 111, 0);
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    check(front->items()[1].enabled, "there is something to load");
    open_saves(*front);
    const fl::SaveList& list = front->save_list();
    check(list.slots.size() == 1 && list.slots[0].autosave && list.slots[0].file == older, "the old file");
    front->key(re::kVkDelete);
    check(!list.asks, "it is not deleted either");
    front->key(re::kVkReturn);
    check(front->voyage()->player().money == 111, "loaded");

    front->voyage()->save();
    leave_flight(*front);
    open_saves(*front);
    check(list.slots.size() == 1 && list.slots[0].file == folder + "/autosave.fl", "now the folder has its own");
    check(fl::parse_player(fl::read_file(older)).money == 111, "the old file stays as it was");
    std::remove(older.c_str());
}

RE_TEST_DATA(data_front_end_never_deletes_the_autosave) {
    const std::string folder = empty_save_folder("front_delete");
    const std::string automatic = folder + "/autosave.fl", own = folder + "/save-1.fl";
    put_save(automatic, "Li01_01_Base", 100, 0);
    put_save(own, "Li01_02_Base", 200, 10);
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = front_end(game_dir, ini, mixer);
    front->skip_films();
    front->set_save_folder(folder);
    open_saves(*front);
    const fl::SaveList& list = front->save_list();
    const auto there = [](const std::string& file) { return std::ifstream(file).good(); };
    for (const int key : {re::kVkDelete, re::kVkDelete, re::kVkBack, re::kVkBack}) front->key(key);
    check(!list.asks && list.slots.size() == 2 && there(automatic), "the autosave stays");

    front->key(re::kVkDown);
    front->key(re::kVkDelete);
    check(list.asks && there(own), "it asks first");
    keep(*front, "saves-delete");
    front->key(re::kVkEscape);
    check(!list.asks && front->screen() == fl::Screen::Saves && there(own), "Escape keeps it");
    front->key(re::kVkDelete);
    front->key(re::kVkDown);
    check(!list.asks && there(own), "so does any other key");
    front->key(re::kVkDelete);
    click_button(*front, fl::SaveButton::Kind::Row, 1);
    check(!list.asks && front->screen() == fl::Screen::Saves && there(own), "and a click");
    front->key(re::kVkDelete);
    front->key(re::kVkDelete);
    check(!there(own) && list.slots.size() == 1 && list.row == 0 && there(automatic), "the second press deletes");

    put_save(own, "Li01_02_Base", 200, 10);
    std::remove(automatic.c_str());
    front->key(re::kVkEscape);
    open_saves(*front);
    front->key(re::kVkDelete);
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Menu && !front->items()[1].enabled && front->selected() == 0,
          "with the last one gone there is nothing to load");
}

// Buys at the trader of Manhattan; a second start loads that game.
RE_TEST_DATA(data_front_end_trades_and_loads) {
    const std::string folder = empty_save_folder("front_trades");
    fl::IniFile ini;
    fl::Mixer mixer;
    int money = 0;
    {
        const auto front = front_end(game_dir, ini, mixer);
        front->skip_films();
        front->set_save_folder(folder);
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
    front->set_save_folder(folder);
    check(front->items()[1].enabled, "there is a game to load");
    front->frame(0.0, 640, 360);
    click_item(*front, 1, 640, 360);
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == money, "the money is kept");
    check(!front->voyage()->docked().empty() && !front->voyage()->player().cargo.empty(), "docked, with cargo");
    launch_by(*front, '1');  // the first button of a room launches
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

RE_TEST_DATA(data_front_end_saves_by_hand_on_a_base) {
    const std::string folder = empty_save_folder("front_by_hand");
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    open_saves_tab(*front);
    keep(*front, "saves-tab-base");
    check(hand_saves(folder).empty(), "none yet");
    press_row(*front, "save_game");
    keep(*front, "saves-tab-saved");
    press_row(*front, "save_game");
    const std::vector<std::string> files = hand_saves(folder);
    check(files.size() == 1, "one more file, and only one until the menu closes");
    const fl::PlayerState file = fl::parse_player(fl::read_file(files.at(0)));
    const fl::PlayerState& now = front->voyage()->player();
    check(file.money == now.money && file.ship == now.ship && file.base == now.base && file.done == now.done,
          "with the money, the ship, the base and the missions done");
    check(file.description.find("Manhattan") != std::string::npos && file.description.find(", ") != std::string::npos &&
              file.time > 0,
          "named by the place: " + file.description);

    front->key(re::kVkEscape);
    launch_by(*front, '1');
}

// A job cannot be taken beside a mission in the game; here it goes along with the player, to see that nothing is left out.
RE_TEST_DATA(data_front_end_hand_save_keeps_the_mission_and_the_job) {
    const std::string folder = empty_save_folder("front_mission_job");
    const fl::Install install = fl::open_install(game_dir);
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    fl::Voyage& voyage = *front->voyage();
    fl::PlayerState player = voyage.player();
    player.done = {"M01a", "M01b", "M02", "M03", "M04", "M05", "M06", "M07", "M08", "M09", "M10", "M11", "M12", "M13"};
    voyage.set_player(player);
    voyage.enter_room("Bar");
    check(voyage.accept_job(), "a job is taken");
    const fl::Bytes job = voyage.saved().job;
    voyage.begin_mission("M01b", &mixer);
    voyage.launch("Li01_01_Base");
    voyage.advance(fl::kTick * 1.5);
    const std::string trigger = voyage.story()->runner().mission().triggers.front().nickname;
    voyage.story()->act(fltest::called(fl::MissionActKind::Save, {trigger}));
    voyage.advance(fl::kTick * 1.5);
    voyage.land("Li01_01_Base");
    hear_the_story_out(*front);
    player = voyage.carried();
    player.job = job;
    voyage.set_player(player);

    open_saves_tab(*front);
    press_row(*front, "save_game");
    const fl::PlayerState expected = voyage.saved();
    const fl::PlayerState file = fl::parse_player(fl::read_file(hand_saves(folder).at(0)));
    check(file.mission == "M01b" && file.resume == trigger && !file.state.empty() && !file.job.empty(),
          "mission, save point, state and job are in it");
    check(file.mission == expected.mission && file.resume == expected.resume && file.state == expected.state &&
              file.job == expected.job,
          "as the voyage saves them");

    front->key(re::kVkEscape);
    leave_flight(*front);
    open_saves(*front);
    front->key(re::kVkDown);  // the autosave is first
    front->key(re::kVkReturn);
    const fl::Voyage& loaded = *front->voyage();
    check(loaded.story() && loaded.story()->name() == "M01b" && loaded.story()->saved() == trigger,
          "loading it goes on in the mission");
}

RE_TEST_DATA(data_front_end_does_not_save_in_flight) {
    const std::string folder = empty_save_folder("front_in_flight");
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    std::remove((folder + "/autosave.fl").c_str());
    fl::Voyage& voyage = *front->voyage();

    front->key('1');  // the ship takes off, in its scene
    check(voyage.film() && !voyage.docked().empty(), "a scene on the base");
    open_saves_tab(*front);
    check(!can_press(*front, "save_game"), "not while a scene plays");
    front->key(re::kVkEscape);

    voyage.launch("Li01_01_Base");
    check(voyage.docked().empty(), "in space");
    std::remove((folder + "/autosave.fl").c_str());
    open_saves_tab(*front);
    check(!can_press(*front, "save_game") && !can_press(*front, "load_game"), "neither saved nor anything to load");
    keep(*front, "saves-tab-flight");
    front->key(re::kVkReturn);
    check(fl::list_saves(folder).empty(), "nothing is written");
    front->key(re::kVkEscape);

    // A flight that keeps nothing, as after a jump of the teleporter: not on a base either.
    fl::FlightStart start;
    start.from_mission = "M02";
    front->fly(start);
    front->voyage()->land("Li01_01_Base");
    open_saves_tab(*front);
    check(!can_press(*front, "save_game"), "nothing is saved there");
}

RE_TEST_DATA(data_front_end_loads_what_it_saved_by_hand) {
    const std::string folder = empty_save_folder("front_hand_loads");
    fl::IniFile ini;
    fl::Mixer mixer;
    const auto front = on_manhattan(game_dir, ini, mixer, folder);
    const int money = front->voyage()->player().money;
    open_saves_tab(*front);
    press_row(*front, "save_game");
    front->key(re::kVkEscape);
    for (int button = '2'; button <= '6' && front->voyage()->player().money == money; ++button) {
        front->key(button);
        front->key(re::kVkAdd);
    }
    check(front->voyage()->player().money < money, "one unit bought at the trader");

    open_saves_tab(*front);
    press_row(*front, "load_game");
    check(front->screen() == fl::Screen::Saves, "the list of saves");
    front->key(re::kVkDown);  // the autosave is first
    front->key(re::kVkReturn);
    check(front->screen() == fl::Screen::Space && front->voyage()->player().money == money, "the money is the old one");
}
