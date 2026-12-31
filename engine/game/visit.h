// Standing on a base: the picture of the room one is in and the buttons along the bottom that lead to the other
// rooms or back into space.
#pragma once
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "data/install.h"
#include "data/room.h"
#include "game/room_entrance.h"
#include "game/room_view.h"
#include "ui/painter.h"

namespace fl {

struct VisitPlan {
    std::shared_ptr<EffectLibrary> effects;
    BaseRooms rooms;
    std::optional<Stage> stage;
    std::shared_ptr<RoomAssets> assets;
};

VisitPlan prepare_visit(const Install& install, const std::string& base);

class Visit {
public:
    enum class Step { Stay, Room, Launch, Person, Repair };  // Room: another room, so other pictures
    enum class Play { Entrance, Landing, Launch };           // a script the room plays by itself

    // Throws std::runtime_error if the base or its start room cannot be loaded. `effects`: nullptr for its own.
    Visit(const Install& install, const std::string& base, bool german,
          std::shared_ptr<EffectLibrary> effects = nullptr);
    Visit(const Install& install, const std::string& base, bool german, VisitPlan plan);

    Scene scene(float aspect, double seconds, SceneView* film = nullptr, Culling culling = Culling::Frustum);
    // The effects of the room (RoomView): a tick of them, their particles for the end of the picture, how many live.
    void step() { view_->step(); }
    void add_effects(Scene& scene) { view_->add_effects(scene); }
    size_t particles() const { return view_->particles(); }
    const std::shared_ptr<RoomAssets>& assets() const { return assets_; }
    const Stage& stage() const { return view_->stage(); }  // of the room, until one leaves it
    // The ship the player flies, from now on in every room.
    void set_ship(std::shared_ptr<const OwnShip> ship);
    const std::shared_ptr<const OwnShip>& ship() const { return ship_; }
    // What the room plays as one comes in. It waits from entering a room that has such a script until it is started or
    // passed over; entrance() is nullptr before and in rooms without.
    bool entrance_waits() const { return !waiting_.empty(); }
    void start_entrance(Mixer* mixer);
    void pass_entrance();  // one that already plays goes to its end, and a ship that takes off stays after all
    RoomEntrance* entrance() const { return entrance_.get(); }
    // The ship has just docked: the script in which it comes down waits in its room, if that has one.
    void landed();
    // Plays the script in which the ship takes off as entrance(). false if this room has none that can be read.
    bool start_launch(Mixer* mixer);
    Play plays() const { return plays_; }  // what waits or was started last
    void draw(Painter& painter) const;
    // Left and right choose, Enter takes the chosen button, digits take theirs at once (Windows key codes).
    Step press(int code);
    void point(Point share);  // of the picture, 0..1 from the top left
    Step click(Point share);
    // The guests of the bar one is in and where each was in the picture of the last scene(); others come with every
    // visit.
    const std::vector<Guest>& guests() const { return view_->guests(); }
    void seed_guests(std::uint32_t seed) { random_.seed(seed); }
    const std::vector<Box>& guest_boxes() const { return view_->guest_boxes(); }
    bool on_button(Point share) const { return button_at(share) >= 0; }
    const std::string& room() const { return room_; }  // its nickname
    const Room* room_data() const { return rooms_.room(room_); }
    // Where one stands: a counter in the room ("Trader" on a deck, the original's virtual rooms), or the room itself.
    const std::string& place() const { return counter_.empty() ? room_ : counter_; }
    int chosen() const { return static_cast<int>(chosen_); }
    // Somebody to talk to in this room, a button of their own; another room forgets them.
    void set_people(const std::vector<std::string>& names);
    const std::string& person() const { return person_; }  // of the last Step::Person
    // Rooms where the original has its repair hotspot take a button for it, the last one; "" takes it away again.
    bool offers_repair() const { return offers_repair_; }
    void set_repair(const std::string& label);
    bool go(const std::string& place);  // a room or a counter; false if it cannot be entered
    // The buttons in their order (digit keys from '1'): the place each leads to, "" launches, "@name" a person,
    // "!repair" the repair.
    std::vector<std::string> buttons() const;

private:
    struct Button {
        std::string place;  // a room or a counter in one, "" launches
        std::string label;
        std::string person;
        bool repair = false;
    };
    void list_extras();  // the people and the repair, after the fixed buttons
    void enter(const Room& room, const std::string& counter = "", std::optional<Stage> stage = {});
    void list_doors(const Room& room);  // the fixed buttons; needs room_ and counter_ of this room
    const Room* room_with(const std::string& counter) const;  // nullptr if no room of the base has it
    Step take(size_t index);
    int button_at(Point share) const;
    Box box_of(size_t index) const;  // in shares of the picture

    Install install_;
    std::string base_;
    bool german_;
    BaseRooms rooms_;
    std::string room_, counter_;
    std::shared_ptr<const OwnShip> ship_;
    std::shared_ptr<EffectLibrary> effects_;  // of all rooms: textures and effects are read once
    std::shared_ptr<RoomAssets> assets_;
    std::unique_ptr<RoomView> view_;
    std::unique_ptr<RoomEntrance> entrance_;
    std::string waiting_;  // the script to start, "" for none
    Play plays_ = Play::Entrance;
    std::vector<Button> buttons_;
    size_t chosen_ = 0;
    std::vector<std::string> people_;
    std::string person_;
    size_t fixed_ = 0;  // buttons before the people
    bool offers_repair_ = false;
    std::string repair_;  // the label of its button, "" without
    std::mt19937 random_{std::random_device{}()};
};

}  // namespace fl
