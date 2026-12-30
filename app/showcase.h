// -showcase-record: the flight of the story pilot as a video of 1920x1080 at 60 pictures a second, drawn and mixed
// without a window to see and without a sound device. The current step stands at the top right.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "display.h"
#include "game/front_end.h"
#include "re/video_recorder.h"
#include "ui/painter.h"

namespace fl {

// What is filmed and with what: the flight `front` is in, `speed` game seconds into one second of video.
struct ShowcaseSetup {
    std::string file;
    double speed;
    Display& display;
    FrontEnd& front;
    Mixer& mixer;
    TextSource texts;  // for the caption
};

class Showcase {
public:
    // All of the setup must live as long as this. Throws std::runtime_error if the video cannot be opened.
    explicit Showcase(const ShowcaseSetup& setup);
    ~Showcase();
    Showcase(const Showcase&) = delete;
    Showcase& operator=(const Showcase&) = delete;
    Showcase(Showcase&&) = delete;
    Showcase& operator=(Showcase&&) = delete;

    // The run is over: with `tail` ten more seconds (after the last mission the credits roll), which a stop signal cuts
    // short, then the file is complete.
    // Throws std::runtime_error if it cannot be written.
    void finish(bool tail);

private:
    void passed(double seconds);  // of game time: the pictures that are due by now
    void draw(double seconds);    // into picture_
    void write();                 // picture_ and its sound
    std::string caption() const;

    Display& display_;
    FrontEnd& front_;
    Mixer& mixer_;
    TextCache captions_;
    re::VideoRecorder recorder_;
    double step_;     // game seconds of one picture
    double due_ = 0;  // game seconds not yet filmed
    int generation_ = -1;
    Image picture_;
    std::vector<std::int16_t> sound_;
};

}  // namespace fl
