// OpenGL against the software renderer (card_cases.h), invisible. macOS runs them too, though it draws with Metal: it
// has a real card for them.
#ifndef _WIN32
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "card_cases.h"
#include "platform/window.h"
#include "re/test.h"
#include "render/gl_renderer.h"
#include "transparency_case.h"

namespace {

using re::test::check;

using Driver = fl::GlRenderer::Driver;

fl::test::Card opengl(Driver driver = Driver::Any) {
    fl::test::Card card;
    card.name = "OpenGL";
    card.mixing = 1;  // the card rounds the mixture, OpenGL 3.3 has no other way
    card.window = std::make_unique<fl::Window>("test", 640, 360, fl::Window::Drawing::OpenGl);
    // Measured on a Radeon Vega with Mesa 26.3: 1.3 % at all (one level in what the flat layer mixes), 0.009 % by more
    // than one level, 0.007 % by more than 12. On an M5 Max: 0.06 %, 0.010 % and 0.008 %.
    card.scenes = {0.03, 0.0005, 0.0002};
    std::string why;
    card.renderer = fl::GlRenderer::create(*card.window, why);
    if (!card.renderer && driver == Driver::Any) {
        card.renderer = fl::GlRenderer::create(*card.window, why, Driver::Any);
        // llvmpipe rounds to 8 bit before it mixes, the map is one level off in many places: 38 %, 0.05 %, 0.008 %.
        card.scenes = {0.5, 0.002, 0.0002};
    }
    if (!card.renderer) std::printf("     no comparison: %s\n", why.c_str());
    // The CI has a driver, there nothing may skip.
    if (std::getenv("FREELANCER_TEST_GL") && driver == Driver::Any)
        check(card.renderer != nullptr, "OpenGL is there " + why);
    // A system without OpenGL may skip these cases. A shader that does not compile leaves every player with the
    // software renderer, that is a failure.
    check(why.find("compile") == std::string::npos && why.find("link") == std::string::npos, "the shaders compile");
    return card;
}

}  // namespace

RE_TEST(opengl_draws_transparent_materials) {
    const auto card = opengl();
    if (card.renderer) fl::test::check_transparency(card.renderer.get(), card.mixing);
}

RE_TEST(opengl_and_software_are_equal_where_they_can_be) {
    fl::test::card_is_equal_where_it_can_be(opengl());
}

RE_TEST(opengl_draws_what_glows_by_itself) {
    fl::test::card_draws_what_glows_by_itself(opengl());
}

RE_TEST(opengl_draws_coloured_lights) {
    fl::test::card_draws_coloured_lights(opengl());
}

// Without a card for it the window has to take the pictures of the software renderer.
RE_TEST(opengl_window_becomes_one_for_pictures) {
    fl::Window window("test", 640, 360, fl::Window::Drawing::OpenGl);
    window.drop_opengl();
    std::string why;
    check(!fl::GlRenderer::create(window, why) && !why.empty(), "no OpenGL any more: " + why);
    window.present({2, 2, {0xFF102030u, 0xFF102030u, 0xFF102030u, 0xFF102030u}});
    int width = 0, height = 0;
    window.client_size(width, height);
    check(window.pump() && width == 640 && height == 360, "a picture shown, size as before");
}

RE_TEST_DATA(data_opengl_matches_software) {
    fl::test::card_draws_a_ship(opengl(), game_dir);
}

RE_TEST_DATA(data_opengl_matches_software_in_space) {
    fl::test::card_draws_space(opengl(), game_dir);
}

RE_TEST_DATA(data_opengl_matches_software_in_the_menu) {
    fl::test::card_draws_the_menu(opengl(), game_dir);
}

RE_TEST_DATA(data_opengl_matches_software_in_flight) {
    fl::test::card_draws_the_flight(opengl(), game_dir);
}

RE_TEST_DATA(data_opengl_frame_times) {
    constexpr bool kFaster = false;  // it depends on the two: a small card beside a processor with many cores
    fl::test::card_frame_times(opengl(Driver::CardOnly), game_dir, kFaster);
}
#endif
