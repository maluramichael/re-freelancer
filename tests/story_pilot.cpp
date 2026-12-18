#include "story_pilot.h"

#include <cstdio>
#include <cstdlib>

#include "core/bmp.h"
#include "core/text.h"
#include "game/combat_pilot.h"
#include "platform/text.h"
#include "re/test.h"
#include "render/soft_renderer.h"

namespace fltest {

float Autopilot::nearest_enemy() const {
    const fl::Battle& battle = voyage.skirmish().battle();
    const int own = voyage.skirmish().player();
    const int enemy = battle.nearest_enemy(own);
    if (!enemy) return 1e9f;
    return fl::length(battle.find(enemy)->ship.position - battle.find(own)->ship.position);
}

// Stands in a room: talk to who is there, else go where the plan says.
void Autopilot::on_base() {
    const std::string wanted = room ? room(*this) : "Bar";
    if (wanted == "~") return;
    const bool talk = !talks || talks(*this);
    const std::vector<std::string> buttons = voyage.visit()->buttons();
    for (size_t i = 0; i < buttons.size(); ++i) {
        const bool person = talk && !buttons[i].empty() && buttons[i][0] == '@';
        const bool here = fl::same_name(voyage.visit()->room(), wanted);
        if (person || (!here && fl::same_name(buttons[i], wanted))) {
            voyage.press('1' + static_cast<int>(i));
            return;
        }
    }
}

void Autopilot::order_to(const std::string& nickname, int key) {
    if (voyage.space().current_order() != fl::Order::None || time < again) return;
    if (mouse_flight) {  // the mouse would take the ship back from the order
        voyage.press(kSpace);
        voyage.release(kSpace);
        voyage.point(0, 0);
        mouse_flight = false;
        for (const int key_held : {static_cast<int>('W'), static_cast<int>('S'), kTab}) voyage.release(key_held);
    }
    const fl::Sector& sector = voyage.space().sector();
    const int wanted = sector.find(nickname);
    for (size_t i = 0; i < sector.things.size() && voyage.space().target() != wanted; ++i) voyage.press('T');
    voyage.release('T');
    voyage.press(key);
    voyage.release(key);
    again = time + 2;
}

void Autopilot::fly_to_point(fl::Vec3 point, float arrive) {
    if (!mouse_flight) {
        voyage.press(kSpace);
        voyage.release(kSpace);
        mouse_flight = true;
    }
    const fl::Controls wanted = fl::fly_towards(voyage.space().ship(), voyage.space().stats(), point, arrive);
    voyage.point(wanted.yaw * 0.6f, -wanted.pitch * 0.6f);
    if (wanted.toggle_cruise) {
        voyage.press(kShift);
        voyage.press('W');
        voyage.release('W');
        voyage.release(kShift);
    }
    const bool open = wanted.throttle > 0.01f, close = wanted.throttle < -0.01f;
    open ? voyage.press('W') : voyage.release('W');
    close ? voyage.press('S') : voyage.release('S');
    wanted.thruster ? voyage.press(kTab) : voyage.release(kTab);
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
    for (size_t i = 0; i < story().fleet().names().size() && !fl::same_name(story().picked(), ship); ++i) {
        voyage.press('Y');
        voyage.release('Y');
    }
    voyage.press(kF4);
    voyage.release(kF4);
    again = time + 2;
}

// Repair kit and shield battery, as soon as they are used up well; one press each, then a pause (a held key would
// empty the stock in a second).
void Autopilot::mend() {
    const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
    if (!own) return;
    voyage.release('G');
    voyage.release('F');
    if (time < next_mend) return;
    const bool hurt = own->hull < own->spec.hull * mend_below;
    const bool bare = own->shield < own->spec.shield.capacity * 0.3f && nearest_enemy() < kDanger;
    if (hurt) voyage.press('G');
    if (bare) voyage.press('F');
    if (hurt || bare) next_mend = time + mend_pause;
}

void Autopilot::in_space() {
    mend();
    const bool fight = !(flees && flees(*this)) && nearest_enemy() < kDanger;
    voyage.skirmish().hunt(fight);
    if (fight || voyage.space().current_order() == fl::Order::Lane) return;
    if (flight) flight(*this);
}

// With FREELANCER_PICTURES=<folder> what the screen shows now is written there.
void Autopilot::picture(const std::string& name) const {
    const char* folder = std::getenv("FREELANCER_PICTURES");
    if (!folder) return;
    fl::Scene scene = voyage.show(16.0f / 9);
    fl::TextCache texts([](const std::string& text, int height) { return fl::render_text(text, height, "Arial"); });
    fl::Painter painter(scene, texts, 1280, 720);
    voyage.draw_hud(painter);
    fl::write_bmp(std::string(folder) + "/" + pictures + "-" + name + ".bmp", fl::render_software(scene, 1280, 720));
}

// One line whenever the objective or the place changes.
void Autopilot::log() {
    const std::string now = story().objective() + (voyage.docked().empty() ? "" : " on " + voyage.docked()) +
                            (story().formation().empty() ? "" : " with " + story().formation());
    if (now == said) return;
    said = now;
    std::printf("%7.1f %s\n", time, now.c_str());
    std::fflush(stdout);
    picture(story().objective() + (voyage.docked().empty() ? "" : "-base"));
}

// With FREELANCER_TRACE set: the ships every five seconds.
void Autopilot::trace() const {
    if (!std::getenv("FREELANCER_TRACE") || static_cast<long long>(time * 10) % 50 != 0) return;
    const fl::Vec3 at = voyage.space().ship().position;
    const fl::Fighter* own = voyage.skirmish().battle().find(voyage.skirmish().player());
    std::printf("   t=%.0f player %.0f+%.0f (%.0f %.0f %.0f) speed %.0f cruise %d order %d target %d |", time,
                own ? own->hull : 0, own ? own->shield : 0, at.x, at.y, at.z,
                fl::length(voyage.space().ship().velocity), voyage.space().ship().cruise >= 0,
                static_cast<int>(voyage.space().current_order()), voyage.space().target());
    for (const std::string& name : story().fleet().names()) {
        const fl::Fighter* ship = story().fleet().fighter(name);
        std::printf(" %s %.0f/%.0f d%.0f", name.c_str(), ship->hull, ship->spec.hull,
                    fl::length(ship->ship.position - at));
    }
    std::printf("\n");
}

void Autopilot::step() {
    if (story().paused())
        voyage.press(kEnter);
    else if (voyage.visit())
        on_base();
    else
        in_space();
    voyage.advance(0.1);
    time += 0.1;
    trace();
    log();
}

namespace {

std::string waiting(const fl::MissionRunner& runner) {
    std::string out;
    for (const fl::MissionTrigger* trigger : runner.waiting()) out += " " + trigger->nickname;
    return out;
}

}  // namespace

std::string current(fl::Voyage& voyage) {
    return voyage.story() ? voyage.story()->name() : "";
}

void play_through(fl::Voyage& voyage, Autopilot& pilot, const std::string& mission) {
    const double start = pilot.time;
    while (pilot.time - start < kLongest && current(voyage) == mission &&
           voyage.story()->runner().outcome() == fl::MissionOutcome::Running)
        pilot.step();
    const fl::MissionRunner& runner = voyage.story()->runner();
    re::test::check(
        current(voyage) != mission,
        mission +
            (runner.outcome() == fl::MissionOutcome::Failed ? " FAILED " + std::to_string(runner.outcome_ids()) : "") +
            " flown to success; after " + std::to_string(static_cast<int>(pilot.time)) + " s, objective " +
            voyage.story()->objective() + ", waiting:" + waiting(runner));
}

}  // namespace fltest
