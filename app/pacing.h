// The pacing of the story pilot (play.cpp): how long it waits after a step, and when it draws again. The clock is
// re::tick_ms(), whose 32 bit milliseconds wrap after 49.7 days: only unsigned differences of two ticks count.
#pragma once
#include <algorithm>
#include <cstdint>

class Pacing {
public:
    explicit Pacing(std::uint32_t now) : last_(now), drawn_(now) {}

    // A step of `step` milliseconds was done at `now`: the milliseconds to wait, so that the steps do not go faster.
    std::uint32_t pause(std::uint32_t now, double step) {
        ahead_ += step - (now - last_);
        last_ = now;
        if (ahead_ <= 1) ahead_ = 0;  // behind: no catching up
        return static_cast<std::uint32_t>(ahead_);
    }

    bool picture_due(std::uint32_t now) const { return now - drawn_ >= gap_; }

    // A picture begun at `begun` was done at `now`. Thirty a second, fewer if drawing would take more than a fifth of
    // the time.
    void pictured(std::uint32_t begun, std::uint32_t now) {
        drawn_ = now;
        gap_ = std::max<std::uint32_t>(33, 4 * (now - begun));
    }

private:
    std::uint32_t last_;   // tick of the step before
    std::uint32_t drawn_;  // tick after the picture before
    std::uint32_t gap_ = 0;
    double ahead_ = 0;  // milliseconds the steps are ahead of the clock
};
