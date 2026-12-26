// Mixes clips and streams into 16 bit stereo at 44100 Hz. Knows no sound card: tests read the result, output.h plays
// it. All calls are safe from several threads.
#pragma once
#include <array>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "assets/wave.h"

namespace fl {

class Mixer {
public:
    static constexpr int kRate = 44100;

    // Returns the number of the voice. volume 0..1; `from`: seconds into the clip where it begins.
    int play(std::shared_ptr<const Clip> clip, float volume, bool loop, double from = 0);
    // A voice that plays what push() appends, in the given layout, and waits while there is nothing.
    int open_stream(int rate, int channels, float volume);
    void push(int voice, const std::vector<std::int16_t>& samples);
    void stop(int voice);
    // The voices there are now stand still until resume(); voices begun afterwards play. drop_held() ends them instead.
    void hold();
    void resume();
    void drop_held();
    void set_volume(int voice, float volume) { set_sides(voice, volume, volume); }
    void set_sides(int voice, float left, float right);  // the volume of each side
    bool playing(int voice) const;
    size_t voices() const;  // how many play or wait
    // Seconds of a stream that mix() has taken from it.
    double played(int voice) const;

    // Writes `frames` pairs of samples.
    void mix(std::int16_t* out, size_t frames);

private:
    struct Voice {
        int number = 0;
        std::shared_ptr<const Clip> clip;  // nullptr: a stream
        Clip stream;
        double at = 0;     // frame of the source
        size_t taken = 0;  // frames of a stream already played and forgotten
        std::array<float, 2> sides{1.0f, 1.0f};
        bool loop = false;
        bool held = false;
    };

    int add(Voice voice);
    Voice* find(int number);
    // false once the voice is over.
    static bool add_voice(Voice& voice, std::vector<float>& sum);

    mutable std::mutex lock_;
    std::vector<Voice> voices_;
    int last_ = 0;
};

}  // namespace fl
