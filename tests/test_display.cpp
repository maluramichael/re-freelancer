// Window and Direct3D 9, invisible: the window stays hidden and keys arrive as window messages (playbook section 22).
#ifdef _WIN32
#include <cstdio>
#include <string>

#include "assets/material.h"
#include "assets/model.h"
#include "audio/mixer.h"
#include "compare_pictures.h"
#include "config/settings.h"
#include "core/files.h"
#include "data/install.h"
#include "data/scenery.h"
#include "data/ships.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "platform/window.h"
#include "re/test.h"
#include "render/d3d9_renderer.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"
#include "transparency_case.h"

namespace {

using fl::test::Panel;
using fl::test::share_off;
using re::test::check;

constexpr bool kHidden = true;  // background mode
constexpr bool kBorderless = true;

// What a scene from the game data may differ by. Exact equality is out of reach with a perspective correct, bilinear
// picture: the card interpolates and filters with its own arithmetic (docs/architecture.md, "Two renderers"). The two
// levels come from sky layers added over each other, each one level off.
void check_nearly_equal(const fl::Image& card, const fl::Image& own) {
    const double any = share_off(card, own, 0), more = share_off(card, own, 1), far_off = share_off(card, own, 12);
    char text[120];
    std::snprintf(text, sizeof(text), "off at all %.3f %%, by more than 1 level %.4f %%, by more than 12 %.4f %%",
                  any * 100, more * 100, far_off * 100);
    check(any < 0.15 && more < 0.003 && far_off < 0.0001, text);
}

}  // namespace

RE_TEST(window_alt_enter_and_escape) {
    fl::Window window("test", 640, 480, kHidden);
    check(window.pump() && !IsWindowVisible(window.handle()), "the window stays hidden");
    int width = 0, height = 0;
    window.client_size(width, height);
    check(width == 640 && height == 480, "drawing area as asked");

    constexpr LPARAM kAlt = 1 << 29, kRepeat = 1 << 30;
    SendMessageA(window.handle(), WM_SYSKEYDOWN, VK_RETURN, kAlt);
    check(window.fullscreen(), "Alt+Enter switches to the full screen");
    SendMessageA(window.handle(), WM_SYSKEYDOWN, VK_RETURN, kAlt | kRepeat);
    check(window.fullscreen(), "a held key does not switch again");
    SendMessageA(window.handle(), WM_KEYDOWN, VK_RETURN, 0);
    check(window.fullscreen(), "Enter alone is a normal key");
    SendMessageA(window.handle(), WM_SYSKEYDOWN, VK_RETURN, kAlt);
    check(!window.fullscreen(), "and back to the window");
    check(GetForegroundWindow() != window.handle(), "never in the foreground");

    window.take_events();
    PostMessageA(window.handle(), WM_KEYDOWN, VK_ESCAPE, 0);
    PostMessageA(window.handle(), WM_KEYDOWN, VK_ESCAPE, kRepeat);
    PostMessageA(window.handle(), WM_LBUTTONDOWN, 0, MAKELPARAM(30, 40));
    check(window.pump(), "Escape is a key for the program, the window stays");
    const std::vector<fl::Event> events = window.take_events();
    check(events.size() == 2 && events[0].key == VK_ESCAPE, "one event for a held key");
    check(events.size() == 2 && events[1].type == fl::Event::Type::Click && events[1].x == 30 && events[1].y == 40,
          "a click with its place");
    // F10 is a system key to Windows; unhandled it would open the window menu instead of the options.
    window.take_events();
    SendMessageA(window.handle(), WM_SYSKEYDOWN, VK_F10, 0);
    const std::vector<fl::Event> system_key = window.take_events();
    check(system_key.size() == 1 && system_key[0].key == VK_F10, "F10 arrives as a key");
    SendMessageA(window.handle(), WM_SYSKEYUP, VK_F10, 0);
    const std::vector<fl::Event> up = window.take_events();
    check(up.size() == 1 && up[0].type == fl::Event::Type::Release, "and its release opens no window menu");
    SendMessageA(window.handle(), WM_RBUTTONDOWN, 0, MAKELPARAM(30, 40));
    SendMessageA(window.handle(), WM_RBUTTONUP, 0, MAKELPARAM(30, 40));
    const std::vector<fl::Event> right = window.take_events();
    check(right.size() == 2 && right[0].type == fl::Event::Type::Key && right[0].key == VK_RBUTTON &&
              right[1].type == fl::Event::Type::Release,
          "the right button is a held key: it fires");
    SendMessageA(window.handle(), WM_CLOSE, 0, 0);
    check(!window.pump(), "closing the window ends the program");
}

// What FRL-6604 must keep when anvil's window replaces ours: it keeps state, not the order of events.
RE_TEST(window_reports_a_lost_focus) {
    fl::Window window("test", 640, 480, kHidden);
    SendMessageA(window.handle(), WM_KEYDOWN, 'W', 0);
    window.take_events();
    SendMessageA(window.handle(), WM_KILLFOCUS, 0, 0);
    const std::vector<fl::Event> events = window.take_events();
    check(events.size() == 1 && events[0].type == fl::Event::Type::Blur,
          "one Blur, no Release for the key that is still held");
}

RE_TEST(window_reports_the_mouse_moving) {
    fl::Window window("test", 640, 480, kHidden);
    window.take_events();
    SendMessageA(window.handle(), WM_MOUSEMOVE, 0, MAKELPARAM(30, 40));
    SendMessageA(window.handle(), WM_MOUSEMOVE, 0, MAKELPARAM(-5, 400));  // left of the window, while captured
    const std::vector<fl::Event> events = window.take_events();
    check(events.size() == 2 && events[0].type == fl::Event::Type::Move && events[0].x == 30 && events[0].y == 40,
          "the first place");
    check(events.size() == 2 && events[1].type == fl::Event::Type::Move && events[1].x == -5 && events[1].y == 400,
          "the second place, negative too");
}

RE_TEST(window_reports_key_up_and_button_up) {
    fl::Window window("test", 640, 480, kHidden);
    window.take_events();
    SendMessageA(window.handle(), WM_KEYUP, 'W', 0);
    SendMessageA(window.handle(), WM_LBUTTONUP, 0, MAKELPARAM(30, 40));
    const std::vector<fl::Event> events = window.take_events();
    check(events.size() == 2 && events[0].type == fl::Event::Type::Release && events[0].key == 'W',
          "the key is let go");
    check(events.size() == 2 && events[1].type == fl::Event::Type::Up && events[1].x == 30 && events[1].y == 40,
          "the left button comes up at its place");
}

RE_TEST(window_keeps_the_order_of_events) {
    fl::Window window("test", 640, 480, kHidden);
    window.pump();
    window.take_events();
    PostMessageA(window.handle(), WM_KEYDOWN, 'W', 0);
    PostMessageA(window.handle(), WM_LBUTTONDOWN, 0, MAKELPARAM(1, 2));
    PostMessageA(window.handle(), WM_KEYUP, 'W', 0);
    PostMessageA(window.handle(), WM_LBUTTONUP, 0, MAKELPARAM(3, 4));
    window.pump();
    const std::vector<fl::Event> events = window.take_events();
    check(events.size() == 4 && events[0].type == fl::Event::Type::Key && events[1].type == fl::Event::Type::Click &&
              events[2].type == fl::Event::Type::Release && events[3].type == fl::Event::Type::Up,
          "out in the order they went in");
    check(window.take_events().empty(), "and only once");
}

RE_TEST(window_set_mode_gives_the_asked_size) {
    fl::Window window("test", 640, 480, kHidden);
    for (const auto& [asked_width, asked_height] : {std::pair<int, int>(800, 600), std::pair<int, int>(320, 240)}) {
        window.set_mode(!kBorderless, asked_width, asked_height);
        int width = 0, height = 0;
        window.client_size(width, height);
        check(width == asked_width && height == asked_height && !window.fullscreen(),
              "drawing area " + std::to_string(width) + " x " + std::to_string(height));
    }
}

RE_TEST(d3d9_draws_transparent_materials) {
    const fl::Window window("test", 256, 256, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (renderer) fl::test::check_transparency(renderer.get(), 1);
}

// What needs no arithmetic of the card's own is equal to the last bit: coverage with its top-left rule, corners between
// pixels, the depth test and a texture shown one texel to one pixel.
RE_TEST(d3d9_and_software_are_equal_where_they_can_be) {
    const fl::Window window("test", 256, 256, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    fl::Image checker{32, 32, {}};
    for (std::uint32_t i = 0; i < 32 * 32; ++i)
        checker.pixels.push_back((i + i / 32) % 2 ? 0xFF2060C0u : 0xFFE0A040u | i);
    const auto compare = [&](const std::string& what, const fl::Scene& scene) {
        fl::Image card;
        check(renderer->draw(scene, 256, 256, &card), what + ": drawn and read back");
        const double off = share_off(card, fl::render_software(scene, 256, 256), 0);
        check(off == 0, what + ": pixels off " + std::to_string(off * 100) + " %");
    };

    const Panel back({10, 10, 200, 200}, 0.75f), front({100.25f, 90.625f, 250.5f, 240.125f}, 0.25f),
        behind({50, 150, 150, 250}, 0.9f), shared({200, 10, 250, 90}, 0.75f), sliver({3.5f, 3.5f, 250.5f, 4.5f}, 0.1f);
    fl::Scene flat;
    for (const Panel* panel : {&back, &front, &behind, &shared, &sliver})
        flat.draws.push_back(panel->draw(0xFF000000u | static_cast<std::uint32_t>(flat.draws.size() + 1) * 0x2F4B13u));
    compare("flat triangles", flat);

    const Panel exact({16, 24, 48, 56}, 0.5f), tiled({64, 24, 192, 152}, 0.5f, 4);
    fl::Scene textured;
    textured.draws = {exact.draw(0xFFFFFFFFu, &checker), tiled.draw(0xFFFFFFFFu, &checker)};
    compare("textures one texel to one pixel", textured);

    fl::Scene faded = flat;
    faded.draws.push_back(tiled.draw(0xFFC0E0FFu, &checker));
    faded.draws.back().opacity = 0.3f;
    fl::Image card;
    check(renderer->draw(faded, 256, 256, &card), "half cloaked: drawn and read back");
    // How a card rounds when it mixes is its own business.
    check(share_off(card, fl::render_software(faded, 256, 256), 1) == 0, "half cloaked: at most one level off");
}

RE_TEST(d3d9_draws_what_glows_by_itself) {
    const fl::Window window("test", 256, 256, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    fl::Image checker{32, 32, {}};
    for (std::uint32_t i = 0; i < 32 * 32; ++i) checker.pixels.push_back(i % 2 ? 0xFF2060C0u : 0xFF604020u | i);
    const Panel lamp({130, 20, 250, 60}, 0.5f), windows({16, 24, 48, 56}, 0.5f);
    const fl::Scene scene = fl::test::glowing_scene(lamp, windows, checker);
    fl::Image card;
    check(renderer->draw(scene, 256, 256, &card), "drawn and read back");
    // A card may round between two texture stages.
    check(share_off(card, fl::render_software(scene, 256, 256), 1) == 0, "at most one level off");
    const auto at = [&card](size_t x, size_t y) { return card.pixels[y * 256 + x] & 0xFFFFFFu; };
    check(at(190, 40) == 0x403010u, "without light the colour of the glow alone");
    check(at(32, 40) == (checker.pixels[16 * 32 + 16] & 0xFFFFFFu), "and the texture that glows alone");
}

// Coloured lights of a star system, and a lamp that fades.
RE_TEST(d3d9_draws_coloured_lights) {
    const fl::Window window("test", 256, 256, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    const Panel above({16, 16, 240, 100}, 0.5f), below({16, 120, 240, 250}, 0.5f);
    const fl::Scene scene = fl::test::coloured_light_scene(above, below);
    fl::Image card;
    check(renderer->draw(scene, 256, 256, &card), "drawn and read back");
    check(share_off(card, fl::render_software(scene, 256, 256), 1) == 0, "at most one level off");
    const auto at = [&card](size_t x, size_t y) { return card.pixels[y * 256 + x] & 0xFFFFFFu; };
    check(std::abs(static_cast<int>(at(128, 50) >> 16) - 212) <= 1,
          "ambient light and two directions, red: " + std::to_string(at(128, 50) >> 16));
    check(at(17, 240) != at(238, 122), "the corners have their own share of the lamp");
}

// Direct3D 9 draws nearly the same picture as the software renderer. Without a device there is nothing to compare.
RE_TEST_DATA(data_d3d9_matches_software) {
    const fl::ShipArch arch = fl::find_ship(fl::open_install(game_dir), "li_fighter");
    const fl::Utf utf = fl::Utf::parse(fl::read_file(arch.model));
    const fl::Model model = fl::load_model(utf);
    fl::MaterialLibrary materials;
    materials.add(utf);
    for (const std::string& path : arch.materials) materials.add(fl::Utf::parse(fl::read_file(path)));
    const fl::Scene scene = fl::show_model(model, materials, 0.6f, 16.0f / 9.0f);

    const fl::Window window("test", 640, 360, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    fl::Image picture;
    check(renderer->draw(scene, 1920, 1080, &picture), "drawn and read back");
    check_nearly_equal(picture, fl::render_software(scene, 1920, 1080));

    fl::Image after_reset;
    check(renderer->draw(scene, 640, 360) && renderer->draw(scene, 1920, 1080, &after_reset), "drawn after two resets");
    check(after_reset.pixels == picture.pixels, "textures and picture survive a reset");
}

// The same for a star system: many objects, planets, far distances.
RE_TEST_DATA(data_d3d9_matches_software_in_space) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Scenery scenery = fl::load_scenery(install, fl::load_system(install, "Li01"));
    const fl::Scene scene = fl::show_system(scenery, fl::focus_body(scenery, ""), 0.0f, 16.0f / 9.0f);
    const fl::Window window("test", 640, 360, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    fl::Image picture;
    check(renderer->draw(scene, 1920, 1080, &picture), "drawn and read back");
    check_nearly_equal(picture, fl::render_software(scene, 1920, 1080));
}

// The menu with its flat pictures and text over the scene, also after the textures were forgotten.
RE_TEST_DATA(data_d3d9_matches_software_in_the_menu) {
    fl::IniFile ini;
    fl::Mixer mixer;
    fl::FrontEnd front(fl::open_install(game_dir), ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    const fl::Window window("test", 640, 360, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    const fl::Scene scene = front.frame(0.0, 1280, 720);
    fl::Image picture, again;
    check(renderer->draw(scene, 1280, 720, &picture), "drawn and read back");
    check_nearly_equal(picture, fl::render_software(scene, 1280, 720));
    renderer->forget_textures();
    check(renderer->draw(scene, 1280, 720, &again) && again.pixels == picture.pixels, "the same after forgetting");
}

// And the flight: sky layers that are mixed by their vertex colours, a ship, stations and the HUD.
RE_TEST_DATA(data_d3d9_matches_software_in_flight) {
    fl::IniFile ini;
    fl::Mixer mixer;
    fl::FrontEnd front(fl::open_install(game_dir), ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    const fl::Window window("test", 640, 360, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    front.frame(0.0, 1280, 720);
    front.fly({"Li01_01_Base", "", 1});
    const fl::Scene scene = front.frame(0.1, 1280, 720);
    fl::Image picture;
    check(renderer->draw(scene, 1280, 720, &picture), "drawn and read back");
    check_nearly_equal(picture, fl::render_software(scene, 1280, 720));
}

// The flight from the pilot's seat (a second depth layer) and with the map over it.
RE_TEST_DATA(data_d3d9_matches_software_in_the_cockpit) {
    fl::IniFile ini;
    fl::Mixer mixer;
    fl::FrontEnd front(fl::open_install(game_dir), ini, mixer,
                       [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    const fl::Window window("test", 640, 360, kHidden);
    std::string why;
    const auto renderer = fl::D3d9Renderer::create(window.handle(), why);
    if (!renderer) {
        std::printf("     no comparison: %s\n", why.c_str());
        return;
    }
    front.frame(0.0, 1280, 720);
    front.fly({"Li01_01_Base", "", 1});
    for (int i = 0; i < 40; ++i) front.voyage()->advance(0.1);  // the camera of the dock looks for the first 3 s
    front.key(VK_CONTROL);
    front.key('V');
    check(front.voyage()->cockpit(), "in the pilot's seat");
    for (const int key : {0, VK_F6}) {
        if (key) front.key(key);
        const fl::Scene scene = front.frame(0.1, 1280, 720);
        fl::Image picture;
        check(renderer->draw(scene, 1280, 720, &picture), "drawn and read back");
        check_nearly_equal(picture, fl::render_software(scene, 1280, 720));
    }
}
#endif
