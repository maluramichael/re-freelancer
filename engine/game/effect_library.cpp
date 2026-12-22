#include "game/effect_library.h"

#include <cstdio>

#include "core/files.h"
#include "core/text.h"

namespace fl {

const EffectCatalogue* EffectLibrary::catalogue() {
    if (tried_) return catalogue_.get();
    tried_ = true;
    try {
        auto read = std::make_unique<EffectCatalogue>(load_effect_catalogue(install_));
        for (const std::string& path : read->shape_libraries) shapes_.add(Utf::parse(read_file(path)));
        catalogue_ = std::move(read);
    } catch (const std::exception& error) {
        std::printf("effects: %s\n", error.what());
    }
    return catalogue_.get();
}

EffectAsset* EffectLibrary::find(const std::string& name) {
    if (name.empty()) return nullptr;
    const std::string key = lower(name);
    const auto found = effects_.find(key);
    if (found != effects_.end()) return found->second.get();
    std::unique_ptr<EffectAsset>& asset = effects_[key];
    try {
        if (const EffectCatalogue* known = catalogue()) asset = load_effect(*known, key, &shapes_);
    } catch (const std::exception& error) {
        std::printf("effect %s: %s\n", key.c_str(), error.what());
    }
    return asset.get();
}

const BeamStyle* EffectLibrary::beam(const std::string& name) {
    if (name.empty()) return nullptr;
    const EffectCatalogue* known = catalogue();
    return known ? known->beam(name) : nullptr;
}

}  // namespace fl
