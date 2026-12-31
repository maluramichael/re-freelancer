// How the factions stand to the player, as a list with a bar each over the flight or the room: our own drawing in the
// manner of the hold's. It only reads.
#pragma once
#include <string>
#include <vector>

#include "data/jobs.h"
#include "data/reputation.h"
#include "data/texts.h"
#include "ui/painter.h"

namespace fl {

class StandingList {
public:
    struct Line {
        std::string name;
        float standing = 0;  // -1..1
    };

    explicit StandingList(bool german) : german_(german) {}

    bool open() const { return open_; }
    void show(bool open) { open_ = open; }
    void feed(std::vector<Line> lines);

    // Up and down choose, page up and page down a page (Windows key codes). true if the key was taken.
    bool press(int code);
    // Of the picture, 0..1 from the top left.
    void click(Point share);
    void draw(Painter& painter) const;

private:
    bool german_;
    bool open_ = false;
    int chosen_ = 0;
    std::vector<Line> lines_;
};

// Every faction the player has a standing with and that has a name to show, from friend to enemy.
std::vector<StandingList::Line> standing_lines(const Reputation& reputation, const JobBook& book, const Texts& texts);

}  // namespace fl
