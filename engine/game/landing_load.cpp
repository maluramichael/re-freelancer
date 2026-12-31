#include "game/landing_load.h"

#include <algorithm>
#include <cstdio>
#include <system_error>
#include <utility>

#include "core/files.h"
#include "core/load_trace.h"
#include "core/text.h"
#include "game/story.h"
#include "game/voyage.h"

namespace fl {
namespace {

bool names_base(const MissionCall& condition, const std::string& base) {
    return same_name(condition.name, "BaseEnter") && !condition.args.empty() &&
           same_name(condition.args.front().text, base);
}

std::vector<std::string> arriving_scenes(const Mission& mission, const std::string& base) {
    std::vector<std::string> files;
    for (const MissionTrigger& trigger : mission.triggers) {
        if (std::none_of(trigger.conditions.begin(), trigger.conditions.end(),
                         [&](const MissionCall& condition) { return names_base(condition, base); }))
            continue;
        for (const MissionCall& action : trigger.actions)
            if (same_name(action.name, "AddRTC") && !action.args.empty()) files.push_back(action.args.front().text);
    }
    return files;
}

std::string arrival_film(const Install& install, const std::string& base, const std::string& room,
                         const std::vector<std::string>& scenes) {
    for (const std::string& file : scenes) {
        const std::string path = resolve(install.data_dir, plain_path(file));
        if (path.empty()) continue;
        for (const IniSection& section : parse_ini(read_file(path))) {
            if (!same_name(section.name, "CharacterEncounter") || !find_entry(section, "autoplay") ||
                find_entry(section, "offer"))
                continue;
            const IniEntry* location = find_entry(section, "Location");
            if (!location || location->values.size() < 2 || !same_name(location->values[0].text, base) ||
                !same_name(location->values[1].text, room))
                continue;
            const std::string action = text_value(section, "action");
            if (!action.empty()) return resolve(install.data_dir, plain_path(action));
        }
    }
    return {};
}

}  // namespace

LandingLoad::~LandingLoad() {
    if (worker_.joinable()) worker_.join();
}

void LandingLoad::start(const Install& install, const Mission& mission, const std::string& base,
                        const std::string& system) {
    if (pending()) return;
    base_ = base;
    path_.clear();
    scene_.reset();
    auto files = arriving_scenes(mission, base);
    Install source = install;
    source.log = {};
    try {
        worker_ = std::thread([this, source = std::move(source), files = std::move(files), base, system] {
            prepare(source, base, system, files);
        });
    } catch (const std::system_error& error) {
        std::printf("cannot start landing preload for %s: %s\n", base.c_str(), error.what());
    }
}

void LandingLoad::prepare(const Install& install, const std::string& base, const std::string& system,
                          const std::vector<std::string>& files) {
    if (!system.empty()) {
        try {
            const LoadTimer loading("sector_prepare", system);
            plan_.sector = std::make_unique<Sector>(load_sector(install, system));
        } catch (const std::exception& error) {
            std::printf("cannot preload sector %s: %s\n", system.c_str(), error.what());
        }
    }
    try {
        plan_.visit = prepare_visit(install, base);
        path_ = arrival_film(install, base, plan_.visit.rooms.start, files);
        if (path_.empty()) return;
        RoomAssets& assets = *plan_.visit.assets;
        scene_ = std::make_unique<SceneContent>(install, path_, false, assets);
        for (const SceneEntity& entity : scene_->script.entities)
            if (entity.kind == SceneEntityKind::Model && !entity.hidden)
                assets.find(install, lower(entity.template_name));
    } catch (const std::exception& error) {
        std::printf("cannot preload landing at %s: %s\n", base.c_str(), error.what());
    }
}

LandingPlan LandingLoad::arrive(const std::string& base) {
    if (!pending() || !same_name(base_, base)) return {};
    const LoadTimer waiting("landing_wait", base);
    worker_.join();
    return std::exchange(plan_, {});
}

std::unique_ptr<SceneContent> LandingLoad::scene(const std::string& path) {
    if (pending() || path != path_) return {};
    return std::move(scene_);
}

void Story::preload_landing() {
    if (!shot_ || shot_->time() > 0 || !voyage_.shows_films() || landing_load_.pending()) return;
    for (const MissionTrigger* trigger : runner_.waiting())
        for (const MissionCall& action : trigger->actions) {
            if (!same_name(action.name, "ForceLand") || action.args.empty()) continue;
            const std::string& base = action.args.front().text;
            landing_load_.start(install_, runner_.mission(), base, voyage_.landing_system(base));
            return;
        }
}

}  // namespace fl
