// The people of the bar: their names in a list; choosing one shows what they have to tell. All words come from the
// player's own game.
#pragma once
#include <string>
#include <vector>

#include "data/people.h"
#include "data/texts.h"
#include "ui/painter.h"

namespace fl {

class Talk {
public:
    // Patrons whose texts the game does not have are left out.
    Talk(const std::vector<Patron>& patrons, const Texts& texts);

    // Up and down go through the people (Windows key codes).
    bool press(int code);
    // Of the picture, 0..1 from the top left. true if the point is on a name.
    bool click(Point share);
    void draw(Painter& painter) const;
    size_t size() const { return tales_.size(); }
    int chosen() const { return chosen_; }

private:
    struct Tale {
        std::string name;
        std::string words;
    };
    std::vector<Tale> tales_;
    int chosen_ = -1;  // nobody yet
};

}  // namespace fl
