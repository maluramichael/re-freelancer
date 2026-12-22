// The clock of the main loop: milliseconds that count up, and a pause.
#pragma once
#include <cstdint>
#ifdef _WIN32
#include <windows.h>
#else
#include <chrono>
#include <thread>
#endif

namespace fl {

// Wraps around after 49 days: only differences of two values mean something.
inline std::uint32_t ticks() {
#ifdef _WIN32
    return GetTickCount();
#else
    using std::chrono::steady_clock;
    return static_cast<std::uint32_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(steady_clock::now().time_since_epoch()).count());
#endif
}

inline void pause(int milliseconds) {
#ifdef _WIN32
    Sleep(static_cast<DWORD>(milliseconds));
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
#endif
}

}  // namespace fl
