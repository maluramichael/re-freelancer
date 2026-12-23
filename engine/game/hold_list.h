// What is in the hold, as a list over the flight, with buttons to throw it out: our own drawing in the manner of the
// trader's.
#pragma once
#include <map>
#include <string>
#include <vector>

#include "data/loot.h"
#include "ui/painter.h"

namespace fl {

class HoldList {
public:
    struct Line {
        std::string item, name;
        int count = 0;
        float volume = 0;  // of one piece
    };

    explicit HoldList(bool german) : german_(german) {}

    bool open() const { return open_; }
    void show(bool open) { open_ = open; }

    // Up and down choose; minus throws out one, page down ten, delete all of it (Windows key codes). true if the key
    // was taken. What is to be thrown out goes into `out`, count 0 for nothing.
    bool press(int code, const std::vector<Line>& lines, Drop& out);
    // Of the picture, 0..1 from the top left.
    void click(Point share, const std::vector<Line>& lines, Drop& out);
    void draw(Painter& painter, const std::vector<Line>& lines, int hold) const;

private:
    bool german_;
    bool open_ = false;
    int chosen_ = 0;
};

}  // namespace fl
