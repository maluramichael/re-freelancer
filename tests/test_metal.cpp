// Metal against the software renderer (card_cases.h), invisible, as test_display.cpp does it for Direct3D 9.
#ifdef __APPLE__
#include <SDL.h>

#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "card_cases.h"
#include "platform/window.h"
#include "re/test.h"
#include "render/metal_renderer.h"
#include "transparency_case.h"

namespace {

using re::test::check;

constexpr bool kHidden = true;  // background mode

fl::test::Card metal() {
    fl::test::Card card;
    card.name = "Metal";
    // Only the interpolation between the corners is the card's own. Measured on an M5 Max: 0.06 % at all, 0.008 % by
    // more than one level, 0.006 % by more than 12 (single pixels on edges).
    card.scenes = {0.005, 0.0005, 0.0002};
    card.window = std::make_unique<fl::Window>("test", 640, 360, kHidden);
    std::string why;
    card.renderer = fl::MetalRenderer::create(*card.window, why);
    if (!card.renderer) std::printf("     no comparison: %s\n", why.c_str());
    // A Mac without an Apple GPU may skip these cases. A shader that does not compile leaves every player with the
    // software renderer, that is a failure.
    check(why.rfind("shader", 0) != 0, "the shader compiles");
    return card;
}

}  // namespace

RE_TEST(metal_draws_transparent_materials) {
    const auto card = metal();
    if (card.renderer) fl::test::check_transparency(card.renderer.get(), card.mixing);
}

RE_TEST(metal_and_software_are_equal_where_they_can_be) {
    fl::test::card_is_equal_where_it_can_be(metal());
}

RE_TEST(metal_draws_what_glows_by_itself) {
    fl::test::card_draws_what_glows_by_itself(metal());
}

RE_TEST(metal_draws_coloured_lights) {
    fl::test::card_draws_coloured_lights(metal());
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
    fl::test::card_draws_a_ship(metal(), game_dir);
}

RE_TEST_DATA(data_metal_matches_software_in_space) {
    fl::test::card_draws_space(metal(), game_dir);
}

RE_TEST_DATA(data_metal_matches_software_in_the_menu) {
    fl::test::card_draws_the_menu(metal(), game_dir);
}

RE_TEST_DATA(data_metal_matches_software_in_flight) {
    fl::test::card_draws_the_flight(metal(), game_dir);
}

RE_TEST_DATA(data_metal_is_faster_than_software) {
    constexpr bool kFaster = true;
    fl::test::card_frame_times(metal(), game_dir, kFaster);
}
#endif
