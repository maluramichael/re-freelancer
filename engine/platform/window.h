// The game window (playbook sections 7 and 18): Alt+Enter switches between a window and the borderless full screen. In
// background mode the window stays hidden and no display change is applied. window.cpp is for Windows, window_sdl.cpp
// for the rest.
#pragma once
#ifdef _WIN32
#include <windows.h>
#else
#include <memory>
#endif

#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "assets/texture.h"
#include "core/background.h"

#ifndef _WIN32
namespace re::sdl {
class Window;
}
#endif

namespace fl {

// What the player did. Mouse positions are pixels of the drawing area.
struct Event {
    // Release: a key is let go; Up: the left button; Blur: the window lost the keyboard.
    enum class Type { Key, Release, Move, Click, Up, Blur };
    Type type = Type::Key;
    int key = 0;  // virtual key code
    int x = 0, y = 0;
};

class Window {
public:
    // Size of the drawing area. Throws std::runtime_error if the window cannot be made.
    Window(const char* title, int width, int height, bool background);
#ifndef _WIN32
    // What draws into the window: present(), or a renderer with OpenGL. Without OpenGL 3.3 it becomes one for pictures,
    // missing_opengl() then says why.
    enum class Drawing { Pictures, OpenGl };
    Window(const char* title, int width, int height, Drawing drawing);
#endif
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    Window(Window&&) = delete;
    Window& operator=(Window&&) = delete;

    void set_title(const std::string& utf8);
    // Borderless full screen (true) or a window with this drawing area.
    void set_mode(bool borderless, int width, int height);
    // Handles the waiting messages. false once the window was closed.
    bool pump();
    bool pump_with_close_query() {
        const bool open = pump();
#ifdef _WIN32
        // WM_CLOSE marks the window closed. It remains alive until the game ends.
        if (!open && close_query_ && !close_query_()) {
            closed_ = false;
            return true;
        }
#endif
        return open;
    }
#ifdef _WIN32
    void set_close_query(std::function<bool()> query) { close_query_ = std::move(query); }
#else
    void set_close_query(std::function<bool()> query);
#endif
    // The keys (not Alt+Enter) and mouse actions since the last call.
    std::vector<Event> take_events();
    // Draws the picture unscaled into the drawing area (the fallback without Direct3D).
    void present(const Image& image);
    void client_size(int& width, int& height) const;

    // As chosen, also in background mode.
#ifdef _WIN32
    bool fullscreen() const { return fullscreen_; }
    HWND handle() const { return handle_; }
#else
    bool fullscreen() const;
    // The SDL_Window*.
    void* native_handle() const;
    re::sdl::Window& sdl() const { return *window_; }
    // Empty if the window has OpenGL.
    const std::string& missing_opengl() const { return missing_opengl_; }
    // Opens a window without OpenGL in place of this one, for present(). Call it before the first pump().
    void drop_opengl();
    // Sizes and mouse positions in real pixels from now on, not in points: for a renderer that is fast enough to fill
    // a Retina screen.
    void use_pixels() { pixels_ = true; }
#endif

private:
#ifdef _WIN32
    static LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT on_message(UINT message, WPARAM wparam, LPARAM lparam);
    void toggle_fullscreen();

    HWND handle_ = nullptr;
    WINDOWPLACEMENT placement_{};
    bool background_ = false;
    bool fullscreen_ = false;
    bool closed_ = false;
    std::function<bool()> close_query_;
#else
    void open_for_pictures(const std::string& title, int width, int height);

    std::unique_ptr<re::sdl::Window> window_;
    std::string missing_opengl_;
    bool pixels_ = false;
#endif
    std::vector<Event> events_;
};

}  // namespace fl
