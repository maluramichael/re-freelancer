// The visible objects of one star system with their models, loaded once per archetype.
#pragma once
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "assets/material.h"
#include "assets/model.h"
#include "data/system_lights.h"
#include "data/universe.h"

namespace fl {

struct Asset {
    Model model;
    MaterialLibrary materials;
};

struct Body {
    std::string nickname;
    std::string type;  // of the archetype, for example "PLANET"
    const Asset* asset = nullptr;
    Mat4 world;
    std::string loadout;               // of the object or else of the archetype, lower case
    std::vector<std::string> lasting;  // motions that run all the time, lower case
    std::string opens;                 // the motion of its dock or gate, lower case, "" for none
    bool gate = false;                 // a jump gate, which stays open for a while
};

struct Scenery {
    std::map<std::string, std::unique_ptr<Asset>> assets;  // by archetype
    std::vector<Body> bodies;
    SystemLights lights;
};

// Loads a model with its material libraries; `model` and `materials` are relative to DATA.
std::unique_ptr<Asset> load_asset(const Install& install, const Archetype& archetype);

// Objects without a known model are left out, and suns, which are drawn by effects in the game.
Scenery load_scenery(const Install& install, const StarSystem& system);

}  // namespace fl
