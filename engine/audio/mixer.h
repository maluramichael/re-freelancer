// Mixes clips and streams into 16 bit stereo at 44100 Hz. Knows no sound card: tests read the result, output.h plays
// it. All calls are safe from several threads.
#pragma once
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "assets/wave.h"

namespace fl {

class Mixer {
public:
    static constexpr int kRate = 44100;

    // Returns the number of the voice. volume 0..1.
    int play(std::shared_ptr<const Clip> clip, float volume, bool loop);
    // A voice that plays what push() appends, in the given layout, and waits while there is nothing.
    int open_stream(int rate, int channels, float volume);
    void push(int voice, const std::vector<std::int16_t>& samples);
    void stop(int voice);
    void set_volume(int voice, float volume);
    bool playing(int voice) const;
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
        float volume = 1.0f;
        bool loop = false;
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
