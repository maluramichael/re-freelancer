#include "play.h"

#include <cstdio>

#ifdef _WIN32
#include <memory>

#include "audio/output.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "data/install.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "platform/window.h"
#include "re/background.h"
#include "render/d3d9_renderer.h"
#include "render/soft_renderer.h"
#include "viewer.h"
#endif

namespace fl {

#ifdef _WIN32
namespace {

constexpr char kFont[] = "Agency FB";  // what DATA/FONTS/fonts.ini asks for

Image text_picture(const std::string& utf8, int height) {
    return render_text(utf8, height, kFont);
}

struct Display {
    Window window;
    std::unique_ptr<D3d9Renderer> d3d9;
    int generation = 0;

    Display(const Settings& settings, bool background, const std::string& renderer)
        : window("re-freelancer", settings.width, settings.height, background) {
        if (renderer != "gdi" && !(renderer.empty() && settings.gdi)) {
            std::string why;
            d3d9 = D3d9Renderer::create(window.handle(), why);
            if (!d3d9) std::printf("drawing with GDI: %s\n", why.c_str());
        }
        window.set_mode(settings.borderless, settings.width, settings.height);
    }

    void show(FrontEnd& front, double seconds) {
        int width = 0, height = 0;
        window.client_size(width, height);
        if (width <= 0 || height <= 0) return;  // minimised
        const Scene scene = front.frame(seconds, width, height);
        if (front.generation() != generation && d3d9) d3d9->forget_textures();
        generation = front.generation();
        if (d3d9)
            d3d9->draw(scene, width, height);
        else
            window.present(render_software(scene, width, height));
    }
};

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

int run(const PlayOptions& options, const Install& install) {
    const bool background = re::background_mode("FREELANCER_BACKGROUND");
    // Unattended runs neither read nor write the ini (playbook section 10).
    const std::string ini_path = options.program + "/freelancer.ini";
    IniFile ini = background ? IniFile() : load_ini(ini_path);
    Mixer mixer;
    const std::unique_ptr<AudioOutput> output(background ? nullptr : new AudioOutput(mixer));
    Settings shown = read_settings(ini);
    Display display(shown, background, options.renderer);
    FrontEnd front(install, ini, mixer, text_picture);
    // An unattended run does not touch the player's save either.
    if (!background) front.set_save_file(options.program + "/autosave.fl");
    if (options.skip_films) front.skip_films();
    if (flies(options)) front.fly(options.flight);

    DWORD last = GetTickCount();
    Screen reported = front.screen();
    report(reported);
    while (display.window.pump() && front.screen() != Screen::Quit) {
        for (const Event& event : display.window.take_events()) hand_over(front, event);
        const DWORD now = GetTickCount();
        display.show(front, (now - last) / 1000.0);
        last = now;
        const Settings& settings = front.settings();
        if (settings.borderless != shown.borderless || settings.width != shown.width || settings.height != shown.height)
            display.window.set_mode(settings.borderless, settings.width, settings.height);
        shown = settings;
        if (front.screen() != reported) report(reported = front.screen());
        Sleep(5);
    }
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
#else
int play(const PlayOptions&) {
    std::printf("there is no window on this platform yet, use -shot with -system or -ship, or -check\n");
    return 1;
}
#endif

}  // namespace fl
