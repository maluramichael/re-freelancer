// The window off Windows, hidden: events are put into SDL's queue as the system would (playbook section 22). The
// counterpart for Windows is test_display.cpp.
#ifndef _WIN32
#include <SDL.h>

#include <algorithm>
#include <string>
#include <vector>

#include "platform/text.h"
#include "platform/window.h"
#include "re/test.h"
#include "re/vk.h"

namespace {

using re::test::check;

constexpr bool kHidden = true;  // background mode
constexpr bool kBorderless = true;

enum class Press { Down, Held, Up };

void push_key(SDL_Keycode key, Press press, Uint16 modifiers = 0) {
    SDL_Event event{};
    event.type = press == Press::Up ? SDL_KEYUP : SDL_KEYDOWN;
    event.key.keysym.sym = key;
    event.key.keysym.mod = modifiers;
    event.key.repeat = press == Press::Held ? 1 : 0;
    SDL_PushEvent(&event);
}

void push_button(Uint8 button, Press press, int x, int y) {
    SDL_Event event{};
    event.type = press == Press::Up ? SDL_MOUSEBUTTONUP : SDL_MOUSEBUTTONDOWN;
    event.button.button = button;
    event.button.x = x;
    event.button.y = y;
    SDL_PushEvent(&event);
}

bool is_key(const fl::Event& event, fl::Event::Type type, int key) {
    return event.type == type && event.key == key;
}

}  // namespace

RE_TEST(sdl_window_full_screen_and_escape) {
    using Type = fl::Event::Type;
    fl::Window window("test", 640, 480, kHidden);
    int width = 0, height = 0;
    window.client_size(width, height);
    check(window.pump() && width == 640 && height == 480, "drawing area as asked");
    check(SDL_GetKeyboardFocus() == nullptr, "never in the foreground");

    window.take_events();
    push_key(SDLK_RETURN, Press::Down, KMOD_LALT);
    window.pump();
    check(window.fullscreen() && window.take_events().empty(), "Alt+Enter switches, the game sees no Enter");
    push_key(SDLK_RETURN, Press::Held, KMOD_LALT);
    window.pump();
    check(window.fullscreen(), "a held key does not switch again");
    push_key(SDLK_RETURN, Press::Down, KMOD_LALT);
    window.pump();
    check(!window.fullscreen(), "and back to the window");

    window.take_events();
    push_key(SDLK_ESCAPE, Press::Down);
    push_key(SDLK_ESCAPE, Press::Held);
    push_key(SDLK_ESCAPE, Press::Up);
    push_button(SDL_BUTTON_LEFT, Press::Down, 30, 40);
    push_button(SDL_BUTTON_LEFT, Press::Up, 30, 40);
    push_button(SDL_BUTTON_RIGHT, Press::Down, 30, 40);
    check(window.pump(), "Escape is a key for the program, the window stays");
    const std::vector<fl::Event> events = window.take_events();
    check(events.size() == 5, "a press and release between two frames is not lost: " + std::to_string(events.size()));
    if (events.size() != 5) return;
    check(is_key(events[0], Type::Key, re::kVkEscape) && is_key(events[1], Type::Release, re::kVkEscape),
          "one press for a held key");
    check(events[2].type == Type::Click && events[2].x == 30 && events[2].y == 40 && events[3].type == Type::Up,
          "a click with its place");
    check(is_key(events[4], Type::Key, 0x02), "the right button is a held key: it fires");

    SDL_Event quit{};
    quit.type = SDL_QUIT;
    SDL_PushEvent(&quit);
    check(!window.pump(), "closing the window ends the program");
}

RE_TEST(sdl_window_keeps_the_size_of_the_settings) {
    fl::Window window("test", 640, 480, kHidden);
    window.set_mode(!kBorderless, 800, 600);
    window.pump();
    int width = 0, height = 0;
    window.client_size(width, height);
    check(width == 800 && height == 600, "resized to " + std::to_string(width) + "x" + std::to_string(height));
    window.set_mode(kBorderless, 800, 600);
    check(window.fullscreen(), "borderless as chosen");
}

RE_TEST(text_pictures_of_core_text) {
    const auto inked = [](const fl::Image& image) {
        return std::count_if(image.pixels.begin(), image.pixels.end(), [](std::uint32_t p) { return p >> 24 != 0; });
    };
    const fl::Image word = fl::render_text(
        "Gr\xC3\xB6\xC3\x9F"
        "e",
        24, "Arial");
    check(word.height == 24 && word.width > 24, "as high as asked: " + std::to_string(word.width) + " wide");
    check(inked(word) > 60, "letters: " + std::to_string(inked(word)));
    check(fl::render_text("", 24, "Arial").pixels.empty(), "no text, no picture");
    check(fl::render_text("Agency", 24, "Agency FB").width > 24, "a face that is missing is replaced");
}
#endif
