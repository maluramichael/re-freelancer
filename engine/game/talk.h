// The people of the bar. Nobody is named until the cursor is over them, then one tag at that guest: who they work for
// and who they are. Choosing them shows what they have to tell. All words come from the player's own game.
#pragma once
#include <string>
#include <vector>

#include "data/people.h"
#include "data/texts.h"
#include "ui/painter.h"

namespace fl {

// `boxes` below are where each guest is in the picture, in shares of it and in the order of the patrons, as
// RoomView::guest_boxes() gives them; no width for one who is not in it.
class Talk {
public:
    // A patron whose name the game does not have is nobody to point at.
    Talk(const std::vector<Patron>& patrons, const Texts& texts);

    // Up and down go through the people (Windows key codes).
    bool press(int code);
    void point(Point share, const std::vector<Box>& boxes);  // of the picture, 0..1 from the top left
    // true if the point is on somebody; anywhere else ends the talk.
    bool click(Point share, const std::vector<Box>& boxes);
    void draw(Painter& painter, const std::vector<Box>& boxes) const;
    size_t size() const { return tales_.size(); }
    int chosen() const { return chosen_; }
    // The one whose tag shows: under the cursor, else the chosen one; -1 for nobody.
    int tagged() const { return hovered_ >= 0 ? hovered_ : chosen_; }

private:
    struct Tale {
        std::string faction, name, words;
    };
    // Of those whose box holds the point the one whose middle is nearest, in shares of their box; -1 for none.
    int at(Point share, const std::vector<Box>& boxes) const;

    std::vector<Tale> tales_;
    int chosen_ = -1, hovered_ = -1;
};

}  // namespace fl
