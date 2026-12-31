#include "game/visit.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <stdexcept>
#include <utility>

#include "core/load_trace.h"
#include "core/text.h"
#include "re/vk.h"

namespace fl {
namespace {

constexpr float kTop = 0.9f, kHigh = 0.065f, kWide = 0.17f, kGap = 0.008f;

// Our own names for the rooms; a room of another name keeps that.
std::string room_label(const std::string& room, bool german) {
    struct Name {
        const char* room;
        const char* english;
        const char* german;
    };
    static const Name names[] = {
        {"Bar", "Bar", "Bar"},
        {"Trader", "Trader", "Händler"},
        {"ShipDealer", "Ships", "Schiffe"},
        {"Equipment", "Equipment", "Ausrüstung"},
        {"Cityscape", "City", "Stadt"},
        {"Planetscape", "Outside", "Draußen"},
        {"Deck", "Deck", "Deck"},
    };
    for (const Name& name : names) {
        if (same_name(room, name.room)) return german ? name.german : name.english;
    }
    return room;
}

}  // namespace

VisitPlan prepare_visit(const Install& install, const std::string& base) {
    VisitPlan plan;
    plan.rooms = load_base_rooms(install, base);
    const Room* start = plan.rooms.room(plan.rooms.start);
    if (!start) throw std::runtime_error("no start room on " + base);
    const LoadTimer loading("room_prepare", start->nickname);
    plan.stage = load_stage(install, *start);
    plan.assets = std::make_shared<RoomAssets>();
    for (const StageModel& model : plan.stage->models) plan.assets->find(install, model.petal);
    return plan;
}

Visit::Visit(const Install& install, const std::string& base, bool german, std::shared_ptr<EffectLibrary> effects)
    : Visit(install, base, german, VisitPlan{std::move(effects)}) {}

Visit::Visit(const Install& install, const std::string& base, bool german, VisitPlan plan)
    : install_(install),
      base_(base),
      german_(german),
      rooms_(plan.stage ? std::move(plan.rooms) : load_base_rooms(install, base)),
      effects_(plan.effects ? std::move(plan.effects) : std::make_shared<EffectLibrary>(install)),
      assets_(plan.assets ? std::move(plan.assets) : std::make_shared<RoomAssets>()) {
    const Room* start = rooms_.room(rooms_.start);
    if (!start) throw std::runtime_error("no start room on " + base);
    enter(*start, "", std::move(plan.stage));
}

// Launch, then every other room and counter the hotspots of this room lead to, each once.
void Visit::list_doors(const Room& room) {
    buttons_ = {{"", german_ ? "Start" : "Launch", ""}};
    for (const Hotspot& hotspot : room.hotspots) {
        const bool here = same_name(hotspot.behavior, "VirtualRoom");
        if (!here && !same_name(hotspot.behavior, "ExitDoor")) continue;
        const Room* target = rooms_.room(hotspot.room);
        std::string place = here ? hotspot.room : hotspot.counter;
        if (place.empty() && target) place = target->nickname;
        const bool listed =
            std::any_of(buttons_.begin(), buttons_.end(), [&](const Button& b) { return same_name(b.place, place); });
        if (place.empty() || listed || same_name(place, this->place()) || (!here && !target)) continue;
        buttons_.push_back({place, room_label(place, german_), ""});
    }
}

void Visit::enter(const Room& room, const std::string& counter, std::optional<Stage> stage) {
    if (!view_ || !same_name(room.nickname, room_)) {
        const LoadTimer loading("room", room.nickname);
        RoomSetup setup{effects_, assets_, stage ? std::move(*stage) : load_stage(install_, room)};
        view_ =
            std::make_unique<RoomView>(install_, room, load_fixtures(install_, base_, room.nickname), std::move(setup));
        view_->set_ship(ship_);
        entrance_.reset();
        waiting_ = room.entrance;
        plays_ = Play::Entrance;
        if (same_name(room.nickname, "Bar"))
            view_->seat(install_,
                        seat_guests(load_crowd(install_, base_, room.nickname), view_->stage().markers, random_));
    }
    room_ = room.nickname;
    counter_ = counter;
    list_doors(room);
    chosen_ = 0;
    fixed_ = buttons_.size();
    people_.clear();
    repair_.clear();
    offers_repair_ = std::any_of(room.hotspots.begin(), room.hotspots.end(),
                                 [](const Hotspot& h) { return same_name(h.behavior, "Repair"); });
}

Scene Visit::scene(float aspect, double seconds, SceneView* film, Culling culling) {
    Scene scene = view_->scene(aspect, seconds, film, culling);
    if (entrance_ && !entrance_->film()) entrance_->add(scene);
    return scene;
}

void Visit::start_entrance(Mixer* mixer) {
    const std::string script = std::exchange(waiting_, {});
    entrance_.reset();
    try {
        entrance_ = std::make_unique<RoomEntrance>(install_, stage(), script, ship_, assets_);
        if (mixer) entrance_->hear_with(install_, *mixer);
    } catch (const std::exception& error) {  // a room without it is still a room
        std::printf("room %s: %s\n", room_.c_str(), error.what());
    }
}

void Visit::pass_entrance() {
    waiting_.clear();
    if (entrance_) entrance_->finish();
    plays_ = Play::Entrance;
}

void Visit::landed() {
    if (!ship_ || room_data()->landing.empty()) return;
    waiting_ = room_data()->landing;
    plays_ = Play::Landing;
}

bool Visit::start_launch(Mixer* mixer) {
    if (!ship_ || room_data()->launching.empty()) return false;
    waiting_ = room_data()->launching;
    plays_ = Play::Launch;
    start_entrance(mixer);
    return entrance_ != nullptr;
}

void Visit::set_ship(std::shared_ptr<const OwnShip> ship) {
    ship_ = std::move(ship);
    view_->set_ship(ship_);
}

const Room* Visit::room_with(const std::string& counter) const {
    for (const Room& room : rooms_.rooms)
        for (const Hotspot& hotspot : room.hotspots)
            if (same_name(hotspot.behavior, "VirtualRoom") && same_name(hotspot.room, counter)) return &room;
    return nullptr;
}

void Visit::set_people(const std::vector<std::string>& names) {
    if (names == people_) return;
    people_ = names;
    list_extras();
}

void Visit::set_repair(const std::string& label) {
    if (label == repair_ || (!offers_repair_ && !label.empty())) return;
    repair_ = label;
    list_extras();
}

void Visit::list_extras() {
    buttons_.resize(fixed_);
    for (const std::string& name : people_) {
        std::string label = name;
        if (!label.empty()) label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
        buttons_.push_back({"", label, name});
    }
    if (!repair_.empty()) buttons_.push_back({"", repair_, "", true});
    chosen_ = std::min(chosen_, buttons_.size() - 1);
}

bool Visit::go(const std::string& place) {
    const Room* target = rooms_.room(place);
    const std::string counter = target ? "" : place;
    if (!target) target = room_with(place);
    if (!target) return false;
    try {
        enter(*target, counter);
    } catch (const std::exception& error) {
        // A room that cannot be built leaves the player where they are.
        std::printf("room %s: %s\n", target->nickname.c_str(), error.what());
        return false;
    }
    return true;
}

std::vector<std::string> Visit::buttons() const {
    std::vector<std::string> out;
    out.reserve(buttons_.size());
    for (const Button& button : buttons_)
        out.push_back(button.repair ? "!repair" : button.person.empty() ? button.place : "@" + button.person);
    return out;
}

Visit::Step Visit::take(size_t index) {
    if (index >= buttons_.size()) return Step::Stay;
    if (buttons_[index].repair) return Step::Repair;
    if (!buttons_[index].person.empty()) {
        person_ = buttons_[index].person;
        return Step::Person;
    }
    if (buttons_[index].place.empty()) return Step::Launch;
    const std::string target = buttons_[index].place;  // entering builds new buttons
    return go(target) ? Step::Room : Step::Stay;
}

Visit::Step Visit::press(int code) {
    const size_t count = buttons_.size();
    if (code == re::kVkLeft) chosen_ = (chosen_ + count - 1) % count;
    if (code == re::kVkRight) chosen_ = (chosen_ + 1) % count;
    if (code == re::kVkReturn) return take(chosen_);
    if (code >= '1' && code <= '9') return take(static_cast<size_t>(code - '1'));
    return Step::Stay;
}

Box Visit::box_of(size_t index) const {
    const float count = static_cast<float>(buttons_.size());
    const float wide = std::min(kWide, (1.0f - kGap * count) / count);
    const float left = 0.5f - (count * wide + (count - 1) * kGap) / 2;
    return {left + static_cast<float>(index) * (wide + kGap), kTop, wide, kHigh};
}

int Visit::button_at(Point share) const {
    for (size_t i = 0; i < buttons_.size(); ++i) {
        const Box box = box_of(i);
        if (share.x >= box.x && share.x < box.x + box.w && share.y >= box.y && share.y < box.y + box.h)
            return static_cast<int>(i);
    }
    return -1;
}

void Visit::point(Point share) {
    const int found = button_at(share);
    if (found >= 0) chosen_ = static_cast<size_t>(found);
}

Visit::Step Visit::click(Point share) {
    const int found = button_at(share);
    return found < 0 ? Step::Stay : take(static_cast<size_t>(found));
}

void Visit::draw(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.032f * h);
    for (size_t i = 0; i < buttons_.size(); ++i) {
        const Box box = box_of(i);
        const bool chosen = i == chosen_;
        painter.fill({box.x * w, box.y * h, box.w * w, box.h * h}, chosen ? 0xD0204878u : 0xA0101828u);
        const std::string& label = buttons_[i].label;
        const int fitted = fitting(painter, label, size, box.w * w * 0.92f);
        painter.text({(box.x + box.w / 2) * w - painter.text_width(label, fitted) / 2,
                      (box.y + box.h / 2) * h - static_cast<float>(fitted) / 2},
                     label, fitted, chosen ? 0xFFFFFFFFu : 0xFF90B8E0u);
    }
}

}  // namespace fl
