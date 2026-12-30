// Metal against the software renderer, invisible, as test_display.cpp does it for Direct3D 9. The last case measures.
#ifdef __APPLE__
#include <SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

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
#include "re/vk.h"
#include "render/metal_renderer.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"

namespace {

using fl::test::Panel;
using fl::test::share_off;
using re::test::check;

constexpr bool kHidden = true;  // background mode

// A renderer without a visible window. Null where there is no Apple GPU: nothing to compare then.
struct Card {
    fl::Window window{"test", 640, 360, kHidden};
    std::unique_ptr<fl::MetalRenderer> renderer;

    Card() {
        std::string why;
        renderer = fl::MetalRenderer::create(window, why);
        if (!renderer) std::printf("     no comparison: %s\n", why.c_str());
        // A Mac without an Apple GPU may skip these cases. A shader that does not compile leaves every player with the
        // software renderer, that is a failure.
        check(why.rfind("shader", 0) != 0, "the shader compiles");
    }
};

// What a scene from the game data may differ by: only the interpolation between the corners is the card's own. Measured
// on an M5 Max: 0.06 % at all, 0.008 % by more than one level, 0.006 % by more than 12 (single pixels on edges).
void check_nearly_equal(const std::string& what, const fl::Image& card, const fl::Image& own) {
    const double any = share_off(card, own, 0), more = share_off(card, own, 1), far_off = share_off(card, own, 12);
    char text[160];
    std::snprintf(text, sizeof(text), "%s: off at all %.3f %%, by more than 1 level %.4f %%, by more than 12 %.4f %%",
                  what.c_str(), any * 100, more * 100, far_off * 100);
    check(any < 0.005 && more < 0.0005 && far_off < 0.0002, text);
}

struct Size {
    int width, height;
};
constexpr Size kSmall{1280, 720}, kLarge{1920, 1080}, kHuge{3840, 2160};

void compare(Card& card, const std::string& what, const fl::Scene& scene, Size size) {
    fl::Image picture;
    check(card.renderer->draw(scene, size.width, size.height, &picture), what + ": drawn and read back");
    check_nearly_equal(what, picture, fl::render_software(scene, size.width, size.height));
}

struct Game {
    fl::IniFile ini;
    fl::Mixer mixer;
    fl::FrontEnd front;

    explicit Game(const std::string& game_dir)
        : front(fl::open_install(game_dir), ini, mixer,
                [](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); }) {}
    void fly() {
        front.frame(0.0, 1280, 720);
        front.fly({"Li01_01_Base", "", 1});
    }
    void sit_down() {  // into the pilot's seat
        front.key(re::kVkControl);
        front.key('V');
    }
};

// The middle one of several frames, in milliseconds.
template <class DrawFrame>
double frame_time(int frames, DrawFrame draw) {
    std::vector<double> times;
    for (int i = 0; i < frames; ++i) {
        const auto start = std::chrono::steady_clock::now();
        draw();
        times.push_back(std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    }
    std::sort(times.begin(), times.end());
    return times[times.size() / 2];
}

}  // namespace

// What needs no interpolation by the card is equal to the last bit: coverage with its top-left rule, corners between
// pixels, the depth test, a texture shown one texel to one pixel, and the flat layer at any scale.
RE_TEST(metal_and_software_are_equal_where_they_can_be) {
    Card card;
    if (!card.renderer) return;
    fl::Image checker{32, 32, {}};
    for (std::uint32_t i = 0; i < 32 * 32; ++i)
        checker.pixels.push_back((i + i / 32) % 2 ? 0x902060C0u : 0xFFE0A040u | i);
    const auto equal = [&](const std::string& what, const fl::Scene& scene) {
        fl::Image picture;
        check(card.renderer->draw(scene, 256, 256, &picture), what + ": drawn and read back");
        const double off = share_off(picture, fl::render_software(scene, 256, 256), 0);
        check(off == 0, what + ": pixels off " + std::to_string(off * 100) + " %");
    };

    const Panel back({10, 10, 200, 200}, 0.75f), front({100.25f, 90.625f, 250.5f, 240.125f}, 0.25f),
        behind({50, 150, 150, 250}, 0.9f), shared({200, 10, 250, 90}, 0.75f), sliver({3.5f, 3.5f, 250.5f, 4.5f}, 0.1f);
    fl::Scene flat;
    for (const Panel* panel : {&back, &front, &behind, &shared, &sliver})
        flat.draws.push_back(panel->draw(0xFF000000u | static_cast<std::uint32_t>(flat.draws.size() + 1) * 0x2F4B13u));
    equal("flat triangles", flat);

    const Panel exact({16, 24, 48, 56}, 0.5f), tiled({64, 24, 192, 152}, 0.5f, 4);
    fl::Scene textured;
    textured.draws = {exact.draw(0xFFFFFFFFu, &checker), tiled.draw(0xFFFFFFFFu, &checker)};
    equal("textures one texel to one pixel", textured);

    fl::Scene mixed = flat;
    mixed.background = 0xFF204060u;
    for (const fl::Blend blend : {fl::Blend::Alpha, fl::Blend::Add}) {
        mixed.draws.push_back(tiled.draw(0xFFC0E0FFu, &checker));
        mixed.draws.back().backdrop = true;
        mixed.draws.back().blend = blend;
    }
    mixed.draws.push_back(behind.draw(0xFFFFFFFFu));
    mixed.draws.back().front = true;  // over everything, though it lies behind
    equal("backdrops and the layer in front", mixed);

    fl::Scene faded = flat;
    faded.background = 0xFF204060u;
    for (const float opacity : {0.0f, 0.3f, 0.75f}) {
        faded.draws.push_back(tiled.draw(0xFFC0E0FFu, &checker));
        faded.draws.back().opacity = opacity;
        faded.draws.push_back(front.draw(0xFF80C040u));
        faded.draws.back().opacity = opacity;
    }
    equal("half cloaked", faded);

    fl::Scene overlay = mixed;
    overlay.overlay = {{0.1f, 0.05f, 0.83f, 0.61f, &checker, 0xC0FFD0A0u},
                       {0.3f, 0.4f, 1.2f, 0.9f, nullptr, 0x55203090u}};
    equal("the flat layer", overlay);

    std::swap(checker.pixels[5], checker.pixels[700]);
    ++checker.revision;
    equal("a texture with new contents", overlay);
}

RE_TEST(metal_draws_what_glows_by_itself) {
    Card gpu;
    if (!gpu.renderer) return;
    fl::Image checker{32, 32, {}};
    for (std::uint32_t i = 0; i < 32 * 32; ++i) checker.pixels.push_back(i % 2 ? 0xFF2060C0u : 0xFF604020u | i);
    const Panel lamp({130, 20, 250, 60}, 0.5f), windows({16, 24, 48, 56}, 0.5f);
    const fl::Scene scene = fl::test::glowing_scene(lamp, windows, checker);
    fl::Image card;
    check(gpu.renderer->draw(scene, 256, 256, &card), "drawn and read back");
    check(share_off(card, fl::render_software(scene, 256, 256), 0) == 0, "as the software renderer has it");
    const auto at = [&card](size_t x, size_t y) { return card.pixels[y * 256 + x] & 0xFFFFFFu; };
    check(at(190, 40) == 0x403010u, "without light the colour of the glow alone");
    check(at(32, 40) == (checker.pixels[16 * 32 + 16] & 0xFFFFFFu), "and the texture that glows alone");
}

// Coloured lights of a star system, and a lamp that fades.
RE_TEST(metal_draws_coloured_lights) {
    Card gpu;
    if (!gpu.renderer) return;
    const Panel above({16, 16, 240, 100}, 0.5f), below({16, 120, 240, 250}, 0.5f);
    const fl::Scene scene = fl::test::coloured_light_scene(above, below);
    fl::Image card;
    check(gpu.renderer->draw(scene, 256, 256, &card), "drawn and read back");
    check(share_off(card, fl::render_software(scene, 256, 256), 1) == 0, "at most one level off");
    const auto at = [&card](size_t x, size_t y) { return card.pixels[y * 256 + x] & 0xFFFFFFu; };
    check(std::abs(static_cast<int>(at(128, 50) >> 16) - 212) <= 1,
          "ambient light and two directions, red: " + std::to_string(at(128, 50) >> 16));
    check(at(17, 240) != at(238, 122), "the corners have their own share of the lamp");
}

// On a Retina screen sizes and mouse positions are pixels as soon as the card draws.
RE_TEST(metal_window_counts_in_pixels) {
    fl::Window window("test", 640, 480, kHidden);
    int points = 0, pixels = 0, height = 0;
    window.client_size(points, height);
    window.use_pixels();
    window.client_size(pixels, height);
    window.take_events();
    SDL_Event move{};
    move.type = SDL_MOUSEMOTION;
    move.motion.x = 320;
    move.motion.y = 240;
    SDL_PushEvent(&move);
    window.pump();
    const std::vector<fl::Event> events = window.take_events();
    check(points == 640 && pixels >= points, "drawing area: " + std::to_string(pixels) + " pixels wide");
    check(events.size() == 1 && events[0].x == pixels / 2 && events[0].y == height / 2, "the middle stays the middle");
}

RE_TEST_DATA(data_metal_matches_software) {
    const fl::ShipArch arch = fl::find_ship(fl::open_install(game_dir), "li_fighter");
    const fl::Utf utf = fl::Utf::parse(fl::read_file(arch.model));
    const fl::Model model = fl::load_model(utf);
    fl::MaterialLibrary materials;
    materials.add(utf);
    for (const std::string& path : arch.materials) materials.add(fl::Utf::parse(fl::read_file(path)));
    const fl::Scene scene = fl::show_model(model, materials, 0.6f, 16.0f / 9.0f);
    Card card;
    if (!card.renderer) return;
    compare(card, "ship", scene, kLarge);
    fl::Image before, after;
    check(card.renderer->draw(scene, 1920, 1080, &before) && card.renderer->draw(scene, 640, 360) &&
              card.renderer->draw(scene, 1920, 1080, &after) && before.pixels == after.pixels,
          "the same after two changes of size");
}

// A star system: many objects, planets, far distances.
RE_TEST_DATA(data_metal_matches_software_in_space) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Scenery scenery = fl::load_scenery(install, fl::load_system(install, "Li01"));
    Card card;
    if (!card.renderer) return;
    compare(card, "space", fl::show_system(scenery, fl::focus_body(scenery, ""), 0.0f, 16.0f / 9.0f), kLarge);
}

// The menu with its flat pictures and text over the scene, also after the textures were forgotten.
RE_TEST_DATA(data_metal_matches_software_in_the_menu) {
    Game game(game_dir);
    Card card;
    if (!card.renderer) return;
    const fl::Scene scene = game.front.frame(0.0, 1280, 720);
    compare(card, "menu", scene, kSmall);
    fl::Image before, after;
    check(card.renderer->draw(scene, 1280, 720, &before), "drawn again");
    card.renderer->forget_textures();
    check(card.renderer->draw(scene, 1280, 720, &after) && after.pixels == before.pixels, "the same after forgetting");
}

// The flight: sky layers mixed by their vertex colours, a ship, stations and the HUD; then from the pilot's seat, and
// with the map over it.
RE_TEST_DATA(data_metal_matches_software_in_flight) {
    Game game(game_dir);
    Card card;
    if (!card.renderer) return;
    game.fly();
    compare(card, "flight", game.front.frame(0.1, 1280, 720), kSmall);
    game.sit_down();
    compare(card, "cockpit", game.front.frame(0.1, 1280, 720), kSmall);
    game.front.key(re::kVkF6);
    compare(card, "map", game.front.frame(0.1, 1280, 720), kSmall);
}

// The frame times in docs/macos.md. Read back, so that the time holds all the work of the card.
RE_TEST_DATA(data_metal_is_faster_than_software) {
    Card card;
    if (!card.renderer) return;
    for (const bool flying : {false, true}) {
        Game game(game_dir);
        if (flying) game.fly();
        for (const Size size : {kSmall, kLarge, kHuge}) {
            const fl::Scene scene = game.front.frame(0.1, size.width, size.height);
            fl::Image picture;
            card.renderer->draw(scene, size.width, size.height);  // loads the textures
            const double fast = frame_time(15, [&] { card.renderer->draw(scene, size.width, size.height, &picture); });
            const double slow = frame_time(3, [&] { picture = fl::render_software(scene, size.width, size.height); });
            char text[120];
            std::snprintf(text, sizeof(text), "%s %dx%d: Metal %.1f ms, software %.1f ms", flying ? "flight" : "menu",
                          size.width, size.height, fast, slow);
            check(fast < slow, text);
        }
    }
}
#endif
