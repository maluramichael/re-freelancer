// Plays the mixer off Windows, on anvil::sdl.
#include "audio/output.h"
#include "re/sdl/audio_output.h"

namespace fl {

AudioOutput::AudioOutput(Mixer& mixer)
    : device_(std::make_unique<re::sdl::AudioOutput>(
          Mixer::kRate, [&mixer](std::int16_t* out, size_t frames) { mixer.mix(out, frames); }, kBackgroundVariable)) {}

AudioOutput::~AudioOutput() = default;

bool AudioOutput::ready() const {
    return device_->has_output();
}

}  // namespace fl
