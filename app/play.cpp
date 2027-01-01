#include "play.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "audio/output.h"
#include "campaign.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "display.h"
#include "game/front_end.h"
#include "game/voyage.h"
#include "pacing.h"
#include "platform/text.h"
#include "player_files.h"
#include "re/background.h"
#include "re/clock.h"
#include "re/user_dir.h"
#include "render/soft_renderer.h"
#include "showcase.h"
#include "start.h"
#include "stop_signal.h"

namespace fl {
namespace {

constexpr char kFont[] = "Agency FB";  // what DATA/FONTS/fonts.ini asks for

Image text_picture(const std::string& utf8, int height) {
    return render_text(utf8, height, kFont);
}

void show(Display& display, FrontEnd& front, int& generation, double seconds) {
    int width = 0, height = 0;
    if (!display.drawing_area(width, height)) return;
    if (front.voyage()) front.voyage()->play_passages(true);  // somebody watches: a jump takes its time
    Scene scene = front.frame(seconds, width, height);
    if (front.generation() != generation) display.forget_textures();
    generation = front.generation();
    display.performance().set_level(front.settings().performance_display);
    display.performance().set_corner(front.settings().performance_corner);
    display.set_half_resolution(front.settings().half_resolution);
    display.draw(std::move(scene), width, height);
}

void hand_over(FrontEnd& front, const Event& event) {
    if (event.type == Event::Type::Key) front.key(event.key);
    if (event.type == Event::Type::Move) front.move(event.x, event.y);
    if (event.type == Event::Type::Click) front.click(event.x, event.y);
    if (event.type == Event::Type::Release) front.release(event.key);
    if (event.type == Event::Type::Up) front.button_up();
    if (event.type == Event::Type::Blur) front.blur();
}

const char* screen_name(Screen screen) {
    static constexpr const char* kNames[] = {"film",    "menu",  "options", "space",  "quit",
                                             "credits", "saves", "pause",   "confirm"};
    return kNames[static_cast<int>(screen)];
}

// For logs and the start test: what the player sees now.
void report(Screen screen) {
    std::printf("screen: %s\n", screen_name(screen));
    std::fflush(stdout);
}

// Does the command line ask for a flight instead of the menu?
bool flies(const PlayOptions& options) {
    return !options.flight.place.empty() || !options.flight.autopilot.empty() || !options.flight.from_mission.empty();
}

// What -skipintro says about the films, over the ini.
void choose_films(FrontEnd& front, const PlayOptions& options) {
    if (options.skip_films) front.skip_films();
    if (options.play_films) front.play_films();
}

// Thrown out of the story pilot when the window is closed.
struct Closed {};

// And when a signal asks for the end.
struct Stopped {};

void stop_on_signal() {
    if (stop_signal() != 0) throw Stopped{};
}

// A new game at the start of the story, for the story pilot.
void begin_story(FrontEnd& front) {
    FlightStart start;
    start.mission = "M01a";
    front.fly(start);
    report(front.screen());
}

// The pilot plays up to that mission and says how each went. Returns the exit code: 0 if every mission succeeded.
int tell_story(const PlayOptions& options, const Install& install, FrontEnd& front, fltest::Autopilot& pilot) {
    bool ok = false;
    try {
        ok = fltest::play_story(install, pilot, options.story,
                                [](const std::string& mission, const fltest::Verdict& verdict) {
                                    std::printf("mission %s: %s (%s)\n", mission.c_str(),
                                                verdict.ok ? "success" : "FAILED", verdict.what.c_str());
                                    std::fflush(stdout);
                                });
    } catch (const Closed&) {
        std::printf("story: the window was closed\n");
    } catch (const Stopped&) {
        std::printf("story: ended by signal %d\n", stop_signal());
    }
    // Every mission flown may have succeeded and the story still have ended before that one.
    const std::vector<std::string>& done = front.voyage()->player().done;
    ok = ok && std::find(done.begin(), done.end(), options.story) != done.end();
    std::printf("story: %s\n", ok ? "success" : "FAILED");
    std::fflush(stdout);
    return ok ? 0 : 1;
}

// -showcase-record: -story in a hidden window without a sound device, filmed. Its settings are the game's defaults, not
// those of whoever records.
int record_story(const PlayOptions& options, const Install& install) {
    IniFile ini;
    ini.write("audio", "sfx_volume", "40");  // at full volume many sounds at once clip
    if (options.nomusic) ini.write("audio", "music_volume", "0");
    Mixer mixer;
    if (options.speed > 1) mixer.run_ahead();
    constexpr bool kUnseen = true;
    Display display(1280, 720, kUnseen, options.renderer == "gdi");
    FrontEnd front(install, ini, mixer, text_picture);
    front.allow_menu(false);
    begin_story(front);
    fltest::Autopilot pilot(*front.voyage());
    pilot.shown = [&display] {
        stop_on_signal();
        display.window().pump();
        display.window().take_events();
    };
    Showcase video({options.record, options.speed, display, front, mixer, text_picture});
    const int result = tell_story(options, install, front, pilot);
    video.finish(stop_signal() == 0);
    return result;
}

// -story: a new game that the story pilot plays. It steps the voyage itself, a tenth of a second a step; the window
// shows what it does, at most `time factor` times as fast as a player would see it. What is typed or clicked there is
// not heard.
int play_by_itself(const PlayOptions& options, const Install& install, Display& display, FrontEnd& front) {
    begin_story(front);
    fltest::Autopilot pilot(*front.voyage());
    display.performance().set_allowed(false);  // not part of a run that the story pilot plays
    const int factor = options.flight.time_factor > 0 ? options.flight.time_factor : 1;
    int generation = 0;
    Pacing pacing(re::tick_ms());
    pilot.shown = [&] {
        stop_on_signal();
        if (!display.window().pump()) throw Closed{};
        display.window().take_events();
        const std::uint32_t now = re::tick_ms();
        const std::uint32_t pause = pacing.pause(now, 100.0 / factor);
        if (pacing.picture_due(now)) {
            show(display, front, generation, 0.0);
            pacing.pictured(now, re::tick_ms());
        }
        if (pause) re::sleep_ms(pause);
    };
    return tell_story(options, install, front, pilot);
}

// -after without -shot: an unattended run ends by itself.
bool time_is_up(const PlayOptions& options, std::uint32_t start) {
    return options.after > 0 && (re::tick_ms() - start) / 1000.0 >= options.after;
}

// The window takes the size and frame the options have now.
void follow_settings(Window& window, const Settings& settings, Settings& shown) {
    if (settings.borderless != shown.borderless || settings.width != shown.width || settings.height != shown.height)
        window.set_mode(settings.borderless, settings.width, settings.height);
    shown = settings;
}

// The base the player is at, for logs and tools/prove.py.
void report_docked(FrontEnd& front, std::string& docked) {
    if (!front.voyage() || front.voyage()->docked() == docked) return;
    docked = front.voyage()->docked();
    std::printf("docked: %s\n", docked.empty() ? "-" : docked.c_str());
    std::fflush(stdout);
}

void log_sound(const LogSink& log, const AudioOutput& output) {
    if (!output.ready()) tell(log, "no sound card: silent");
}

void log_window(const LogSink& log, const Settings& settings) {
    tell(log, "start: window " + std::to_string(settings.width) + "x" + std::to_string(settings.height) +
                  (settings.borderless ? " borderless" : " windowed"));
}

// The player's own game: until the window is closed, Quit is chosen, -after has passed or a signal asks for the end.
void play_in_window(const PlayOptions& options, Display& display, FrontEnd& front, Settings& shown) {
    const std::uint32_t start = re::tick_ms();
    std::uint32_t last = start;
    int generation = 0;
    Screen reported = front.screen();
    tell(options.log, std::string("first screen: ") + screen_name(reported));
    report(reported);
    std::string docked;
    while (display.window().pump_with_close_query() && front.screen() != Screen::Quit && !time_is_up(options, start) &&
           stop_signal() == 0) {
        for (const Event& event : display.window().take_events()) hand_over(front, event);
        const std::uint32_t now = re::tick_ms();
        show(display, front, generation, (now - last) / 1000.0);
        last = now;
        follow_settings(display.window(), front.settings(), shown);
        if (front.screen() != reported) report(reported = front.screen());
        report_docked(front, docked);
        re::sleep_ms(5);
    }
}

int run(const PlayOptions& options, const Install& install) {
    const bool background = re::background_mode(kBackgroundVariable);
    // Unattended runs neither read nor write the ini (playbook section 10).
    const std::string ini_path = re::data_file(kAppId, options.program, "freelancer.ini");
    tell(options.log, "start: settings");
    IniFile ini = background ? IniFile() : load_ini(ini_path);
    Settings shown = read_settings(ini);
    tell(options.log, "start: sound");
    Mixer mixer;
    const AudioOutput output(mixer);
    log_sound(options.log, output);
    const bool software = options.renderer == "gdi" || (options.renderer.empty() && shown.gdi);
    log_window(options.log, shown);
    Display display(shown.width, shown.height, background, software);
    display.window().set_mode(shown.borderless, shown.width, shown.height);
    tell(options.log, "renderer: " + display.renderer());
    tell(options.log, "start: menu");
    FrontEnd front(install, ini, mixer, text_picture);
    // Unattended, the options stay shut.
    front.allow_menu(!background);
    // An unattended run does not touch the player's save either, nor does a game that plays itself.
    if (!background && options.story.empty()) front.set_save_folder(player_path(options.program, "saves"));
    choose_films(front, options);
    if (!options.story.empty()) return play_by_itself(options, install, display, front);
    if (!background) display.window().set_close_query([&front] { return front.request_quit(); });
    front.allow_traffic(!background);
    if (flies(options)) front.fly(options.flight);

    play_in_window(options, display, front, shown);
    front.skip_films();  // one that still runs reports its sound
    if (front.settings_changed() && !background) {
        const std::string path = player_path(options.program, "freelancer.ini");
        if (!save_ini(path, ini)) std::printf("cannot write %s\n", path.c_str());
    }
    return 0;
}

int shoot(const PlayOptions& options, const Install& install) {
    IniFile ini;
    Mixer mixer;
    FrontEnd front(install, ini, mixer, text_picture);
    front.skip_films();  // a picture of the menu, or of a flight after `after` seconds
    front.allow_traffic(true);
    if (flies(options)) {
        front.fly(options.flight);
        for (int step = 0; step * 0.1 < options.after; ++step) front.voyage()->advance(0.1);
    }
    write_bmp(options.shot, render_software(front.frame(0.0, 1920, 1080), 1920, 1080));
    return 0;
}

}  // namespace

int play(const PlayOptions& options) {
    const Install install = open_game(options.game, options.log);
    if (!options.shot.empty() && options.record.empty()) return shoot(options, install);
    watch_stop_signals();
    const int result = options.record.empty() ? run(options, install) : record_story(options, install);
    return stop_signal() == 0 ? result : 128 + stop_signal();  // as a shell reports a program that a signal ended
}

}  // namespace fl
