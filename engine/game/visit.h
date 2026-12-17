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
    enum class Step { Stay, Room, Launch, Person };  // Room: another room, so other pictures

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
    // Somebody to talk to in this room, a button of their own; another room forgets them.
    void set_people(const std::vector<std::string>& names);
    const std::string& person() const { return person_; }  // of the last Step::Person
    bool go(const std::string& room);                      // false if it cannot be entered
    // The buttons in their order (digit keys from '1'): the room each leads to, "" launches, "@name" a person.
    std::vector<std::string> buttons() const;

private:
    struct Button {
        std::string room;  // "" launches
        std::string label;
        std::string person;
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
    std::vector<std::string> people_;
    std::string person_;
    size_t fixed_ = 0;  // buttons before the people
};

}  // namespace fl
