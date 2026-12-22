// A job taken from the board, inside a flight: leads the player to its place, brings the enemies, their platforms and
// the friends into the fight and says when it is done or lost. The offer (game/job_offer.h) is all it is made of, so a
// save holds that and whether the cargo is on board. Pay and reputation are the voyage's business.
#pragma once
#include <cstdint>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "core/files.h"
#include "data/jobs.h"
#include "game/flight_view.h"
#include "game/job_offer.h"
#include "game/skirmish.h"
#include "game/space.h"
#include "ui/painter.h"

namespace fl {

class Job {
public:
    enum class Phase { Travel, PreBattle, Chase, Battle, Loot, Return };
    enum class Outcome { Running, Done, Failed };

    // `space`, `skirmish` and `book` must outlive it.
    Job(JobOffer offer, Space& space, Skirmish& skirmish, const JobBook& book);
    // The job of a save; nullptr if the bytes are not a whole one of this version. A fight begins anew.
    static std::unique_ptr<Job> load(const Bytes& saved, Space& space, Skirmish& skirmish, const JobBook& book);
    Bytes save() const;

    void tick();  // one kTick in flight, after the fight's
    void hear(const std::vector<BattleEvent>& events);
    bool take(const std::string& item);    // something came into the hold; true if it is the cargo of the job
    void landed(const std::string& base);  // brings the cargo back
    void fail() { outcome_ = Outcome::Failed; }
    void leave();  // it is over: its mark goes

    const JobOffer& offer() const { return offer_; }
    Phase phase() const { return phase_; }
    Outcome outcome() const { return outcome_; }
    std::string objective() const;          // in the words of the game
    int target() const { return target_; }  // the ship of who is to be killed, 0 without one
    size_t enemies() const { return ships_.size(); }
    void draw(Painter& painter, const FlightView& view) const;

private:
    void go_on();  // from one phase to the next
    bool first_fight_over();
    void fight_on();  // reinforcements, and what follows the end of the battle
    void start_pre_battle();
    void start_battle();
    void reinforce();
    void bring_target(Vec3 at);
    void bring_solars();
    std::vector<int> bring_wave(const std::string& group, float difficulty, Vec3 at, int most);
    int bring_ship(const std::string& group, int rank, Vec3 at);
    void flee();        // who still flies of the first fight goes to the second
    void watch_loot();  // the crate is shot, or it drifted away
    void watch_range();
    bool won() const;
    float wave_difficulty() const;
    float from(Vec3 point) const;
    Vec3 goal() const;

    JobOffer offer_;
    Space& space_;
    Skirmish& skirmish_;
    const JobBook& book_;
    Dice dice_;
    Vec3 first_place_;  // of the first fight
    Phase phase_ = Phase::Travel;
    Outcome outcome_ = Outcome::Running;
    std::set<int> ships_, stations_, platforms_;  // the enemies that still are, by their id in the battle
    int target_ = 0;
    bool target_dead_ = false, reinforced_ = false;
    int crate_ = 0;
    float crate_hull_ = 0;
    Vec3 crate_place_;
    double since_ = 0;     // the start of the battle
    bool inside_ = false;  // the player has been in the middle of it
    double outside_ = 0;   // and how long away since
};

}  // namespace fl
