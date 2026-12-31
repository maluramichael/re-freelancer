// The game window off Windows, on anvil::sdl. Sizes and mouse positions are points unless use_pixels() was called: on a
// Retina screen the software renderer would have four times the work, so SDL enlarges its picture instead.
#include <SDL.h>

#include <stdexcept>
#include <utility>

#include "platform/window.h"
#include "re/sdl/keymap.h"
#include "re/sdl/window.h"
#include "re/vk.h"

namespace fl {
namespace {

constexpr const char* kForPictures = "the window is made for pictures";  // why it has no OpenGL

SDL_Window* native(const re::sdl::Window& window) {
    return static_cast<SDL_Window*>(window.native_handle());
}

bool is_enter(SDL_Keycode key) {
    return key == SDLK_RETURN || key == SDLK_KP_ENTER;
}

void add_key(std::vector<Event>& events, const SDL_KeyboardEvent& key) {
    // anvil switches to the full screen with Alt+Enter and Cmd+Enter; the game sees no Enter.
    const bool down = key.type == SDL_KEYDOWN;
    if (key.repeat || (down && is_enter(key.keysym.sym) && (key.keysym.mod & (KMOD_ALT | KMOD_GUI)))) return;
    const int code = re::sdl::vk_from_key(key.keysym.sym);
    if (code) events.push_back({down ? Event::Type::Key : Event::Type::Release, code, 0, 0});
}

void add_button(std::vector<Event>& events, const SDL_MouseButtonEvent& button) {
    constexpr int kRightButton = 0x02;  // VK_RBUTTON: the right button is a held key to the game, it fires
    const bool down = button.type == SDL_MOUSEBUTTONDOWN;
    if (button.button == SDL_BUTTON_LEFT)
        events.push_back({down ? Event::Type::Click : Event::Type::Up, 0, button.x, button.y});
    if (button.button == SDL_BUTTON_RIGHT)
        events.push_back({down ? Event::Type::Key : Event::Type::Release, kRightButton, 0, 0});
}

// SDL calls it for every event in the order they come in; anvil's window keeps only the state after all of them.
int SDLCALL watch(void* events, SDL_Event* event) {
    auto& list = *static_cast<std::vector<Event>*>(events);
    switch (event->type) {
        case SDL_KEYDOWN:
        case SDL_KEYUP:
            add_key(list, event->key);
            break;
        case SDL_MOUSEBUTTONDOWN:
        case SDL_MOUSEBUTTONUP:
            add_button(list, event->button);
            break;
        case SDL_MOUSEMOTION:
            list.push_back({Event::Type::Move, 0, event->motion.x, event->motion.y});
            break;
        case SDL_WINDOWEVENT:
            if (event->window.event == SDL_WINDOWEVENT_FOCUS_LOST) list.push_back({Event::Type::Blur, 0, 0, 0});
            break;
        default:
            break;
    }
    return 0;
}

}  // namespace

// anvil reads the background mode itself, from the variable that the callers read too.
Window::Window(const char* title, int width, int height, bool /*background*/)
    : Window(title, width, height, Drawing::Pictures) {}

Window::Window(const char* title, int width, int height, Drawing drawing) : missing_opengl_(kForPictures) {
    if (drawing == Drawing::OpenGl) {
        try {
            window_ = std::make_unique<re::sdl::Window>(title, width, height, re::sdl::GlConfig{}, nullptr,
                                                        kBackgroundVariable);
            window_->set_escape_closes(false);
            missing_opengl_.clear();
        } catch (const std::runtime_error& error) {
            missing_opengl_ = error.what();
        }
    }
    if (!window_) open_for_pictures(title, width, height);
    SDL_AddEventWatch(watch, &events_);
}

void Window::open_for_pictures(const std::string& title, int width, int height) {
    window_ = std::make_unique<re::sdl::Window>(title, width, height, nullptr, kBackgroundVariable);
    window_->set_escape_closes(false);
    constexpr bool kWholeFactors = false, kBlurredBorders = false;
    window_->set_presentation(kWholeFactors, kBlurredBorders);
}

void Window::drop_opengl() {
    if (!window_->gl_context()) return;
    const std::string title = SDL_GetWindowTitle(native(*window_));
    int width = 0, height = 0;
    SDL_GetWindowSize(native(*window_), &width, &height);
    window_.reset();  // first: two windows would be seen
    open_for_pictures(title, width, height);
    missing_opengl_ = kForPictures;
    events_.clear();  // of the closed window
}

Window::~Window() {
    SDL_DelEventWatch(watch, &events_);
}

void Window::set_title(const std::string& utf8) {
    SDL_SetWindowTitle(native(*window_), utf8.c_str());
}

void Window::set_mode(bool borderless, int width, int height) {
    window_->set_mode(borderless ? re::WindowMode::Borderless : re::WindowMode::Windowed);
    if (!borderless) SDL_SetWindowSize(native(*window_), width, height);
}

bool Window::pump() {
    return window_->pump_messages();
}

void Window::set_close_query(std::function<bool()> query) {
    window_->set_close_query(std::move(query));
}

std::vector<Event> Window::take_events() {
    std::vector<Event> events;
    events.swap(events_);
    if (!pixels_) return events;
    int points = 0, points_high = 0, pixels = 0, pixels_high = 0;
    SDL_GetWindowSize(native(*window_), &points, &points_high);
    client_size(pixels, pixels_high);
    if (points <= 0 || points_high <= 0) return events;
    for (Event& event : events) {
        event.x = event.x * pixels / points;
        event.y = event.y * pixels_high / points_high;
    }
    return events;
}

void Window::client_size(int& width, int& height) const {
    if (pixels_)
        SDL_GetWindowSizeInPixels(native(*window_), &width, &height);
    else
        SDL_GetWindowSize(native(*window_), &width, &height);
}

void Window::present(const Image& image) {
    window_->present(image.pixels.data(), image.width, image.height);
}

void* Window::native_handle() const {
    return window_->native_handle();
}

bool Window::fullscreen() const {
    return window_->mode() != re::WindowMode::Windowed;
}

}  // namespace fl
