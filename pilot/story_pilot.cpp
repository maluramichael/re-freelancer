#include "story_pilot.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>

#include "core/bmp.h"
#include "core/text.h"
#include "data/dealer.h"
#include "data/save.h"
#include "data/universe.h"
#include "game/combat_pilot.h"
#include "game/way_round.h"
#include "platform/text.h"
#include "re/file.h"
#include "re/vk.h"
#include "render/soft_renderer.h"
#include "story_market.h"

namespace fltest {

float Autopilot::nearest_enemy() const {
    const fl::Battle& battle = voyage.skirmish().battle();
    const int own = voyage.skirmish().player();
    const int enemy = battle.nearest_enemy(own);
    if (!enemy) return 1e9f;
    return fl::length(battle.find(enemy)->ship.position - battle.find(own)->ship.position);
}

// The scene a room plays as the player comes in takes every key, those for the dealer's list too: it is skipped, which
// works after its first moments. It only plays where somebody watches (Voyage::show_films).
bool Autopilot::skips_entrance() {
    fl::RoomEntrance* entrance = voyage.visit()->entrance();
    if (!entrance || !entrance->film()) return false;
    voyage.press(re::kVkReturn);
    voyage.release(re::kVkReturn);
    return true;
}

// A player pays for the damage where the room offers it; asked once, the money may not be there.
bool Autopilot::pays_for_repair(const std::vector<std::string>& buttons) {
    const auto repair = std::find(buttons.begin(), buttons.end(), "!repair");
    if (repair == buttons.end() || mended) return false;
    mended = true;
    const int had = voyage.player().money;
    voyage.press('1' + static_cast<int>(repair - buttons.begin()));
    restock_cost += had - voyage.player().money;
    return true;
}

// Before taking off a player buys what the last flight used up.
void Autopilot::stock_up() {
    const bool at_dealer = fl::same_name(voyage.visit()->place(), "Equipment") && voyage.dealer();
    if (!at_dealer || stocked) return;
    const int had = voyage.player().money;
    restock(*this);
    restock_cost += had - voyage.player().money;
    stocked = true;
}

// Stands in a room: talk to who is there, else go where the plan says.
void Autopilot::on_base() {
    if (skips_entrance()) return;
    std::string wanted = room ? room(*this) : "Bar";
    if (wanted == "~") return;
    const bool talk = !talks || talks(*this);
    const bool heard = !voyage.film();  // a film of the story takes the keys too, then it is asked again later
    const std::vector<std::string> buttons = voyage.visit()->buttons();
    if (heard && pays_for_repair(buttons)) return;
    if (heard) stock_up();
    if (wanted.empty() && !stocked)
        for (const std::string& button : buttons)
            if (fl::same_name(button, "Equipment")) wanted = button;
    press_button(buttons, wanted, talk);
}

// The first person there when it talks, else the way to the wanted room unless it is there already.
void Autopilot::press_button(const std::vector<std::string>& buttons, const std::string& wanted, bool talk) {
    for (size_t i = 0; i < buttons.size(); ++i) {
        const bool person = talk && !buttons[i].empty() && buttons[i][0] == '@';
        const bool here = fl::same_name(voyage.visit()->place(), wanted);
        if (person || (!here && fl::same_name(buttons[i], wanted))) {
            voyage.press('1' + static_cast<int>(i));
            return;
        }
    }
}

void Autopilot::order_to(const std::string& nickname, int key) {
    if (voyage.space().current_order() != fl::Order::None || time < again) return;
    hands_off();  // the mouse would take the ship back from the order
    const fl::Sector& sector = voyage.space().sector();
    const int wanted = sector.find(nickname);
    for (size_t i = 0; i < sector.things.size() && voyage.space().target() != wanted; ++i) voyage.press('T');
    voyage.release('T');
    voyage.press(key);
    voyage.release(key);
    again = time + 2;
}

void Autopilot::hands_off() {
    if (!mouse_flight) return;
    voyage.press(re::kVkSpace);
    voyage.release(re::kVkSpace);
    voyage.point(0, 0);
    mouse_flight = false;
    for (const int key : {static_cast<int>('W'), static_cast<int>('S'), static_cast<int>(re::kVkTab)})
        voyage.release(key);
}

void Autopilot::fly_to_point(fl::Vec3 point, float arrive) {
    if (!mouse_flight) {
        voyage.press(re::kVkSpace);
        voyage.release(re::kVkSpace);
        mouse_flight = true;
    }
    const fl::Controls wanted = fl::fly_towards(voyage.space().ship(), voyage.space().stats(), point, arrive);
    voyage.point(wanted.yaw * 0.6f, -wanted.pitch * 0.6f);
    if (wanted.toggle_cruise) {
        voyage.press(re::kVkShift);
        voyage.press('W');
        voyage.release('W');
        voyage.release(re::kVkShift);
    }
    const bool open = wanted.throttle > 0.01f, close = wanted.throttle < -0.01f;
    open ? voyage.press('W') : voyage.release('W');
    close ? voyage.press('S') : voyage.release('S');
    wanted.thruster ? voyage.press(re::kVkTab) : voyage.release(re::kVkTab);
}

bool Autopilot::objective_place(fl::Vec3& out) const {
    const fl::MissionObjective* data = story().objective_data();
    if (!data) return false;
    const fl::Fighter* ship = data->kind == "rep_inst" ? story().fleet().fighter(data->target) : nullptr;
    if (ship) {
        out = ship->ship.position;
        return true;
    }
    out = data->position;  // a marker, or a thing of the system the mission names
    return data->kind == "navmarker" || data->kind == "rep_inst";
}

void Autopilot::fly_with(const std::string& ship) {
    if (fl::same_name(story().formation(), ship) || time < again || !story().fleet().fighter(ship)) return;
    hands_off();  // the mouse would take the ship back from the order
    for (size_t i = 0; i < story().fleet().names().size() && !fl::same_name(story().picked(), ship); ++i) {
        voyage.press('Y');
        voyage.release('Y');
    }
    voyage.press(re::kVkF4);
    voyage.release(re::kVkF4);
    again = time + 2;
}

// Repair kit and shield battery, as soon as they are used up well; one press each, then a pause for that key (a held
// key would empty the stock in a second). One pause for both left the hull without a kit right after a battery.
void Autopilot::mend() {
    const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
    if (!own) return;
    voyage.release('G');
    voyage.release('F');
    if (time >= next_repair && own->hull < own->spec.hull * mend_below) {
        voyage.press('G');
        next_repair = time + mend_pause;
    }
    const bool spare = thrifty && own->hull >= own->spec.hull * mend_below;
    if (!spare && time >= next_battery && own->shield < own->spec.shield.capacity * 0.3f && nearest_enemy() < kDanger) {
        voyage.press('F');
        next_battery = time + mend_pause;
    }
}

constexpr fl::Vec3 kSides[] = {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}, {1, 0, 0}, {0, -1, 0}, {0, 0, -1}};

// Two ships that circle each other can go on for ever without a hit (M10). A player breaks off and comes in again.
void Autopilot::break_the_circle() {
    constexpr double kPatience = 60, kBreak = 8;
    const fl::Battle& battle = voyage.skirmish().battle();
    const int id = battle.nearest_enemy(voyage.skirmish().player());
    const fl::Fighter* enemy = battle.find(id);
    const float left = enemy ? enemy->hull + enemy->shield : 0;
    if (id != duel || left < duel_left) duel_since = time;
    duel = id;
    duel_left = left;
    if (time - duel_since < kPatience) return;
    duel_since = time;
    aside = voyage.space().ship().position + kSides[static_cast<int>(time) % 6] * 3000;
    aside_until = time + kBreak;
}

bool Autopilot::draws_back(const Retreat& how) {
    constexpr float kChase = 1500;
    const fl::Battle& battle = voyage.skirmish().battle();
    const fl::Fighter* own = battle.find(voyage.skirmish().player());
    if (!own) return false;
    if (back_losses != voyage.losses()) {
        back_losses = voyage.losses();
        back_kits = own->repairs;
        back_out = back_chased = false;
    }
    const fl::Fighter* enemy = battle.find(battle.nearest_enemy(voyage.skirmish().player()));
    const fl::Vec3 at = own->ship.position;
    back_kits = std::max(back_kits, own->repairs);
    const int spent = std::min(8, std::max(2, back_kits / 3));
    if (!back_out && !back_chased && enemy && own->shield <= 0 && back_kits - own->repairs >= spent) {
        back_out = true;
        aside_until = time + how.longest;
        aside = at + fl::normalize(at - (how.away_from ? how.away_from : enemy)->ship.position) * how.distance;
    }
    if (back_out) {
        const bool there = fl::length(aside - at) < 600;
        if (!there && own->shield < own->spec.shield.capacity * 0.95f && time < aside_until) {
            fly_to_point(aside, 300.0f);
            return true;
        }
        back_out = false;
        back_chased = true;
        aside_until = 0;
    }
    if (back_chased) {
        if (enemy && fl::length(enemy->ship.position - at) < kChase) {
            voyage.skirmish().hunt(true);
            return true;
        }
        back_chased = false;
        back_kits = own->repairs;
    }
    return false;
}

void Autopilot::attack_run(const fl::Fighter& target) {
    const fl::Vec3 at = voyage.space().ship().position;
    const float distant = fl::length(target.ship.position - at);
    if (!past && distant < 180) {
        past = true;
        beyond = at + fl::transform_direction(voyage.space().ship().rotation, {0.5f, 0.3f, -1}) * 2000;
    }
    if (distant > 700) past = false;
    fly_to_point(past ? beyond : target.ship.position, 0.0f);
    voyage.press('W');
    if (distant < 1500) voyage.press(re::kVkTab);
    if (!past && distant < 800) voyage.press(re::kVkRButton);
}

void Autopilot::strike(const fl::Fighter& target, fl::Vec3 guard, float reach) {
    const fl::Vec3 at = voyage.space().ship().position, away = fl::normalize(target.ship.position - guard);
    const float distant = fl::length(target.ship.position - at), out = fl::length(target.ship.position - guard);
    const fl::Vec3 start = guard + away * (std::max(reach, out) + 600);
    const fl::Vec3 next = round_the_guard(start, guard, reach);
    const bool behind = fl::dot(fl::normalize(at - guard), away) < 0.9f;  // not yet on that side
    if (distant < 200 || fl::length(at - guard) < reach || behind) past = true;
    if (past && fl::length(start - at) < 200) past = false;
    fly_to_point(past ? round_the_walls(next) : target.ship.position, 0.0f);
    voyage.press('W');
    if (fl::length(at - guard) < reach + 1000) voyage.press(re::kVkTab);
    if (!past && distant < 1000) voyage.press(re::kVkRButton);
}

fl::Vec3 Autopilot::round_the_guard(fl::Vec3 there, fl::Vec3 guard, float reach) const {
    const fl::Vec3 at = voyage.space().ship().position, way = there - at;
    const float along = fl::dot(guard - at, way) / std::max(1.0f, fl::dot(way, way));
    if (along <= 0 || along >= 1) return there;
    const fl::Vec3 out = at + way * along - guard;
    if (fl::length(out) >= reach) return there;
    return guard + (fl::length(out) > 1 ? fl::normalize(out) : fl::Vec3{0, 1, 0}) * (reach * 1.3f);
}

fl::Vec3 Autopilot::round_the_walls(fl::Vec3 there) {
    constexpr double kLook = 1;
    constexpr float kReached = 40;
    const fl::Vec3 at = voyage.space().ship().position;
    if (time - walls_seen >= kLook) {
        const fl::Sector& sector = voyage.space().sector();
        const auto nothing_open = [](int) { return false; };
        walls_seen = time;
        detour.clear();
        if (!fl::way_is_free(sector, at, there, nothing_open)) detour = fl::way_round(sector, at, there, nothing_open);
    }
    while (!detour.empty() && fl::length(detour.front() - at) < kReached) detour.erase(detour.begin());
    return detour.empty() ? there : detour.front();
}

void Autopilot::fire_from(fl::Vec3 spot, const fl::Fighter& target) {
    const fl::Vec3 at = voyage.space().ship().position;
    if (fl::length(spot - at) > 45) return fly_to_point(spot, 20.0f);
    fly_to_point(target.ship.position, 0.0f);  // brakes and only turns the nose
    voyage.release('W');
    voyage.release(re::kVkTab);
    voyage.press('S');
    voyage.press(re::kVkRButton);
}

void Autopilot::in_space() {
    stocked = false;
    mended = false;
    mend();
    const bool fight = !(flees && flees(*this)) && nearest_enemy() < kDanger;
    voyage.skirmish().hunt(fight);
    if (fight) break_the_circle();
    if (fight || voyage.space().current_order() == fl::Order::Lane) return;
    if (flight) flight(*this);
}

// With FREELANCER_PICTURES=<folder> what the screen shows now is written there.
void Autopilot::picture(const std::string& name) const {
    picture_of(voyage, pictures + "-" + name);
}

void picture_of(fl::Voyage& voyage, const std::string& name) {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::Scene scene = voyage.show(16.0f / 9);
    fl::TextCache texts([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    fl::write_bmp(re::from_ansi(folder) + "/" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

// One line whenever the objective or the place changes.
void Autopilot::log() {
    if (!voyage.story()) return;  // between two missions, or after the last
    const std::string now = story().objective() + (voyage.docked().empty() ? "" : " on " + voyage.docked()) +
                            (story().formation().empty() ? "" : " with " + story().formation());
    if (now == said) return;
    said = now;
    std::printf("%7.1f %s\n", time, now.c_str());
    std::fflush(stdout);
    picture(story().objective() + (voyage.docked().empty() ? "" : "-base"));
}

// With FREELANCER_TRACE=<n> set: the ships every n tenths of a second, every five seconds for 1.
void Autopilot::trace() const {
    const char* set = std::getenv("FREELANCER_TRACE");
    if (!set || !voyage.story()) return;
    const long long pause = std::atoi(set) > 1 ? std::atoi(set) : 50;
    if (voyage.visit()) {
        static std::string was;
        std::string now = voyage.docked() + "/" + voyage.visit()->room() + ":";
        for (const std::string& button : voyage.visit()->buttons()) now += " " + button;
        if (now != was) std::printf("   t=%.1f %s\n", time, now.c_str());
        was = now;
        return;
    }
    if (std::llround(time * 10) % pause != 0) return;
    const fl::Vec3 at = voyage.space().ship().position;
    const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
    std::printf(
        "   t=%.1f player %.0f+%.0f kits %d/%d (%.0f %.0f %.0f) speed %.0f throttle %.2f cruise %d order %d target %d "
        "|",
        time, own ? own->hull : 0, own ? own->shield : 0, own ? own->repairs : 0, own ? own->batteries : 0, at.x, at.y,
        at.z, fl::length(voyage.space().ship().velocity), voyage.space().ship().throttle,
        voyage.space().ship().cruise >= 0, static_cast<int>(voyage.space().current_order()), voyage.space().target());
    for (const std::string& name : story().fleet().names()) {
        const fl::Fighter* ship = story().fleet().fighter(name);
        std::printf(" %s %.0f/%.0f d%.0f", name.c_str(), ship->hull, ship->spec.hull,
                    fl::length(ship->ship.position - at));
    }
    std::printf("\n");
}

// The gate to take in `from` to come towards `to`: found by walking the jump gates of the systems.
std::string gate_towards(const fl::Install& install, const std::string& from, const std::string& to) {
    static std::map<std::string, std::string> known;  // asked for at every step, and it reads many files
    const auto before = known.find(from + ">" + to);
    if (before != known.end()) return before->second;
    std::map<std::string, std::string> first_gate;  // system reached -> the gate to take in `from`
    std::vector<std::string> queue{from};
    first_gate[fl::lower(from)] = "";
    for (size_t i = 0; i < queue.size(); ++i) {
        for (const fl::SystemObject& object : fl::load_system(install, queue[i]).objects) {
            const std::string next = fl::lower(object.goto_system);
            if (object.goto_system.empty() || first_gate.count(next)) continue;
            first_gate[next] = queue[i] == from ? object.nickname : first_gate[fl::lower(queue[i])];
            queue.push_back(object.goto_system);
        }
    }
    const auto found = first_gate.find(fl::lower(to));
    return known[from + ">" + to] = found == first_gate.end() ? "" : found->second;
}

void Autopilot::take_plans(const Autopilot& other) {
    room = other.room;
    talks = other.talks;
    flees = other.flees;
    flight = other.flight;
    mend_below = other.mend_below;
    mend_pause = other.mend_pause;
    thrifty = other.thrifty;
    keeps_up = other.keeps_up;
    pictures = other.pictures;
}

void Autopilot::fly_aside() {
    mend();
    voyage.skirmish().hunt(false);
    fly_to_point(aside, 100);
    if (!back_out) return;
    // Under fire: no turn at rest, and no waiting at rest for the cruise engine.
    voyage.release('S');
    voyage.press('W');
}

// With FREELANCER_LATE=<n> the first order in space comes n tenths of a second later: every fight runs differently.
void Autopilot::start_late() {
    delayed = true;
    const char* late = std::getenv("FREELANCER_LATE");
    for (int i = (late ? std::atoi(late) : 0) + (keeps_up ? losses_seen % 20 : 0); i > 0; --i) voyage.advance(0.1);
}

// The same start later is the same flight later when a jump or a trigger puts everybody in place again (M09). With
// FREELANCER_HESITATE=<n> the pilot also gives no order for n tenths of a second at each new objective in space.
void Autopilot::hesitate_at_new_objective() {
    const char* hesitate = std::getenv("FREELANCER_HESITATE");
    if (hesitate && voyage.story() && !story().paused() && !voyage.visit() && story().objective() != hesitated_at) {
        hesitated_at = story().objective();
        hesitates = std::atoi(hesitate);
    }
}

// A loss puts everything back as it was saved: played the same way again it ends the same way. A player does not do
// that; this one first flies off to another side, a different one and for a different time after each loss.
void Autopilot::note_loss() {
    if (voyage.losses() == losses_seen) return;
    losses_seen = voyage.losses();
    std::printf("%7.1f the ship is lost, time %d\n", time, losses_seen);
    if (keeps_up) {
        delayed = false;
    } else {
        aside = voyage.space().ship().position + kSides[losses_seen % 6] * 3000;
        aside_until = time + 3 + 2 * (losses_seen % 7);
    }
}

void Autopilot::step() {
    const bool waiting_window = voyage.story() && story().paused();  // none between two missions
    if (!delayed && !waiting_window && !voyage.visit()) start_late();
    hesitate_at_new_objective();
    if (waiting_window)
        voyage.press(re::kVkReturn);
    else if (voyage.visit())
        on_base();
    else if (hesitates > 0)
        --hesitates;
    else if (time >= aside_until) {
        if (aside_until > 0) hands_off();
        aside_until = 0;
        in_space();
    } else {
        fly_aside();
    }
    voyage.advance(0.1);
    note_loss();
    time += 0.1;
    trace();
    log();
    if (shown) shown();
}

namespace {

std::string waiting(const fl::MissionRunner& runner) {
    std::string out;
    for (const fl::MissionTrigger* trigger : runner.waiting()) out += " " + trigger->nickname;
    return out;
}

}  // namespace

void buy_ship(const fl::Install& install, const fl::Texts& texts, fl::Voyage& voyage, const fl::Outfit& outfit) {
    fl::PlayerState player = fl::load_new_player(install);
    player.reputation.clear();  // the standings earned so far stay
    voyage.set_player(fl::with_outfit(std::move(player), fl::load_catalog(install, texts), outfit));
}

std::string current(const fl::Voyage& voyage) {
    return voyage.story() ? voyage.story()->name() : "";
}

Verdict play_mission(fl::Voyage& voyage, Autopilot& pilot, const std::string& mission) {
    const double start = pilot.time;
    pilot.delayed = false;
    // A run that hangs ends early: nothing new waits, no loss, no other place for that long.
    double news = pilot.time;
    std::string was;
    while (pilot.time - start < kLongest && pilot.time - news < kStandstill && current(voyage) == mission &&
           (voyage.story()->runner().outcome() == fl::MissionOutcome::Running ||
            (voyage.story()->runner().outcome() == fl::MissionOutcome::Failed && pilot.reload && pilot.reload()))) {
        pilot.step();
        if (!voyage.story()) break;  // the last mission has succeeded
        const std::string now = waiting(voyage.story()->runner()) + voyage.space().sector().system + voyage.docked() +
                                std::to_string(voyage.losses());
        if (now != was) news = pilot.time;
        was = now;
    }
    if (!voyage.story()) {  // the last mission: the story is over
        const std::vector<std::string>& done = voyage.player().done;
        return {std::find(done.begin(), done.end(), mission) != done.end(), mission + " flown to success"};
    }
    const fl::MissionRunner& runner = voyage.story()->runner();
    return {
        // after the last mission there is no next one to go on with
        current(voyage) != mission || runner.outcome() == fl::MissionOutcome::Succeeded,
        mission +
            (runner.outcome() == fl::MissionOutcome::Failed ? " FAILED " + std::to_string(runner.outcome_ids()) : "") +
            " flown to success; after " + std::to_string(static_cast<int>(pilot.time)) + " s, objective " +
            voyage.story()->objective() + ", waiting:" + waiting(runner)};
}

bool waits(const Autopilot& pilot, const char* trigger) {
    for (const fl::MissionTrigger* each : pilot.story().runner().waiting())
        if (fl::same_name(each->nickname, trigger)) return true;
    return false;
}

}  // namespace fltest
