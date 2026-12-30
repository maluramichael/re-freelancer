#include "audio/output.h"

#include "re/background.h"

namespace fl {

AudioOutput::AudioOutput(Mixer& mixer)
    : mixer_(mixer),
      ready_(CreateEventA(nullptr, FALSE, FALSE, nullptr)),
      muted_(re::background_mode(kBackgroundVariable)) {
    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = 2;
    format.nSamplesPerSec = Mixer::kRate;
    format.wBitsPerSample = 16;
    format.nBlockAlign = 4;
    format.nAvgBytesPerSec = Mixer::kRate * 4;
    if (!ready_ || waveOutOpen(&device_, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(ready_), 0,
                               CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        device_ = nullptr;
        return;
    }
    thread_ = std::thread([this] { run(); });
}

AudioOutput::~AudioOutput() {
    stop_ = true;
    if (thread_.joinable()) {
        SetEvent(ready_);
        thread_.join();
    }
    if (device_) {
        waveOutReset(device_);
        for (Block& block : blocks_)
            if (block.header.dwFlags & WHDR_PREPARED) waveOutUnprepareHeader(device_, &block.header, sizeof(WAVEHDR));
        waveOutClose(device_);
    }
    if (ready_) CloseHandle(ready_);
}

bool AudioOutput::ready() const {
    return device_ != nullptr;
}

// Fills every block the card has finished.
void AudioOutput::run() {
    for (Block& block : blocks_) {
        block.header.lpData = reinterpret_cast<LPSTR>(block.samples.data());
        block.header.dwBufferLength = static_cast<DWORD>(block.samples.size()) * 2;
        waveOutPrepareHeader(device_, &block.header, sizeof(WAVEHDR));
        block.header.dwFlags |= WHDR_DONE;
    }
    while (!stop_) {
        for (Block& block : blocks_) {
            if (!(block.header.dwFlags & WHDR_DONE)) continue;
            mixer_.mix(block.samples.data(), kFrames);
            if (muted_) block.samples.fill(0);
            block.header.dwFlags &= ~static_cast<DWORD>(WHDR_DONE);
            waveOutWrite(device_, &block.header, sizeof(WAVEHDR));
        }
        WaitForSingleObject(ready_, 100);
    }
}

}  // namespace fl
