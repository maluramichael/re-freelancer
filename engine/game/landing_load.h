// One scripted landing prepared while the mission's flight camera is still playing.
#pragma once
#include <thread>

#include "data/mission.h"
#include "game/scene_content.h"
#include "game/sector.h"
#include "game/visit.h"

namespace fl {

struct LandingPlan {
    VisitPlan visit;
    std::unique_ptr<Sector> sector;
};

class LandingLoad {
public:
    ~LandingLoad();
    bool pending() const { return worker_.joinable(); }
    void start(const Install& install, const Mission& mission, const std::string& base, const std::string& system);
    LandingPlan arrive(const std::string& base);
    std::unique_ptr<SceneContent> scene(const std::string& path);

private:
    std::string base_, path_;
    LandingPlan plan_;
    std::unique_ptr<SceneContent> scene_;
    std::thread worker_;
};

}  // namespace fl
