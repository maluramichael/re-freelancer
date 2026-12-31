#include "card_cases.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>

#include "assets/material.h"
#include "assets/model.h"
#include "audio/mixer.h"
#include "compare_pictures.h"
#include "config/settings.h"
#include "core/bmp.h"
#include "core/files.h"
#include "data/install.h"
#include "data/scenery.h"
#include "data/ships.h"
#include "game/front_end.h"
#include "platform/text.h"
#include "re/test.h"
#include "re/vk.h"
#include "render/model_scene.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"

namespace fl::test {
namespace {

using re::test::check;

void check_nearly_equal(const std::string& what, const Tolerance& most, const Image& card, const Image& own) {
    const double any = share_off(card, own, 0), more = share_off(card, own, 1), far_off = share_off(card, own, 12);
    char text[160];
    std::snprintf(text, sizeof(text), "%s: off at all %.3f %%, by more than 1 level %.4f %%, by more than 12 %.4f %%",
                  what.c_str(), any * 100, more * 100, far_off * 100);
    check(any < most.any && more < most.more && far_off < most.far_off, text);
}

struct Size {
    int width, height;
};
constexpr Size kSmall{1280, 720}, kLarge{1920, 1080}, kHuge{3840, 2160};

void compare(Card& card, const std::string& what, const Scene& scene, Size size) {
    Image picture;
    check(card.renderer->draw(scene, size.width, size.height, &picture), what + ": drawn and read back");
    const Image own = render_software(scene, size.width, size.height);
    check_nearly_equal(what, card.scenes, picture, own);
    if (const char* folder = std::getenv("FREELANCER_PICTURES")) {
        write_bmp(std::string(folder) + "/" + what + "-" + card.name + ".bmp", picture);
        write_bmp(std::string(folder) + "/" + what + "-software.bmp", own);
    }
}

struct Game {
    re::IniFile ini = fl::new_ini();
    Mixer mixer;
    FrontEnd front;

    explicit Game(const std::string& game_dir)
        : front(open_install(game_dir), ini, mixer,
                [](const std::string& text, int height) { return render_text(text, height, "Arial"); }) {}
    void fly() {
        front.frame(0.0, 1280, 720);
        front.fly({"Li01_01_Base", "", 1});
    }
    void sit_down() {                                               // into the pilot's seat
        for (int i = 0; i < 40; ++i) front.voyage()->advance(0.1);  // the camera of the dock looks for the first 3 s
        front.key(re::kVkControl);
        front.key('V');
        check(front.voyage()->cockpit(), "in the pilot's seat");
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

// One second of flight in 1280x720 with all that the game does for a frame, as docs/linux.md has it.
void time_the_whole_game(Card& card, const std::string& game_dir) {
    Game game(game_dir);
    game.fly();
    Image picture;
    constexpr int kRate = 60;
    const double whole =
        frame_time(kRate, [&] { card.renderer->draw(game.front.frame(1.0 / kRate, 1280, 720), 1280, 720, &picture); });
    std::printf("     flight 1280x720 with the game itself: %s %.1f ms\n", card.name.c_str(), whole);
}

}  // namespace

// What needs no interpolation by the card is equal to the last bit: coverage with its top-left rule, corners between
// pixels, the depth test, a texture shown one texel to one pixel, and the flat layer at any scale.
void card_is_equal_where_it_can_be(Card card) {
    if (!card.renderer) return;
    Image checker{32, 32, {}};
    for (std::uint32_t i = 0; i < 32 * 32; ++i)
        checker.pixels.push_back((i + i / 32) % 2 ? 0x902060C0u : 0xFFE0A040u | i);
    const auto equal = [&](const std::string& what, const Scene& scene, int levels = 0) {
        Image picture;
        check(card.renderer->draw(scene, 256, 256, &picture), what + ": drawn and read back");
        const double off = share_off(picture, render_software(scene, 256, 256), levels);
        check(off == 0, what + ": pixels off " + std::to_string(off * 100) + " %");
    };

    const Panel back({10, 10, 200, 200}, 0.75f), front({100.25f, 90.625f, 250.5f, 240.125f}, 0.25f),
        behind({50, 150, 150, 250}, 0.9f), shared({200, 10, 250, 90}, 0.75f), sliver({3.5f, 3.5f, 250.5f, 4.5f}, 0.1f);
    Scene flat;
    for (const Panel* panel : {&back, &front, &behind, &shared, &sliver})
        flat.draws.push_back(panel->draw(0xFF000000u | static_cast<std::uint32_t>(flat.draws.size() + 1) * 0x2F4B13u));
    equal("flat triangles", flat);

    const Panel exact({16, 24, 48, 56}, 0.5f), tiled({64, 24, 192, 152}, 0.5f, 4);
    Scene textured;
    textured.draws = {exact.draw(0xFFFFFFFFu, &checker), tiled.draw(0xFFFFFFFFu, &checker)};
    equal("textures one texel to one pixel", textured);

    Scene mixed = flat;
    mixed.background = 0xFF204060u;
    for (const Blend blend : {Blend::Alpha, Blend::Add}) {
        mixed.draws.push_back(tiled.draw(0xFFC0E0FFu, &checker));
        mixed.draws.back().backdrop = true;
        mixed.draws.back().blend = blend;
    }
    mixed.draws.push_back(behind.draw(0xFFFFFFFFu));
    mixed.draws.back().front = true;  // over everything, though it lies behind
    equal("backdrops and the layer in front", mixed, card.mixing);

    Scene faded = flat;
    faded.background = 0xFF204060u;
    for (const float opacity : {0.0f, 0.3f, 0.75f}) {
        faded.draws.push_back(tiled.draw(0xFFC0E0FFu, &checker));
        faded.draws.back().opacity = opacity;
        faded.draws.push_back(front.draw(0xFF80C040u));
        faded.draws.back().opacity = opacity;
    }
    equal("half cloaked", faded, card.mixing);

    Scene overlay = mixed;
    overlay.overlay = {{0.1f, 0.05f, 0.83f, 0.61f, &checker, 0xC0FFD0A0u},
                       {0.3f, 0.4f, 1.2f, 0.9f, nullptr, 0x55203090u}};
    equal("the flat layer", overlay, card.mixing);

    std::swap(checker.pixels[5], checker.pixels[700]);
    ++checker.revision;
    equal("a texture with new contents", overlay, card.mixing);
}

void card_draws_what_glows_by_itself(Card card) {
    if (!card.renderer) return;
    Image checker{32, 32, {}};
    for (std::uint32_t i = 0; i < 32 * 32; ++i) checker.pixels.push_back(i % 2 ? 0xFF2060C0u : 0xFF604020u | i);
    const Panel lamp({130, 20, 250, 60}, 0.5f), windows({16, 24, 48, 56}, 0.5f);
    const Scene scene = glowing_scene(lamp, windows, checker);
    Image picture;
    check(card.renderer->draw(scene, 256, 256, &picture), "drawn and read back");
    check(share_off(picture, render_software(scene, 256, 256), 0) == 0, "as the software renderer has it");
    const auto at = [&picture](size_t x, size_t y) { return picture.pixels[y * 256 + x] & 0xFFFFFFu; };
    check(at(190, 40) == 0x403010u, "without light the colour of the glow alone");
    check(at(32, 40) == (checker.pixels[16 * 32 + 16] & 0xFFFFFFu), "and the texture that glows alone");
}

// Coloured lights of a star system, and a lamp that fades.
void card_draws_coloured_lights(Card card) {
    if (!card.renderer) return;
    const Panel above({16, 16, 240, 100}, 0.5f), below({16, 120, 240, 250}, 0.5f);
    const Scene scene = coloured_light_scene(above, below);
    Image picture;
    check(card.renderer->draw(scene, 256, 256, &picture), "drawn and read back");
    check(share_off(picture, render_software(scene, 256, 256), 1) == 0, "at most one level off");
    const auto at = [&picture](size_t x, size_t y) { return picture.pixels[y * 256 + x] & 0xFFFFFFu; };
    check(std::abs(static_cast<int>(at(128, 50) >> 16) - 212) <= 1,
          "ambient light and two directions, red: " + std::to_string(at(128, 50) >> 16));
    check(at(17, 240) != at(238, 122), "the corners have their own share of the lamp");
}

void card_draws_a_ship(Card card, const std::string& game_dir) {
    if (!card.renderer) return;
    const ShipArch arch = find_ship(open_install(game_dir), "li_fighter");
    const Utf utf = Utf::parse(read_file(arch.model));
    const Model model = load_model(utf);
    MaterialLibrary materials;
    materials.add(utf);
    for (const std::string& path : arch.materials) materials.add(Utf::parse(read_file(path)));
    const Scene scene = show_model(model, materials, 0.6f, 16.0f / 9.0f);
    compare(card, "ship", scene, kLarge);
    Image before, after;
    check(card.renderer->draw(scene, 1920, 1080, &before) && card.renderer->draw(scene, 640, 360) &&
              card.renderer->draw(scene, 1920, 1080, &after) && before.pixels == after.pixels,
          "the same after two changes of size");
}

// A star system: many objects, planets, far distances.
void card_draws_space(Card card, const std::string& game_dir) {
    if (!card.renderer) return;
    const Install install = open_install(game_dir);
    const Scenery scenery = load_scenery(install, load_system(install, "Li01"));
    compare(card, "space", show_system(scenery, focus_body(scenery, ""), 0.0f, 16.0f / 9.0f), kLarge);
}

// The menu with its flat pictures and text over the scene, also after the textures were forgotten.
void card_draws_the_menu(Card card, const std::string& game_dir) {
    if (!card.renderer) return;
    Game game(game_dir);
    const Scene scene = game.front.frame(0.0, 1280, 720);
    compare(card, "menu", scene, kSmall);
    Image before, after;
    check(card.renderer->draw(scene, 1280, 720, &before), "drawn again");
    card.renderer->forget_textures();
    check(card.renderer->draw(scene, 1280, 720, &after) && after.pixels == before.pixels, "the same after forgetting");
}

// The flight: sky layers mixed by their vertex colours, a ship, stations and the HUD; then from the pilot's seat, and
// with the map over it.
void card_draws_the_flight(Card card, const std::string& game_dir) {
    if (!card.renderer) return;
    Game game(game_dir);
    game.fly();
    compare(card, "flight", game.front.frame(0.1, 1280, 720), kSmall);
    game.sit_down();
    compare(card, "cockpit", game.front.frame(0.1, 1280, 720), kSmall);
    game.front.key(re::kVkF6);
    compare(card, "map", game.front.frame(0.1, 1280, 720), kSmall);
}

// The frame times in docs/macos.md and docs/linux.md. Read back, so that the time holds all the work of the card.
void card_frame_times(Card card, const std::string& game_dir, bool faster) {
    if (!card.renderer) return;
    for (const bool flying : {false, true}) {
        Game game(game_dir);
        if (flying) game.fly();
        for (const Size size : {kSmall, kLarge, kHuge}) {
            const Scene scene = game.front.frame(0.1, size.width, size.height);
            Image picture;
            card.renderer->draw(scene, size.width, size.height);  // loads the textures
            const double fast = frame_time(15, [&] { card.renderer->draw(scene, size.width, size.height, &picture); });
            const double slow = frame_time(3, [&] { picture = render_software(scene, size.width, size.height); });
            char text[120];
            std::snprintf(text, sizeof(text), "%s %dx%d: %s %.1f ms, software %.1f ms", flying ? "flight" : "menu",
                          size.width, size.height, card.name.c_str(), fast, slow);
            check(fast < slow || !faster, text);
        }
    }
    time_the_whole_game(card, game_dir);
}

}  // namespace fl::test
