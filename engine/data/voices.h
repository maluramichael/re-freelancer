// The spoken lines of the player's game: DATA/AUDIO/<voice>.utf holds one sound per line, and the files Freelancer.ini
// lists as "voices" say how loud each one is (docs/formate.md, voices).
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "assets/utf.h"
#include "assets/wave.h"
#include "data/install.h"

namespace fl {

// The number by which a voice file names a line: the game's ID of the name, in any case.
std::uint32_t line_id(const std::string& name);

struct VoiceLine {
    std::shared_ptr<const Clip> clip;  // nullptr if there is no such line
    float gain = 1;                    // factor for the mixer

    double seconds() const { return clip ? clip->seconds() : 0.0; }
};

class Voices {
public:
    explicit Voices(const Install& install);
    // `voice` and `line` as a mission names them. A voice's file is read on first use and kept; the line is decoded
    // on every call.
    VoiceLine find(const std::string& voice, const std::string& line);

private:
    const Utf* file(const std::string& voice);

    std::string data_dir_;
    std::map<std::string, std::unique_ptr<Utf>> files_;              // by voice in lower case, nullptr if unreadable
    std::map<std::string, std::map<std::uint32_t, float>> decibel_;  // by voice in lower case and line_id
};

}  // namespace fl
