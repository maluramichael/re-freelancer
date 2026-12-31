// Keeps the immutable models and textures of the current base across room changes.
#pragma once
#include <list>
#include <variant>

#include "assets/figure.h"
#include "data/room.h"
#include "data/scenery.h"

namespace fl {

struct FigureAsset {
    Figure figure;
    MaterialLibrary materials;
};

class RoomAssets {
public:
    std::shared_ptr<const Asset> find(const Install& install, const std::string& name);
    std::shared_ptr<const FigureAsset> figure(const std::string& path);

private:
    struct Entry {
        std::string name;
        std::variant<std::shared_ptr<const Asset>, std::shared_ptr<const FigureAsset>> asset;
        size_t bytes = 0;
    };
    template <class Item, class Load>
    std::shared_ptr<const Item> get(const std::string& name, const Load& load);

    std::map<std::string, Archetype> templates_;
    std::list<Entry> recent_;
    size_t bytes_ = 0;
    bool loaded_ = false;
};

}  // namespace fl
