// Standing on a base: the picture of the room one is in and the buttons along the bottom that lead to the other
// rooms or back into space.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/room.h"
#include "game/room_view.h"
#include "ui/painter.h"

namespace fl {

class Visit {
public:
    enum class Step { Stay, Room, Launch };  // Room: another room, so other pictures

    // Throws std::runtime_error if the base or its start room cannot be loaded.
    Visit(const Install& install, const std::string& base, bool german);

    Scene scene(float aspect, double seconds) { return view_->scene(aspect, seconds); }
    void draw(Painter& painter) const;
    // Left and right choose, Enter takes the chosen button, digits take theirs at once (Windows key codes).
    Step press(int code);
    void point(Point share);  // of the picture, 0..1 from the top left
    Step click(Point share);
    const std::string& room() const { return room_; }  // its nickname
    int chosen() const { return static_cast<int>(chosen_); }

private:
    struct Button {
        std::string room;  // "" launches
        std::string label;
    };
    void enter(const Room& room);
    Step take(size_t index);
    int button_at(Point share) const;
    Box place(size_t index) const;  // in shares of the picture

    Install install_;
    std::string base_;
    bool german_;
    BaseRooms rooms_;
    std::string room_;
    std::unique_ptr<RoomView> view_;
    std::vector<Button> buttons_;
    size_t chosen_ = 0;
};

}  // namespace fl
