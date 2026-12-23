#include "game/voyage.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <stdexcept>

#include "core/text.h"
#include "game/state_io.h"

namespace fl {
namespace {

// Virtual key codes, so that the logic also builds without windows.h. The keys are those of the original.
constexpr int kEnter = 0x0D, kEscape = 0x1B, kDelete = 0x2E, kF5 = 0x74, kF9 = 0x78;
// The mouse turns the ship at full rate this far from the middle at the original's default sensitivity (50).
constexpr float kMouseReach = 0.6f;
constexpr int kDefaultSensitivity = 50;
constexpr float kDeadZone = 0.04f;
constexpr double kMessageSeconds = 6;
constexpr char kMissionLoadout[] = "msn_playerloadout";

float deflection(float from_middle, float reach) {
    if (std::fabs(from_middle) < kDeadZone) return 0;
    return std::max(-1.0f, std::min(1.0f, from_middle / reach));
}

std::string distance_text(float metres) {
    char text[32];
    if (metres < 1000)
        std::snprintf(text, sizeof(text), "%.0f m", metres);
    else
        std::snprintf(text, sizeof(text), "%.1f km", metres / 1000);
    return text;
}

std::string clock_text(double seconds) {
    char text[32];
    const int whole = static_cast<int>(seconds);
    std::snprintf(text, sizeof(text), "%02d:%02d.%d", whole / 60, whole % 60, static_cast<int>(seconds * 10) % 10);
    return text;
}

// Black above and below a picture of that shape.
void draw_bars(Painter& painter, float aspect) {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float bar = (h - w / aspect) / 2;
    if (bar <= 0) return;
    painter.fill({0, 0, w, bar}, 0xFF000000u);
    painter.fill({0, h - bar, w, bar}, 0xFF000000u);
}

}  // namespace

Voyage::Voyage(const Install& install, const Texts& texts, bool german)
    : install_(install),
      texts_(texts),
      german_(german),
      bases_(load_bases(install)),
      space_(install, load_flight_stats(install, "ge_fighter", "msn_playerloadout")),
      view_(install, "ge_fighter"),
      skirmish_(install, "ge_fighter", "msn_playerloadout"),
      player_(load_new_player(install)) {
    // The first mission flies with this ship; the equipment of a bought one replaces it.
    player_.equipment = load_mounted(install_, kMissionLoadout);
    refit();
}

void Voyage::set_player(PlayerState player) {
    bay_.shut();
    player_ = std::move(player);
    if (player_.equipment.empty()) player_.equipment = load_mounted(install_, kMissionLoadout);
    refit();
    if (!player_.reputation.empty()) skirmish_.reputation().standing.swap(player_.reputation);
    player_.reputation.clear();
    Bytes job;
    job.swap(player_.job);
    load_job(job);
}

void Voyage::refit() {
    hold_ = -1;  // of the ship, read again when needed
    std::string key = player_.ship;
    std::set<std::string> equipment;
    for (const Mounted& mounted : player_.equipment) {
        equipment.insert(mounted.item);
        key += "|" + mounted.item + "@" + mounted.hardpoint;
    }
    for (const auto& carried : player_.cargo) key += "|" + carried.first + "x" + std::to_string(carried.second);
    if (key == fitted_) return;
    try {
        space_.set_stats(load_flight_stats(install_, player_.ship, equipment));
        if (!same_name(view_ship_, player_.ship)) view_ = FlightView(install_, player_.ship);
        view_ship_ = player_.ship;
        skirmish_.refit(player_.ship, player_.equipment, player_.cargo);
        effects_.set_player(player_.ship, player_.equipment);
        bay_.set(view_.bay());
        fitted_ = key;
    } catch (const std::exception& error) {
        std::printf("ship %s: %s\n", player_.ship.c_str(), error.what());
    }
}

void Voyage::set_controls(const KeyBindings& keys, int mouse_sensitivity) {
    keys_ = keys;
    // More sensitivity: the full rate is reached nearer to the middle.
    mouse_reach_ = kMouseReach / (static_cast<float>(std::max(1, mouse_sensitivity)) / kDefaultSensitivity);
}

void Voyage::begin_mission(const std::string& name, Mixer* mixer) {
    if (job_) job_->leave();
    job_.reset();
    auto story = std::make_unique<Story>(*this, install_, texts_, name, mixer);
    mixer_ = mixer;
    story->set_german(german_);
    story->set_volume(volume_, music_volume_);
    std::string system = story->start_system();
    std::string room;
    const std::string base = story->start_base(room);
    if (!base.empty()) {
        const auto found = bases_.find(lower(base));
        if (found == bases_.end()) throw std::runtime_error("mission " + name + " begins on " + base + ", unknown");
        system = found->second.system;
    }
    if (system.empty()) throw std::runtime_error("mission " + name + " does not say where it begins");
    shut_bay();
    space_.enter(system);
    const Sector& sector = space_.sector();
    for (size_t i = 0; i < sector.things.size(); ++i)  // the ship does not begin inside a planet: at its dock then
        if (sector.things[i].dockable &&
            length(space_.ship().position - sector.things[i].object.position) < sector.things[i].radius) {
            space_.undock(static_cast<int>(i));
            break;
        }
    skirmish_.enter(space_.sector().system);
    skirmish_.join(space_);
    docked_.clear();
    visit_.reset();
    close_counter();
    ++pictures_;
    story_ = std::move(story);
    player_.worth_due = 0;
    player_.rank = std::max(player_.rank, rank_in_mission(name));
    if (!base.empty()) land(base);
    if (!room.empty()) enter_room(room);
}

void Voyage::follow_on() {
    if (!story_ || story_->runner().outcome() != MissionOutcome::Succeeded) return;
    const std::string next = next_mission(story_->name());
    const int asked = next.empty() ? 0 : worth_before(next);
    if (!next.empty() && asked == 0) {
        start_story(next);
        return;
    }
    leave_story();
    if (asked > 0) {
        player_.worth_due = worth() + asked;  // content.dll 0x06ea6280: from what the player is worth now
        to_go_ = asked;
        notify(word("Free flight: take jobs until the next mission", "Freier Flug: Jobs bis zur nächsten Mission"));
    }
    save();
}

void Voyage::start_story(const std::string& mission) {
    auto story = std::make_unique<Story>(*this, install_, texts_, mission, mixer_);
    story->set_german(german_);
    story->set_volume(volume_, music_volume_);
    if (story_) story_->finish();
    story_ = std::move(story);
    player_.worth_due = 0;
    player_.rank = std::max(player_.rank, rank_in_mission(mission));
    save();
}

// The last mission says how every group feels about the player from then on; so do those before a free flight.
void Voyage::leave_story() {
    for (const auto& standing : story_->reputation()) skirmish_.reputation().standing[standing.first] = standing.second;
    story_->finish();
    story_.reset();
}

int Voyage::worth() {
    return player_worth(player_, catalog());
}

// content.dll 0x06ea5f90: enough worth and no mission from a board, then the next one of the story begins.
void Voyage::go_on_with_story() {
    if (story_ || player_.worth_due <= 0 || player_.done.empty()) return;
    to_go_ = std::max(0, player_.worth_due - worth());
    if (to_go_ > 0 || job_) return;
    const std::string next = next_mission(player_.done.back());
    if (next.empty())
        player_.worth_due = 0;
    else
        start_story(next);
}

void Voyage::set_volume(float sound, float music) {
    volume_ = sound;
    music_volume_ = music;
    if (story_) story_->set_volume(sound, music);
}

void Voyage::launch(const std::string& place) {
    const auto base = bases_.find(lower(place));
    const std::string system = base != bases_.end() ? base->second.system : place.substr(0, place.find('_'));
    shut_bay();
    space_.enter(system);
    skirmish_.enter(space_.sector().system);
    docked_.clear();
    visit_.reset();
    close_counter();
    ++pictures_;
    if (base != bases_.end()) {
        if (story_) story_->open_dock(place);
        const int dock = space_.sector().find_base(place);
        if (dock < 0) throw std::runtime_error("no dock for " + place);
        space_.undock(dock);
        return;
    }
    const int found = space_.sector().find(place);
    if (found < 0) throw std::runtime_error("no such place: " + place);
    const Thing& thing = space_.sector().things[static_cast<size_t>(found)];
    ShipState& ship = space_.ship();
    ship = ShipState();
    ship.position = thing.object.position + Vec3{0, 0, thing.radius + 1500};
    space_.select(found);
}

// Without rooms (a damaged or unknown set) one still stands there and can launch.
void Voyage::resume_mission(const std::string& name, const std::string& trigger, Mixer* mixer, const Bytes& state) {
    begin_mission(name, mixer);
    if (trigger.empty()) return;
    const PlayerState before = player_;
    try {
        if (story_->load(state, trigger)) return;
    } catch (const std::runtime_error& error) {  // half read: all anew, then from the trigger alone
        std::printf("saved state of %s: %s\n", name.c_str(), error.what());
        skirmish_.withdraw();
        space_.clear_rules();
        set_player(before);
        begin_mission(name, mixer);
    }
    if (!story_->restore(trigger)) return;
    if (!docked_.empty() && story_->saved_on_base())
        launch(docked_);  // a launch save point is in space, not on the start base
    enter_save_system(trigger);
}

void Voyage::load(const PlayerState& player, Mixer* mixer) {
    set_player(player);
    mixer_ = mixer;
    if (!player.mission.empty()) resume_mission(player.mission, player.resume, mixer, player.state);
    if (!player.resume.empty() || player.base.empty() || same_name(docked_, player.base)) return;
    // A mission that shows no way to where it begins would wait for the player in vain on any other base.
    if (story_ && !docked_.empty() && story_->offer_system().empty()) return;
    if (player.mission.empty()) launch(player.base);
    land(player.base);
}

void Voyage::io(Archive& a) {
    std::string room = visit_ ? visit_->place() : std::string();
    std::string docked = docked_;
    PlayerState player = player_;
    bay_.give_back(player.cargo);
    a(room, docked, player);
    if (a.loading()) {
        bay_.shut();
        player_ = player;
        refit();  // before the flight and the fight come back: it changes both
    }
    space_.io(a);
    skirmish_.io(a);
    if (!a.loading()) return;
    skirmish_.repair();  // assumed: who was nearly dead when the mission saved does not come back like that
    pilot_.reset();
    map_.close();
    docked_.clear();
    visit_.reset();
    close_counter();
    ++pictures_;
    if (docked.empty()) {
        save();
        return;
    }
    land(docked);
    enter_room(room);
}

// A save point waits in its system: the player goes there.
void Voyage::enter_save_system(const std::string& trigger) {
    const std::string system = story_->system_of(trigger);
    if (system.empty() || same_name(system, space_.sector().system)) return;
    space_.enter(system);
    skirmish_.enter(space_.sector().system);
    skirmish_.join(space_);
    docked_.clear();  // begun on the base of the offer, saved in the space of another system
    visit_.reset();
    close_counter();
    ++pictures_;
}

void Voyage::land(const std::string& base) {
    // A mission puts the player on a base of another system.
    const auto found = bases_.find(lower(base));
    if (found != bases_.end() && !same_name(found->second.system, space_.sector().system)) {
        space_.enter(found->second.system);
        skirmish_.enter(space_.sector().system);
    }
    shut_bay();
    docked_ = base;
    map_.close();
    hold_list_.show(false);
    skirmish_.repair();
    ++pictures_;
    try {
        visit_ = std::make_unique<Visit>(install_, base, german_);
    } catch (const std::exception& error) {
        std::printf("rooms of %s: %s\n", base.c_str(), error.what());
        visit_.reset();
    }
    player_.base = base;
    offers_.clear();
    offers_made_ = false;
    if (!story_) skirmish_.withdraw();  // who flew with a job is gone
    if (job_) job_->landed(base);
    settle_job();
    open_counter();
    save();
}

// The mission under way goes into the save with its last save point; the player's state is the rest.
void Voyage::save() const {
    if (!save_) return;
    PlayerState state = player_;
    bay_.give_back(state.cargo);
    state.mission.clear();
    state.resume.clear();
    state.state.clear();
    if (const Reputation* reputation = skirmish_.known_reputation()) state.reputation = reputation->standing;
    if (job_) state.job = job_->save();
    if (story_ && story_->runner().outcome() == MissionOutcome::Running) {
        state.mission = story_->name();
        state.resume = story_->saved();
        if (!state.resume.empty()) state.state = story_->state();
    }
    save_(state);
}

void Voyage::note_outcome() {
    if (!story_ || story_->runner().outcome() != MissionOutcome::Succeeded) return;
    for (const std::string& done : player_.done)
        if (same_name(done, story_->name())) return;
    player_.done.push_back(story_->name());
    // The rank of the next mission, one less while the player has to earn it first (content.dll 0x06f47a30).
    const std::string next = next_mission(story_->name());
    player_.rank = std::max(player_.rank, rank_in_mission(next) - (worth_before(next) > 0 ? 1 : 0));
    pay(story_->runner().mission().reward);  // the original pays it on success, on top of what the triggers pay
    save();
}

void Voyage::close_counter() {
    trade_.reset();
    talk_.reset();
    board_.reset();
    dealer_.reset();
}

void Voyage::open_counter() {
    close_counter();
    if (visit_ && same_name(visit_->place(), "Bar")) {
        talk_ = std::make_unique<Talk>(load_patrons(install_, docked_), texts_);
        open_board();
    }
    if (visit_ && same_name(visit_->place(), "Equipment")) open_dealer(Dealer::Kind::Equipment);
    if (visit_ && same_name(visit_->place(), "ShipDealer")) open_dealer(Dealer::Kind::Ships);
    if (!visit_ || !same_name(visit_->place(), "Trader")) return;
    try {
        const int hold = load_flight_stats(install_, player_.ship, "msn_playerloadout").hold;
        trade_ = std::make_unique<Trade>(load_market(install_, texts_, docked_), hold, german_);
    } catch (const std::exception& error) {
        std::printf("trader of %s: %s\n", docked_.c_str(), error.what());
    }
}

void Voyage::open_dealer(Dealer::Kind kind) {
    try {
        catalog();
        Dealer::Stock stock;
        stock.kind = kind;
        if (kind == Dealer::Kind::Equipment) stock.gear = load_gear_offers(install_, *catalog_, docked_);
        if (kind == Dealer::Kind::Ships) stock.ships = load_ship_offers(install_, *catalog_, docked_);
        dealer_ = std::make_unique<Dealer>(*catalog_, std::move(stock), german_);
    } catch (const std::exception& error) {
        std::printf("dealer of %s: %s\n", docked_.c_str(), error.what());
    }
}

void Voyage::step(Visit::Step step) {
    if (step == Visit::Step::Room) {
        ++pictures_;
        open_counter();
    }
    if (step == Visit::Step::Launch) undock();
    if (step == Visit::Step::Person && story_) story_->choose(visit_->person());
}

void Voyage::enter_room(const std::string& room) {
    if (visit_ && visit_->go(room)) step(Visit::Step::Room);
}

void Voyage::hover(Point share) {
    if (visit_) visit_->point(share);
}

void Voyage::pick(Point share) {
    if (story_ && story_->skip_film()) return;
    if (story_ && (visit_ || !window_open()) && story_->click(share)) return;
    if (!visit_ && hold_list_.open()) {
        Drop out;
        hold_list_.click(share, hold_lines_, out);
        jettison(out.item, out.count);
        return;
    }
    if (!visit_ && map_.open()) {
        if (map_.click(share, space_)) pilot_.reset();  // a chosen target is the player's own flying
        return;
    }
    if (trade_ && trade_->click(share, player_)) {
        save();
        return;
    }
    if (dealer_ && dealer_->click(share, player_)) {
        refit();
        save();
        return;
    }
    if (board_ && board_->click(share)) {
        act_on_board();
        return;
    }
    if (talk_ && talk_->click(share)) return;
    if (visit_) step(visit_->click(share));
}

void Voyage::fly_to(const std::string& base) {
    pilot_ = std::make_unique<Pilot>(install_, base);
}

void Voyage::press(int code) {
    if (story_ && story_->skip_film()) return;
    // Story and Skirmish know their keys by the defaults; they are told the one that belongs to what was pressed.
    const int relayed = keys_.relay(code, KeyBindings::modifiers(held_));
    if (story_ && relayed && story_->press(relayed & kKeyCode)) return;
    if ((code == kEnter || code == kEscape) && films_ && story_ && story_->skip_camera()) return;
    if (visit_ && code != kF5 && code != kF9) {
        base_key(code);
        return;
    }
    if (view_key(code)) return;
    held_.insert(code);
    const int modifiers = KeyBindings::modifiers(held_);
    const auto is = [&](KeyAction action) { return keys_.matches(action, code, modifiers); };
    if (is(KeyAction::Cruise)) once_.toggle_cruise = true;
    if (is(KeyAction::EngineKill)) once_.toggle_engine = true;
    if (is(KeyAction::NextTarget)) space_.select_next(1);
    if (is(KeyAction::PrevTarget)) space_.select_next(-1);
    if (relayed) skirmish_.press(relayed & kKeyCode, (relayed & kKeyShift) != 0);
    if (is(KeyAction::Goto)) space_.order(Order::Goto);
    if (is(KeyAction::Dock)) space_.order(Order::Dock);
    if (is(KeyAction::MouseFlight)) mouse_flight_ = !mouse_flight_;
    if (code == kEnter && !docked_.empty()) undock();
    if (code == kF5) snapshot_ = {true, space_.sector().system, space_.ship(), space_.target()};
    if (code == kF9 && snapshot_.taken) {
        if (!same_name(snapshot_.system, space_.sector().system)) space_.enter(snapshot_.system);
        space_.select(snapshot_.target);
        space_.ship() = snapshot_.ship;
        docked_.clear();
        visit_.reset();
        close_counter();
        ++pictures_;
    }
}

void Voyage::base_key(int code) {
    if (trade_ && trade_->press(code, player_))
        save();
    else if (dealer_ && dealer_->press(code, player_)) {
        refit();
        save();
    } else if (board_ && board_->press(code))
        act_on_board();
    else if (!talk_ || !talk_->press(code))
        step(visit_->press(code));
}

bool Voyage::view_key(int code) {
    const int modifiers = KeyBindings::modifiers(held_);
    if (keys_.matches(KeyAction::Map, code, modifiers)) {
        map_.toggle();
        hold_list_.show(false);
    }
    if (keys_.matches(KeyAction::Inventory, code, modifiers)) toggle_hold_list();
    if (keys_.matches(KeyAction::Cockpit, code, modifiers)) view_.toggle_cockpit();
    Drop out;
    if (hold_list_.open() && hold_list_.press(code, hold_lines_, out)) {
        jettison(out.item, out.count);
        return true;
    }
    if (map_.open() && code == kDelete && job_) {
        abort_job();
        return true;
    }
    if (!map_.press(code, space_)) return false;
    pilot_.reset();
    return true;
}

void Voyage::release(int code) {
    held_.erase(code);
}

void Voyage::release_all() {
    held_.clear();
    button_ = false;
}

void Voyage::point(float x, float y) {
    pointer_x_ = x;
    pointer_y_ = y;
}

void Voyage::button(bool down) {
    button_ = down;
}

bool Voyage::cancel() {
    if (story_ && story_->skip_film()) return true;
    if (story_ && story_->cancel()) return true;
    if (films_ && story_ && story_->skip_camera()) return true;
    if (window_open()) {
        map_.close();
        hold_list_.show(false);
        return true;
    }
    const bool busy = pilot_ || (space_.current_order() != Order::None && space_.current_order() != Order::Lane);
    pilot_.reset();
    space_.order(Order::None);
    return busy;
}

Controls Voyage::controls() const {
    const auto down = [this](KeyAction action) { return keys_.held(action, held_); };
    Controls controls = once_;
    controls.throttle = (down(KeyAction::ThrottleUp) ? 1.0f : 0.0f) - (down(KeyAction::ThrottleDown) ? 1.0f : 0.0f);
    controls.strafe = (down(KeyAction::StrafeRight) ? 1.0f : 0.0f) - (down(KeyAction::StrafeLeft) ? 1.0f : 0.0f);
    controls.thruster = down(KeyAction::Thruster);
    controls.reverse = down(KeyAction::Reverse);
    // The mouse steers only by hand flight: an order must not end because the cursor lies beside the middle.
    if ((mouse_flight_ || button_) && !window_open() && space_.current_order() == Order::None) {
        controls.yaw = deflection(pointer_x_, mouse_reach_);
        controls.pitch = -deflection(pointer_y_, mouse_reach_);
    }
    return controls;
}

std::string Voyage::place_name(const std::string& base) const {
    const auto found = bases_.find(lower(base));
    const std::string name = found == bases_.end() ? "" : texts_.name(found->second.name);
    return name.empty() ? base : name;
}

void Voyage::hear(const SpaceEvent& event) {
    if (event.type == SpaceEvent::Type::Ordered || event.type == SpaceEvent::Type::LanePassed) return;
    message_until_ = space_.time() + kMessageSeconds;
    if (event.type == SpaceEvent::Type::Docked) {
        land(event.name);
        message_ = word("Docked: ", "Angedockt: ") + place_name(event.name);
        if (pilot_ && same_name(pilot_->base(), event.name)) pilot_.reset();
    } else if (event.type == SpaceEvent::Type::Jumped) {
        shut_bay();
        if (story_) story_->leave_system(space_.sector().system);
        skirmish_.enter(space_.sector().system);
        message_ = word("Jump complete", "Sprung beendet");
        enter_passage();
    } else if (event.type == SpaceEvent::Type::LaneEntered) {
        message_ = word("Trade lane", "Handelsroute");
    } else {
        message_ = word("End of the trade lane", "Ende der Handelsroute");
    }
    std::printf("flight: %.1f s, %s %s\n", space_.time(), message_.c_str(), event.name.c_str());
    std::fflush(stdout);
}

void Voyage::enter_passage() {
    effects_.jumped();
    const JumpData* jumps = effects_.jumps();
    if (!passages_ || !jumps) return;
    const auto effect = jumps->effects.find(space_.last_gate().jump_effect);
    const auto tunnel = jumps->tunnels.find(space_.last_gate().goto_tunnel);
    if (effect == jumps->effects.end() || tunnel == jumps->tunnels.end()) return;
    passage_ = tunnel->second;
    passage_effect_ = effect->second.tunnel_effect;
    passage_left_ = effect->second.out_tunnel + effect->second.in_tunnel;
    passage_time_ = 0;
}

void Voyage::undock() {
    if (story_) story_->open_dock(docked_);  // an Osiris of the mission exists only once one launches from it
    const int dock = space_.sector().find_base(docked_);
    if (dock >= 0) space_.undock(dock);
    save();
    docked_.clear();
    visit_.reset();
    close_counter();
    ++pictures_;
    message_.clear();
}

Trigger Voyage::trigger() const {
    Trigger trigger;
    trigger.fire = !window_open() && keys_.held(KeyAction::Fire, held_);
    trigger.aim = view_.aim_point(space_, {pointer_x_, pointer_y_}, skirmish_.aim_distance(space_));
    return trigger;
}

// A mission goes back to its save point. ponytail: without one (no mission, or a finished one) the original loads the
// last save; here the ship is repaired at the last base.
void Voyage::destroyed() {
    ++losses_;
    shut_bay();
    if (story_ && story_->lost()) {
        // Lost in another system than the save (M12, the way out of the lair): a kept mission has the system with it.
        if (!story_->kept()) enter_save_system(story_->saved());
        skirmish_.repair();
        pilot_.reset();
        message_ = word("Ship destroyed", "Schiff zerstört");
        message_until_ = space_.time() + kMessageSeconds;
        return;
    }
    if (job_) job_->fail();
    settle_job();
    skirmish_.withdraw();
    skirmish_.repair();
    pilot_.reset();
    if (!player_.base.empty()) {
        launch(player_.base);
        land(player_.base);
    }
    message_ = word("Ship destroyed", "Schiff zerstört");
    message_until_ = space_.time() + kMessageSeconds;
}

void Voyage::tick() {
    if (pilot_ && !skirmish_.fighting()) pilot_->think(space_);
    Helm helm{controls(), trigger()};
    skirmish_.take_over(space_, helm);
    if (story_) story_->take_over(helm);
    space_.step(helm.controls);
    once_ = Controls();
    for (const SpaceEvent& event : space_.take_events()) {
        hear(event);
        if (story_) story_->hear(event);
    }
    if (!docked_.empty()) return;
    tick_bay();
    collect_loot();
    skirmish_.tick(space_, helm.trigger);
    for (const Pickup& pickup : skirmish_.take_pickups()) {
        if (job_ && job_->take(pickup.item)) continue;  // the cargo of the job is no ware
        stow({player_.cargo, hold()}, skirmish_.loot_table(), pickup.item, pickup.count);
        list_hold();
    }
    tick_job();
    Traffic traffic{skirmish_.fight(), skirmish_.player(), {}, helm.controls.thruster};
    if (story_) traffic.riders = story_->fleet().riders();
    effects_.tick(space_, traffic);
    if (skirmish_.lost()) destroyed();
}

Scene Voyage::show(float aspect) {
    if (visit_) return visit_->scene(aspect, room_time_, story_ ? story_->film() : nullptr);
    const Mat4 hull = translation(space_.ship().position) * space_.ship().rotation;
    if (passage_left_ > 0) {
        Scene scene = view_.ship_alone(space_, aspect);
        tunnel_.add(scene, passage_, hull, passage_time_);
        effects_.draw_passage(scene, passage_effect_, hull, passage_time_);
        return scene;
    }
    StageCamera away;  // a camera of the mission looks instead of the ship's own
    const bool scripted = films_ && story_ && story_->camera(away);
    const bool inside = view_.inside() && !scripted;
    Scene scene = view_.show(space_, aspect, bay_.door(), scripted ? &away : nullptr);
    skirmish_.draw(scene, inside ? nullptr : &hull, trigger().aim);
    effects_.draw(scene, space_, inside);
    return scene;
}

void Voyage::advance(double seconds) {
    clock_ += seconds;
    if (passage_left_ > 0) {
        passage_left_ -= seconds;
        passage_time_ += seconds;
        return;
    }
    if (!docked_.empty()) {
        room_time_ += seconds;
        if (pilot_) undock();
    }
    // A stall (loading, a dragged window) must not turn into a jump.
    pending_ += std::min(seconds, 0.1) * factor_;
    while (pending_ >= kTick) {
        pending_ -= kTick;
        if (story_ && story_->paused()) break;
        if (docked_.empty()) tick();
        if (story_) story_->tick();
        note_outcome();
    }
    follow_on();
    go_on_with_story();
}

void Voyage::draw_target(Painter& painter) const {
    if (space_.target() < 0) return;
    const Thing& thing = space_.sector().things[static_cast<size_t>(space_.target())];
    float x = 0, y = 0;
    if (!view_.project(thing.object.position, x, y) || x < 0 || x > 1 || y < 0 || y > 1) return;
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const float cx = x * w, cy = y * h, half = 0.03f * h, line = std::max(1.0f, 0.003f * h);
    const std::uint32_t color = 0xFF70D0FFu;
    for (const float sx : {-1.0f, 1.0f})
        for (const float sy : {-1.0f, 1.0f}) {
            painter.fill({cx + sx * half - (sx > 0 ? half / 2 : 0), cy + sy * half, half / 2, line}, color);
            painter.fill({cx + sx * half, cy + sy * half - (sy > 0 ? half / 2 : 0), line, half / 2}, color);
        }
    const int size = static_cast<int>(0.028f * h);
    painter.text({cx + half + 6, cy - half}, thing_name(texts_, thing, german_), size, color);
    painter.text({cx + half + 6, cy - half + size},
                 distance_text(length(thing.object.position - space_.ship().position)), size, color);
}

// Speed, throttle and the state of the engines, bottom middle.
void Voyage::draw_status(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const ShipState& ship = space_.ship();
    const int size = static_cast<int>(0.04f * h);
    char speed[32];
    std::snprintf(speed, sizeof(speed), "%.0f m/s", length(ship.velocity));
    painter.text({0.5f * w - painter.text_width(speed, size) / 2, 0.84f * h}, speed, size, 0xFFFFFFFFu);
    painter.fill({0.4f * w, 0.9f * h, 0.2f * w, 0.012f * h}, 0x80203040u);
    painter.fill({0.4f * w, 0.9f * h, 0.2f * w * ship.throttle, 0.012f * h}, 0xFF70D0FFu);

    std::string state;
    if (ship.drifting) state = word("ENGINE OFF", "ANTRIEB AUS");
    if (ship.cruise >= 0)
        state = cruising(ship, space_.stats()) ? word("CRUISE", "REISEANTRIEB")
                                               : word("CRUISE CHARGING", "REISEANTRIEB LÄDT");
    if (space_.current_order() == Order::Goto) state = word("GOTO", "ANFLUG");
    if (space_.current_order() == Order::Dock) state = word("DOCKING", "ANDOCKEN");
    if (space_.current_order() == Order::Lane) state = word("TRADE LANE", "HANDELSROUTE");
    if (pilot_) state = "AUTOPILOT  " + state;
    painter.text({0.5f * w - painter.text_width(state, size) / 2, 0.92f * h}, state, size, 0xFF70D0FFu);
}

// The keys the player has set, in the order of what one needs first.
std::string Voyage::key_hint() const {
    const auto key = [this](KeyAction action) { return keys_.name(action); };
    const std::string gap = "   ";
    return key(KeyAction::MouseFlight) + word(": mouse flight", ": Maussteuerung") + gap + key(KeyAction::ThrottleUp) +
           "/" + key(KeyAction::ThrottleDown) + word(": throttle", ": Schub") + gap + key(KeyAction::Cruise) +
           word(": cruise", ": Reiseantrieb") + gap + key(KeyAction::Thruster) + word(": thruster", ": Nachbrenner") +
           gap + key(KeyAction::NextTarget) + word(": target", ": Ziel") + gap + key(KeyAction::Goto) +
           word(": goto", ": Anflug") + gap + key(KeyAction::Dock) + word(": dock", ": Andocken") + gap +
           key(KeyAction::Map) + word(": map", ": Karte") + gap + key(KeyAction::Cockpit) +
           word(": cockpit", ": Cockpit") + gap + key(KeyAction::Fire) + word(": fire", ": Feuer") + gap +
           key(KeyAction::NextEnemy) + word(": enemy", ": Gegner");
}

void Voyage::draw_room_hud(Painter& painter) const {
    if (story_ && story_->film()) {
        draw_bars(painter, story_->film()->run().lens().aspect);
        return;
    }
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    painter.text({0.01f * w, 0.01f * h}, place_name(docked_), static_cast<int>(0.028f * h), 0xFFC0D8F0u);
    draw_waiting(painter, 0.045f * h);
    if (trade_) trade_->draw(painter, player_);
    if (dealer_) dealer_->draw(painter, player_);
    if (talk_) talk_->draw(painter);
    if (board_) board_->draw(painter, job_ ? job_->objective() : "");
    visit_->draw(painter);
    if (story_) story_->draw(painter, view_);
    draw_notice(painter);
}

void Voyage::draw_waiting(Painter& painter, float top) const {
    if (story_ || player_.worth_due <= 0) return;
    const std::string text = word("Next mission: earn $ ", "Nächste Mission: noch $ ") + std::to_string(to_go_) +
                             word(" more", " verdienen");
    painter.text({0.01f * static_cast<float>(painter.width()), top}, text,
                 static_cast<int>(0.024f * static_cast<float>(painter.height())), 0xFFFFD040u);
}

void Voyage::draw_hud(Painter& painter) const {
    const auto w = static_cast<float>(painter.width()), h = static_cast<float>(painter.height());
    const int size = static_cast<int>(0.028f * h);
    if (visit_) {
        draw_room_hud(painter);
        return;
    }
    StageCamera away;
    if (films_ && story_ && story_->camera(away)) {
        draw_bars(painter, away.aspect);
        story_->draw(painter, view_);
        return;
    }
    if (map_.open()) {
        map_.draw(painter, space_);
        draw_status(painter);
        if (job_)
            painter.text({0.01f * w, 0.01f * h},
                         job_->objective() + word("   Del: abort the mission", "   Entf: Einsatz abbrechen"), size,
                         0xFFFFD040u);
        return;
    }
    draw_target(painter);
    skirmish_.draw_hud(painter, view_, space_);
    draw_status(painter);
    if (story_) story_->draw(painter, view_);
    if (job_) job_->draw(painter, view_);
    draw_notice(painter);
    if (hold_list_.open()) hold_list_.draw(painter, hold_lines_, std::max(0, hold_));
    if (mouse_flight_ || button_ || keys_.held(KeyAction::Fire, held_)) {
        const float x = 0.5f * w + pointer_x_ * 0.5f * h, y = 0.5f * h + pointer_y_ * 0.5f * h;
        painter.fill({x - 8, y - 1, 16, 2}, 0xC0FFFFFFu);
        painter.fill({x - 1, y - 8, 2, 16}, 0xC0FFFFFFu);
    }
    painter.text({0.01f * w, 0.01f * h}, texts_.name(space_.sector().name), size, 0xFFC0D8F0u);
    draw_waiting(painter, 0.045f * h);
    painter.text({0.99f * w - painter.text_width("00:00.0", size), 0.01f * h}, clock_text(space_.time()), size,
                 0xFFC0D8F0u);
    if (!docked_.empty() || space_.time() < message_until_) {
        painter.text({0.5f * w - painter.text_width(message_, size) / 2, 0.2f * h}, message_, size, 0xFFFFFFFFu);
        if (!docked_.empty()) {
            const std::string hint = word("Enter: launch", "Enter: starten");
            painter.text({0.5f * w - painter.text_width(hint, size) / 2, 0.25f * h}, hint, size, 0xFF90B8E0u);
        }
    }
    painter.text({0.01f * w, 0.965f * h}, key_hint(), static_cast<int>(0.022f * h), 0xFF707880u);
}

}  // namespace fl
