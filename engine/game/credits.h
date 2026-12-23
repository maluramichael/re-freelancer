// The end credits of the original, which follow the last mission: its ten infocards, rolling up over space to its
// music. Everything is read from the game, nothing of it is kept here. Knows no window.
#pragma once
#include <memory>
#include <vector>

#include "audio/mixer.h"
#include "data/install.h"
#include "data/texts.h"
#include "ui/painter.h"

namespace fl {

class Credits {
public:
    // The infocards the original puts into its credits window (freelancer.exe 0x004a9790).
    static constexpr std::uint32_t kFirstCard = 0x6003F, kLastCard = 0x60048;

    Credits(const Install& install, const Texts& texts);

    const std::vector<CardLine>& lines() const { return lines_; }
    // The piece the original plays with them (compared with a recording), nullptr if the game has none.
    const std::shared_ptr<const Clip>& music() const { return music_; }
    void advance(double seconds) { time_ += seconds; }
    double seconds() const;             // until the last line has left the screen
    bool over() const;                  // all of it has gone by
    void draw(Painter& painter) const;  // the veil over the picture behind and the lines that are on the screen

private:
    std::vector<CardLine> lines_;
    std::shared_ptr<const Clip> music_;
    double time_ = 0;
};

}  // namespace fl
