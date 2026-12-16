// The game window on Windows (playbook sections 7 and 18): Alt+Enter switches between a window and the borderless full
// screen. In background mode the window stays hidden and no display change is applied.
#pragma once
#ifdef _WIN32
#include <windows.h>

#include <string>
#include <vector>

#include "assets/texture.h"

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
    // The keys (not Alt+Enter) and mouse actions since the last call.
    std::vector<Event> take_events();
    // Draws the picture unscaled into the drawing area (the fallback without Direct3D).
    void present(const Image& image);
    void client_size(int& width, int& height) const;

    HWND handle() const { return handle_; }
    bool fullscreen() const { return fullscreen_; }  // as chosen, also in background mode

private:
    static LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam);
    LRESULT on_message(UINT message, WPARAM wparam, LPARAM lparam);
    void toggle_fullscreen();

    HWND handle_ = nullptr;
    WINDOWPLACEMENT placement_{};
    bool background_ = false;
    bool fullscreen_ = false;
    bool closed_ = false;
    std::vector<Event> events_;
};

}  // namespace fl
#endif
