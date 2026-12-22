// The radio of a mission: lines are said one after another, and a window of our own names the speaker. A line takes
// as long as its sound whether that is heard or not, so a run without a sound card goes the same way.
#pragma once
#include <cstdint>
#include <deque>
#include <string>
#include <vector>

#include "audio/mixer.h"
#include "data/texts.h"
#include "data/voices.h"
#include "ui/painter.h"

namespace fl {

class Archive;

struct CommLine {
    std::string voice;          // as the mission's NPC or Act_EtherComm names it
    std::string line;           // the name of the line
    std::uint32_t speaker = 0;  // number of the speaker's name in the string tables, 0 without one
};

class Comm {
public:
    static constexpr double kMissingSeconds = 3.0;  // for a line without a sound

    // Without a mixer (nullptr) nothing is heard. All of them must live as long as this.
    Comm(Voices& voices, const Texts& texts, Mixer* mixer) : voices_(voices), texts_(texts), mixer_(mixer) {}
    ~Comm() { clear(); }
    Comm(const Comm&) = delete;
    Comm& operator=(const Comm&) = delete;
    Comm(Comm&&) = delete;
    Comm& operator=(Comm&&) = delete;

    // Appends; it starts with the next update once the lines before it have ended.
    void say(CommLine line) { waiting_.push_back(std::move(line)); }
    // Once a tick or frame; `volume` 0..1 is the setting for sounds. At most one line ends per call.
    void update(double seconds, float volume);
    // The names of the lines that have ended since the last call, oldest first.
    std::vector<std::string> take_finished();
    // true while a line is said or waits.
    bool busy() const { return talking_ || !waiting_.empty(); }
    // Drops everything; nothing of it counts as finished.
    void clear();
    // What is being said and waits, written or read back: read, it is all said again, from the start of the line.
    void io(Archive& a);
    // Over the flight HUD, on the left under the name of the system.
    void draw(Painter& painter) const;

private:
    void start(float volume);

    Voices& voices_;
    const Texts& texts_;
    Mixer* mixer_;
    std::deque<CommLine> waiting_;
    std::vector<std::string> finished_;
    CommLine said_;  // while talking_
    bool talking_ = false;
    double elapsed_ = 0, length_ = 0;
    int sound_ = 0;  // voice of the mixer
};

}  // namespace fl
