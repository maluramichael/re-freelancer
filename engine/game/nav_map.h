// The map of the system one flies in: our own plain drawing from above with a list of the places beside it. A click
// or up and down choose a place, which becomes the ship's target, so that goto and dock work from here.
#pragma once
#include <string>
#include <vector>

#include "data/texts.h"
#include "game/space.h"
#include "ui/painter.h"

namespace fl {

// What a thing is called: its name from the game's texts, else its nickname.
std::string thing_name(const Texts& texts, const Thing& thing, bool german);

// The kinds of places, in the order of the list. The sun is drawn but cannot be chosen.
enum class PlaceKind { Waypoint, Planet, Station, Ring, Gate, Hole, Lane, Sun, None };

PlaceKind place_kind(const Thing& thing);

struct Place {
    PlaceKind kind = PlaceKind::None;
    int thing = -1;
    std::string name;
};

// What the list beside the map holds: of the trade lanes only the two ends, named after the place they lead to.
std::vector<Place> listed_places(const Sector& sector, const Texts& texts, bool german);

class NavMap {
public:
    // `texts` must live as long as the map.
    NavMap(const Texts& texts, bool german);

    bool open() const { return open_; }
    void toggle() { open_ = !open_; }
    void close() { open_ = false; }

    // Up and down choose along the list (Windows key codes). true if the key was taken.
    bool press(int code, Space& space) const;
    // Of the picture, 0..1 from the top left, on what the last draw showed. true if a place was chosen.
    bool click(Point share, Space& space) const;
    void draw(Painter& painter, const Space& space) const;
    // Where the thing can be clicked on the map of the last picture, false if it is not on it.
    bool spot(int thing, Point& share) const;

private:
    struct Hit {
        Box box{};  // in shares of the picture
        int thing = -1;
        bool ring = false;  // a lane ring gives way to any other place under the same click
    };
    struct Plot;

    void draw_lanes(const Plot& plot) const;
    void draw_marks(const Plot& plot) const;
    void draw_names(const Plot& plot) const;
    void draw_ship(const Plot& plot) const;
    void draw_list(const Plot& plot) const;
    void draw_symbol(Painter& painter, PlaceKind kind, const Box& box) const;

    const Texts& texts_;
    bool german_;
    bool open_ = false;
    Image disc_, ring_, diamond_;  // white shapes of our own, coloured when drawn
    mutable std::vector<Hit> hits_;
};

}  // namespace fl
