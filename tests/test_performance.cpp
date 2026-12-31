// The performance display (re/perf.h of anvil): off by default, a picture over the scene for the window, Ctrl+F11.
#include <chrono>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "data/install.h"
#include "game/front_end.h"
#include "game/voyage.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/performance_overlay.h"
#include "render/soft_renderer.h"

namespace {

using re::test::check;

}  // namespace

RE_TEST(performance_settings_are_off_by_default) {
    const fl::Settings none = fl::read_settings(fl::new_ini());
    check(none.performance_display == re::perf::Level::Off, "off without an ini");
    check(none.performance_corner == re::perf::Corner::TopRight, "in the top right corner");
    const fl::Settings set =
        fl::read_settings(fl::new_ini("[display]\nperformance_display = detailed\nperformance_corner = bottom_left\n"));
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
    check(!overlay.display().key(re::kVkF11, kControlHeld), "and the key does nothing");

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
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    fl::FrontEnd front(fl::open_install(game_dir), ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    const auto press = [&] {
        front.key(re::kVkControl);
        front.key(re::kVkF11);
        front.release(re::kVkF11);
        front.release(re::kVkControl);
    };
    front.key(re::kVkF11);
    check(front.settings().performance_display == re::perf::Level::Off, "F11 alone is not the key");
    press();
    check(front.settings().performance_display == re::perf::Level::Small && front.settings_changed(), "small");
    check(ini.get("display", "performance_display").value_or("") == "small", "kept in the ini");
    press();
    front.key(re::kVkF10);
    check(front.screen() == fl::Screen::Options, "options");
    press();
    check(front.options().value("performance_display") == 0 &&
              ini.get("display", "performance_display").value_or("") == "off",
          "off again, also on the open settings screen");
    check(front.screen() == fl::Screen::Options, "which stays open");
}

// Any number of threads draws the same picture, also with a cockpit and an overlay across the bands. In half
// resolution the overlay keeps every pixel.
RE_TEST(software_renderer_is_the_same_on_any_number_of_threads) {
    const std::vector<std::uint16_t> indices{0, 1, 2};
    const auto corner = [](float x, float y, float z) {
        fl::Vertex vertex;
        vertex.position = {x, y, z};
        vertex.normal = {0, 0, -1};
        return vertex;
    };
    const std::vector<fl::Vertex> far_one{corner(-1, -1, 0.5f), corner(0, 1, 0.5f), corner(1, -1, 0.5f)};
    const std::vector<fl::Vertex> near_one{corner(-1, 1, 0.8f), corner(1, 1, 0.8f), corner(0, -1, 0.8f)};
    fl::Scene scene;
    for (const auto* vertices : {&far_one, &near_one}) {
        fl::Draw draw;
        draw.vertices = vertices->data();
        draw.vertex_count = vertices->size();
        draw.indices = indices.data();
        draw.index_count = indices.size();
        draw.color = 0xFF000000u | static_cast<std::uint32_t>(scene.draws.size() + 1) * 0x304050u;
        draw.two_sided = true;
        scene.draws.push_back(draw);
    }
    scene.draws.back().front = true;  // over the first one, although farther by depth
    scene.overlay.push_back({0.1f, 0.3f, 0.2f, 0.7f, nullptr, 0xFFFFFFFFu});
    const fl::Image one = fl::render_software(scene, 90, 70, {1});
    check(fl::render_software(scene, 90, 70, {5}).pixels == one.pixels, "five threads");
    check(one.pixels[static_cast<std::size_t>(20) * 90 + 45] == fl::render_software(scene, 90, 70).pixels[20 * 90 + 45],
          "and one per core");
    const fl::Image half = fl::render_software(scene, 91, 71, {3, 2});
    check(half.pixels.size() == 91u * 71u, "an odd size stays whole");
    check(half.pixels[20 * 91 + 40] == half.pixels[21 * 91 + 41], "two by two pixels of the scene are one");
    check(half.pixels[35 * 91 + 8] != half.pixels[35 * 91 + 9], "the overlay starts at its own pixel");
}

// The number of the software renderer: the flight of `-autopilot Li01_02_Base` at 1280x720. With
// FREELANCER_PICTURES=<folder> its pictures are written there, to compare them before and after a change.
RE_TEST_DATA(data_software_renderer_flight_time) {
    re::IniFile ini = fl::new_ini();
    fl::Mixer mixer;
    fl::FrontEnd front(fl::open_install(game_dir), ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    front.fly({"", "Li01_02_Base"});
    const char* folder = std::getenv("FREELANCER_PICTURES");
    double total = 0, alone = 0, half = 0;
    constexpr int kShots = 4;
    for (int shot = 0; shot < kShots; ++shot) {
        for (int i = 0; i < 100; ++i) front.voyage()->advance(0.1);  // ten seconds on
        const fl::Scene scene = front.frame(0.0, 1280, 720);
        const auto before = std::chrono::steady_clock::now();
        const fl::Image picture = fl::render_software(scene, 1280, 720);
        const std::chrono::duration<double, std::milli> took = std::chrono::steady_clock::now() - before;
        total += took.count();
        const auto again = std::chrono::steady_clock::now();
        const fl::Image single = fl::render_software(scene, 1280, 720, {1});
        alone += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - again).count();
        check(single.pixels == picture.pixels, "one thread draws the same picture as several");
        const auto halved = std::chrono::steady_clock::now();
        const fl::Image coarse = fl::render_software(scene, 1280, 720, {0, 2});
        half += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - halved).count();
        check(coarse.width == 1280 && coarse.height == 720, "half resolution fills the whole window");
        if (folder) fl::write_bmp(std::string(folder) + "/half-" + std::to_string(shot) + ".bmp", coarse);
        std::size_t triangles = 0, backdrop = 0;
        for (const fl::Draw& draw : scene.draws) (draw.backdrop ? backdrop : triangles) += draw.index_count / 3;
        std::printf("     frame %d: %.1f ms, %zu draws, %zu + %zu sky triangles, %zu quads\n", shot, took.count(),
                    scene.draws.size(), triangles, backdrop, scene.overlay.size());
        if (folder) fl::write_bmp(std::string(folder) + "/flight-" + std::to_string(shot) + ".bmp", picture);
    }
    std::printf("     software renderer: %.1f ms per frame, %.1f per second, on one thread %.1f ms, half %.1f ms\n",
                total / kShots, 1000 * kShots / total, alone / kShots, half / kShots);
}
