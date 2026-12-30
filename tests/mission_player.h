// A stand-in for the game and the player, for running a story mission to its end without flying: it keeps where
// everything is, answers what the mission asks, and when nothing else happens it does what one of the waiting
// conditions needs. It reads the conditions, it knows no mission by heart.
#pragma once
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "core/math.h"
#include "game/mission.h"

namespace fltest {

class MissionPlayer : public fl::MissionWorld {
public:
    // `things`: the objects of the system, by nickname. `base`: where the player stands at the start, "" for space.
    MissionPlayer(const std::map<std::string, fl::Vec3>& things, std::string base);
    // Runs until the mission ends or the simulated time is up.
    void play(fl::MissionRunner& runner);

    int spawned() const { return spawned_; }
    int lines() const { return lines_; }
    int objectives() const { return objectives_; }
    int music() const { return music_; }  // how often the mission changed it

    void spawn(const fl::MissionSpawn& spawn) override;
    void remove(const std::string& name, fl::MissionRemoval removal) override;
    void give_orders(const std::string& ship, const fl::MissionOrderList& orders) override;
    void place(const std::string& ship, const fl::MissionPlace& place) override;
    void set_attitude(const std::string& of, const std::string& toward, float attitude) override;
    bool position(const std::string& name, fl::Vec3& out) const override;
    float health(const std::string& name) const override;
    void say(const fl::MissionComm& comm) override;
    void show_objective(const fl::MissionObjective& objective, fl::MissionObjectiveShown shown) override;
    void permit(const fl::MissionPermit& permit) override;
    bool act(const fl::MissionAct& act) override;

private:
    void watch(const fl::MissionRunner& runner);
    bool answer(fl::MissionRunner& runner);
    bool act_on_one(fl::MissionRunner& runner);
    bool perform(fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool approach(const fl::MissionRunner& runner, const fl::MissionCall& condition);
    float way_to(const fl::MissionRunner& runner, const fl::MissionTrigger& trigger) const;
    bool reach_point(const fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool fly_through(const fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool shoot_down(fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool shoot_at(fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool on_base(fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool in_flight(fl::MissionRunner& runner, const fl::MissionCall& condition);
    void arrive(const fl::MissionRunner& runner, const std::string& system);
    void move_to(const std::string& name, const fl::Vec3& goal);
    static bool loot(fl::MissionRunner& runner, const fl::MissionCall& condition);
    std::optional<bool> move_between(fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool launch(fl::MissionRunner& runner);
    bool jump(fl::MissionRunner& runner, const fl::MissionCall& condition);
    bool land(fl::MissionRunner& runner, const std::string& base);
    std::string enemy_of(const std::string& name) const;
    bool relocate(fl::MissionRunner& runner, const std::string& base);
    bool hostile(const std::string& name) const;
    bool hunted(const std::string& name) const;
    float attitude(const std::string& of, const std::string& toward) const;
    bool there(const std::string& name) const;
    static bool leads_to_failure(const fl::Mission& mission, const fl::MissionTrigger& trigger, int depth);

    std::map<std::string, fl::Vec3> things_;  // lower-case names, as all maps here
    std::map<std::string, fl::Vec3> ships_;
    std::set<std::string> solars_;
    std::map<std::string, float> health_;
    std::map<std::string, std::map<std::string, float>> attitudes_;
    std::deque<std::string> talking_;  // lines said and not yet done
    std::set<std::string> escort_;     // who follows the player
    std::set<std::string> scenes_;     // room scripts added
    std::string base_;                 // "" in space
    std::string land_on_;              // a ForceLand not yet carried out
    std::map<const fl::MissionTrigger*, int> tries_;
    std::map<const fl::MissionTrigger*, double> since_;  // when it began to wait
    double time_ = 0;
    double landed_ = 0;  // when the player came onto the base they are on
    double moved_ = 0;   // when something last happened
    bool popup_ = false;
    int spawned_ = 0;
    int lines_ = 0;
    int objectives_ = 0;
    int music_ = 0;
};

}  // namespace fltest
