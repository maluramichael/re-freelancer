// SIGTERM and SIGINT (Ctrl+C) as a request to end: the loops of the game ask once per picture and end as usual, so that
// a recording is closed. Nothing of it exists on Windows.
#pragma once

namespace fl {

#ifdef _WIN32

inline void watch_stop_signals() {}
inline int stop_signal() {
    return 0;
}
struct StopSignalsHeld {};

#else

// From now on the two signals only leave a note. Call it before the first window: SDL sets handlers of its own that
// turn both into the closing of the window, but leaves alone those that are already there.
void watch_stop_signals();
// The signal that came, 0 for none.
int stop_signal();

// Keeps both signals away from this thread and, above all, from the programs started meanwhile, for as long as they
// run: Ctrl+C goes to all programs of the terminal, and ffmpeg would end before the video is complete. A signal that
// comes meanwhile is noted afterwards.
class StopSignalsHeld {
public:
    StopSignalsHeld();
    ~StopSignalsHeld();
    StopSignalsHeld(const StopSignalsHeld&) = delete;
    StopSignalsHeld& operator=(const StopSignalsHeld&) = delete;
    StopSignalsHeld(StopSignalsHeld&&) = delete;
    StopSignalsHeld& operator=(StopSignalsHeld&&) = delete;
};

#endif

}  // namespace fl
