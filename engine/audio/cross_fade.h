// One track at a time: the next one rises while the one before falls (docs/original.md, music of space).
#pragma once
#include <memory>
#include <vector>

#include "audio/mixer.h"

namespace fl {

class CrossFade {
public:
    explicit CrossFade(Mixer& mixer) : mixer_(mixer) {}  // must outlive this
    ~CrossFade() { cut(); }
    CrossFade(const CrossFade&) = delete;
    CrossFade(CrossFade&&) = delete;
    CrossFade& operator=(const CrossFade&) = delete;
    CrossFade& operator=(CrossFade&&) = delete;

    struct Track {
        std::shared_ptr<const Clip> clip;  // nullptr: nothing, the one before falls all the same
        float gain = 1;
        bool loop = true;
    };
    // From the next step() on, over that many seconds.
    void play(Track track, double seconds);
    void cut();  // silence at once
    // `volume`: the setting for music, 0..1.
    void step(double seconds, float volume);
    // Its number in the mixer, a new one for each track; 0 for none.
    int voice() const { return voice_; }

private:
    struct Part {
        int voice = 0;
        float gain = 1;
        double level = 0, target = 1, left = 0;  // on its way for `left` more seconds
    };

    Mixer& mixer_;
    std::vector<Part> parts_;
    int voice_ = 0;
};

}  // namespace fl
