// The effects of the INI files by their [Effect] names, read when first asked for and shared by all who draw them.
#pragma once
#include <map>
#include <memory>
#include <string>

#include "data/arsenal.h"
#include "data/install.h"
#include "game/particles.h"

namespace fl {

class EffectLibrary {
public:
    explicit EffectLibrary(Install install) : install_(std::move(install)) {}

    // Kept until the library goes; nullptr if the name has no particles.
    EffectAsset* find(const std::string& name);
    const BeamStyle* beam(const std::string& name);  // nullptr if the name has none

private:
    const EffectCatalogue* catalogue();  // nullptr if the files cannot be read

    Install install_;
    bool tried_ = false;
    std::unique_ptr<EffectCatalogue> catalogue_;
    SpriteBook shapes_;  // the textures any effect may use
    std::map<std::string, std::unique_ptr<EffectAsset>> effects_;
};

}  // namespace fl
