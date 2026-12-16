// The game window on Windows (playbook sections 7 and 18): Alt+Enter switches between a window and the borderless full
// screen, Escape closes. In background mode the window stays hidden and no display change is applied.
#pragma once
#ifdef _WIN32
#include <windows.h>

#include <string>

#include "assets/texture.h"

namespace fl {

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
    // Handles the waiting messages. false once the window was closed.
    bool pump();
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
};

}  // namespace fl
#endif
