#include "viewer.h"

#include "display.h"
#include "re/background.h"
#include "re/clock.h"
#include "re/vk.h"
#ifdef _WIN32
#include "core/wide.h"
#else
#include "re/sdl/window.h"
#endif

namespace fl {

int run_viewer(const std::string& title, const SceneAt& scene_at, const std::string& renderer) {
    Display display(1280, 720, re::background_mode(kBackgroundVariable), renderer == "gdi");
    Window& window = display.window();
    window.set_title(title);
    const std::uint32_t start = re::tick_ms();
    bool control = false;
    while (window.pump()) {
        bool escape = false;
        for (const Event& event : window.take_events()) {
            if (event.key == re::kVkControl) control = event.type == Event::Type::Key;
            if (event.type == Event::Type::Blur) control = false;
            if (event.type != Event::Type::Key) continue;
            display.performance().key(event.key, control);
            escape = escape || event.key == re::kVkEscape;
        }
        if (escape) break;
        int width = 0, height = 0;
        if (display.drawing_area(width, height)) {
            const float aspect = static_cast<float>(width) / static_cast<float>(height);
            display.draw(scene_at((re::tick_ms() - start) / 1000.0, aspect), width, height);
        }
        re::sleep_ms(10);
    }
    return 0;
}

void show_error(const char* text) {
    if (re::background_mode(kBackgroundVariable)) return;
#ifdef _WIN32
    MessageBoxW(nullptr, widen(text).c_str(), L"re-freelancer", MB_OK | MB_ICONERROR);
#else
    re::sdl::show_error_box("re-freelancer", text);
#endif
}

}  // namespace fl
