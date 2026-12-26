#include "platform/window.h"

#include <stdexcept>

namespace fl {
namespace {

constexpr char kClassName[] = "re-freelancer";
constexpr DWORD kStyle = WS_OVERLAPPEDWINDOW;

}  // namespace

Window::Window(const char* title, int width, int height, bool background) : background_(background) {
    WNDCLASSA window_class{};
    window_class.lpfnWndProc = &Window::procedure;
    window_class.hInstance = GetModuleHandleA(nullptr);
    window_class.hCursor = LoadCursorA(nullptr, MAKEINTRESOURCEA(32512));         // IDC_ARROW
    window_class.hIcon = LoadIconA(window_class.hInstance, MAKEINTRESOURCEA(1));  // null in programs without one
    window_class.lpszClassName = kClassName;
    RegisterClassA(&window_class);  // fails harmlessly when a second window registers it again

    RECT area{0, 0, width, height};
    AdjustWindowRect(&area, kStyle, FALSE);
    handle_ = CreateWindowExA(0, kClassName, title, kStyle, CW_USEDEFAULT, CW_USEDEFAULT, area.right - area.left,
                              area.bottom - area.top, nullptr, nullptr, window_class.hInstance, this);
    if (!handle_) throw std::runtime_error("cannot create the window");
    if (!background_) ShowWindow(handle_, SW_SHOW);
}

Window::~Window() {
    if (handle_) DestroyWindow(handle_);
}

LRESULT CALLBACK Window::procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_NCCREATE) {
        auto* create = reinterpret_cast<CREATESTRUCTA*>(lparam);
        auto* window = static_cast<Window*>(create->lpCreateParams);
        SetWindowLongPtrA(handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(window));
        window->handle_ = handle;
    }
    auto* window = reinterpret_cast<Window*>(GetWindowLongPtrA(handle, GWLP_USERDATA));
    return window ? window->on_message(message, wparam, lparam) : DefWindowProcA(handle, message, wparam, lparam);
}

LRESULT Window::on_message(UINT message, WPARAM wparam, LPARAM lparam) {
    constexpr LPARAM kAltDown = 1 << 29, kWasDown = 1 << 30;
    switch (message) {
        case WM_CLOSE:
            closed_ = true;
            return 0;
        case WM_KEYDOWN:
            if (!(lparam & kWasDown)) events_.push_back({Event::Type::Key, static_cast<int>(wparam), 0, 0});
            break;
        case WM_KEYUP:
            events_.push_back({Event::Type::Release, static_cast<int>(wparam), 0, 0});
            break;
        // The right button is a held key to the game (virtual key VK_RBUTTON): it fires.
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
            events_.push_back({message == WM_RBUTTONDOWN ? Event::Type::Key : Event::Type::Release, VK_RBUTTON, 0, 0});
            break;
        case WM_KILLFOCUS:
            events_.push_back({Event::Type::Blur, 0, 0, 0});
            break;
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP: {
            const Event::Type type = message == WM_MOUSEMOVE     ? Event::Type::Move
                                     : message == WM_LBUTTONDOWN ? Event::Type::Click
                                                                 : Event::Type::Up;
            events_.push_back({type, 0, static_cast<short>(LOWORD(lparam)), static_cast<short>(HIWORD(lparam))});
            break;
        }
        case WM_SYSKEYUP:
            // Handed on, F10 coming up would open the window's own menu, which then takes the arrows and Enter.
            if (wparam == VK_F10) {
                events_.push_back({Event::Type::Release, VK_F10, 0, 0});
                return 0;
            }
            break;
        case WM_SYSKEYDOWN:
            // Windows keeps F10 for itself and reports it here; it opens our options.
            if (wparam == VK_F10) {
                if (!(lparam & kWasDown)) events_.push_back({Event::Type::Key, VK_F10, 0, 0});
                return 0;
            }
            if (wparam == VK_RETURN && (lparam & kAltDown)) {
                if (!(lparam & kWasDown)) toggle_fullscreen();
                return 0;
            }
            break;
        case WM_SYSCHAR:
            if (wparam == VK_RETURN) return 0;  // no beep
            break;
        default:
            break;
    }
    return DefWindowProcA(handle_, message, wparam, lparam);
}

void Window::toggle_fullscreen() {
    fullscreen_ = !fullscreen_;
    if (background_) return;
    if (fullscreen_) {
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        placement_.length = sizeof(placement_);
        GetWindowPlacement(handle_, &placement_);
        GetMonitorInfoA(MonitorFromWindow(handle_, MONITOR_DEFAULTTONEAREST), &monitor);
        const RECT& r = monitor.rcMonitor;
        SetWindowLongPtrA(handle_, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(handle_, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_FRAMECHANGED);
    } else {
        SetWindowLongPtrA(handle_, GWL_STYLE, kStyle | WS_VISIBLE);
        SetWindowPlacement(handle_, &placement_);
        SetWindowPos(handle_, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}

void Window::set_mode(bool borderless, int width, int height) {
    if (borderless != fullscreen_) toggle_fullscreen();
    if (fullscreen_) return;
    RECT area{0, 0, width, height};
    AdjustWindowRect(&area, kStyle, FALSE);
    SetWindowPos(handle_, nullptr, 0, 0, area.right - area.left, area.bottom - area.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void Window::set_title(const std::string& utf8) {  // NOLINT(readability-make-member-function-const)
    std::wstring wide(utf8.size() + 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(), -1, &wide[0], static_cast<int>(wide.size()));
    SetWindowTextW(handle_, wide.c_str());
}

// Not const: the messages it dispatches change the window.
bool Window::pump() {  // NOLINT(readability-make-member-function-const)
    MSG message;
    while (PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return !closed_;
}

std::vector<Event> Window::take_events() {
    std::vector<Event> events;
    events.swap(events_);
    return events;
}

void Window::client_size(int& width, int& height) const {
    RECT area{};
    GetClientRect(handle_, &area);
    width = area.right;
    height = area.bottom;
}

void Window::present(const Image& image) {
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = image.width;
    info.bmiHeader.biHeight = -image.height;  // the top row first
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    HDC context = GetDC(handle_);
    StretchDIBits(context, 0, 0, image.width, image.height, 0, 0, image.width, image.height, image.pixels.data(), &info,
                  DIB_RGB_COLORS, SRCCOPY);
    ReleaseDC(handle_, context);
}

}  // namespace fl
