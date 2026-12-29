// The performance display (re/perf.h of anvil): off by default, a picture over the scene for the window, Ctrl+F11.
#include <cstddef>

#include "audio/mixer.h"
#include "config/settings.h"
#include "data/install.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/performance_overlay.h"
#include "render/soft_renderer.h"

namespace {

using re::test::check;

constexpr int kControl = 0x11, kF10 = 0x79, kF11 = 0x7A;

}  // namespace

RE_TEST(performance_settings_are_off_by_default) {
    const fl::Settings none = fl::read_settings(fl::IniFile());
    check(none.performance_display == re::perf::Level::Off, "off without an ini");
    check(none.performance_corner == re::perf::Corner::TopRight, "in the top right corner");
    const fl::Settings set =
        fl::read_settings(fl::IniFile("[display]\nperformance_display = detailed\nperformance_corner = bottom_left\n"));
    check(set.performance_display == re::perf::Level::Detailed, "the level of the ini");
    check(set.performance_corner == re::perf::Corner::BottomLeft, "and its corner");
}

RE_TEST(performance_display_lies_over_the_scene_only_when_allowed) {
    fl::PerformanceOverlay overlay;
    fl::Scene scene;
    overlay.add_to(scene, 1920, 1080);
    check(scene.overlay.empty(), "off: the scene is as it was");

    overlay.display().set_level(re::perf::Level::Detailed);
    overlay.display().set_allowed(false);  // test runs, recordings, the story pilot
    overlay.add_to(scene, 1920, 1080);
    check(scene.overlay.empty(), "not allowed: nothing, whatever the ini says");
    constexpr bool kControlHeld = true;
    check(!overlay.display().key(kF11, kControlHeld), "and the key does nothing");

    overlay.display().set_allowed(true);
    overlay.add_to(scene, 1920, 1080);
    check(scene.overlay.size() == 1 && scene.overlay[0].texture, "allowed: one picture");
    if (scene.overlay.size() != 1) return;
    const fl::Quad& quad = scene.overlay[0];
    check(quad.right > 0.98f && quad.left > 0.5f, "in the top right corner");
    check(quad.top > 0.045f && quad.top < 0.08f, "below the clock of the HUD");
    const fl::Image drawn = fl::render_software(scene, 1920, 1080);
    std::size_t lit = 0, outside = 0;
    for (int y = 0; y < 1080; ++y)
        for (int x = 0; x < 1920; ++x) {
            const bool changed = drawn.pixels[static_cast<std::size_t>(y) * 1920 + x] != scene.background;
            const bool inside =
                static_cast<float>(x) >= quad.left * 1920 - 1 && static_cast<float>(y) <= quad.bottom * 1080;
            lit += changed;
            outside += changed && !inside;
        }
    check(lit > 100 && outside == 0, "its letters show, and nothing else changes");
}

// In the menu and in the game: the key cycles the levels and writes the ini, the game does not get it.
RE_TEST_DATA(data_ctrl_f11_cycles_the_performance_display) {
    fl::IniFile ini;
    fl::Mixer mixer;
    fl::FrontEnd front(fl::open_install(game_dir), ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    const auto press = [&] {
        front.key(kControl);
        front.key(kF11);
        front.release(kF11);
        front.release(kControl);
    };
    front.key(kF11);
    check(front.settings().performance_display == re::perf::Level::Off, "F11 alone is not the key");
    press();
    check(front.settings().performance_display == re::perf::Level::Small && front.settings_changed(), "small");
    check(ini.read("display", "performance_display") == "small", "kept in the ini");
    press();
    front.key(kF10);
    check(front.screen() == fl::Screen::Options, "options");
    press();
    check(front.options().value("performance_display") == 0 && ini.read("display", "performance_display") == "off",
          "off again, also on the open settings screen");
    check(front.screen() == fl::Screen::Options, "which stays open");
}
