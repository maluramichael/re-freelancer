#include "play.h"

#include <cstdio>
#include <string>

#include "audio/output.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "core/clock.h"
#include "data/install.h"
#include "display.h"
#include "game/front_end.h"
#include "game/voyage.h"
#include "platform/text.h"
#include "re/background.h"
#include "render/soft_renderer.h"

namespace fl {
namespace {

constexpr char kFont[] = "Agency FB";  // what DATA/FONTS/fonts.ini asks for

Image text_picture(const std::string& utf8, int height) {
    return render_text(utf8, height, kFont);
}

void show(Display& display, FrontEnd& front, int& generation, double seconds) {
    int width = 0, height = 0;
    if (!display.drawing_area(width, height)) return;
    const Scene scene = front.frame(seconds, width, height);
    if (front.generation() != generation) display.forget_textures();
    generation = front.generation();
    display.draw(scene, width, height);
}

void hand_over(FrontEnd& front, const Event& event) {
    if (event.type == Event::Type::Key) front.key(event.key);
    if (event.type == Event::Type::Move) front.move(event.x, event.y);
    if (event.type == Event::Type::Click) front.click(event.x, event.y);
    if (event.type == Event::Type::Release) front.release(event.key);
    if (event.type == Event::Type::Up) front.button_up();
    if (event.type == Event::Type::Blur) front.blur();
}

// For logs and the start test: what the player sees now.
void report(Screen screen) {
    static constexpr const char* kNames[] = {"film", "menu", "options", "space", "quit"};
    std::printf("screen: %s\n", kNames[static_cast<int>(screen)]);
    std::fflush(stdout);
}

// Does the command line ask for a flight instead of the menu?
bool flies(const PlayOptions& options) {
    return !options.flight.place.empty() || !options.flight.autopilot.empty();
}

// What -skipintro says about the films, over the ini.
void choose_films(FrontEnd& front, const PlayOptions& options) {
    if (options.skip_films) front.skip_films();
    if (options.play_films) front.play_films();
}

// -after without -shot: an unattended run ends by itself.
bool time_is_up(const PlayOptions& options, std::uint32_t start) {
    return options.after > 0 && (ticks() - start) / 1000.0 >= options.after;
}

int run(const PlayOptions& options, const Install& install) {
    const bool background = re::background_mode(kBackgroundVariable);
    // Unattended runs neither read nor write the ini (playbook section 10).
    const std::string ini_path = options.program + "/freelancer.ini";
    IniFile ini = background ? IniFile() : load_ini(ini_path);
    Mixer mixer;
    const AudioOutput output(mixer);
    Settings shown = read_settings(ini);
    const bool software = options.renderer == "gdi" || (options.renderer.empty() && shown.gdi);
    Display display(shown.width, shown.height, background, software);
    display.window().set_mode(shown.borderless, shown.width, shown.height);
    int generation = 0;
    FrontEnd front(install, ini, mixer, text_picture);
    // An unattended run does not touch the player's save either.
    if (!background) front.set_save_file(options.program + "/autosave.fl");
    choose_films(front, options);
    if (flies(options)) front.fly(options.flight);

    const std::uint32_t start = ticks();
    std::uint32_t last = start;
    Screen reported = front.screen();
    report(reported);
    std::string docked;
    while (display.window().pump() && front.screen() != Screen::Quit && !time_is_up(options, start)) {
        for (const Event& event : display.window().take_events()) hand_over(front, event);
        const std::uint32_t now = ticks();
        show(display, front, generation, (now - last) / 1000.0);
        last = now;
        const Settings& settings = front.settings();
        if (settings.borderless != shown.borderless || settings.width != shown.width || settings.height != shown.height)
            display.window().set_mode(settings.borderless, settings.width, settings.height);
        shown = settings;
        if (front.screen() != reported) report(reported = front.screen());
        // The base the player is at, for logs and tools/prove.ps1.
        if (front.voyage() && front.voyage()->docked() != docked) {
            docked = front.voyage()->docked();
            std::printf("docked: %s\n", docked.empty() ? "-" : docked.c_str());
            std::fflush(stdout);
        }
        pause(5);
    }
    front.skip_films();  // one that still runs reports its sound
    if (front.settings_changed() && !background && !save_ini(ini_path, ini))
        std::printf("cannot write %s\n", ini_path.c_str());
    return 0;
}

int shoot(const PlayOptions& options, const Install& install) {
    IniFile ini;
    Mixer mixer;
    FrontEnd front(install, ini, mixer, text_picture);
    front.skip_films();  // a picture of the menu, or of a flight after `after` seconds
    if (flies(options)) {
        front.fly(options.flight);
        for (int step = 0; step * 0.1 < options.after; ++step) front.voyage()->advance(0.1);
    }
    write_bmp(options.shot, render_software(front.frame(0.0, 1920, 1080), 1920, 1080));
    return 0;
}

}  // namespace

int play(const PlayOptions& options) {
    const Install install = open_install(options.game);
    return options.shot.empty() ? run(options, install) : shoot(options, install);
}

}  // namespace fl
