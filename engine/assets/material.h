// Material and texture libraries (.mat, .txm, also inside .cmp and .3db).
#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "assets/texture.h"
#include "assets/utf.h"

namespace fl {

struct Material {
    std::string name;
    std::string type;     // for example "DcDt": diffuse colour and diffuse texture
    std::string texture;  // diffuse texture, lower case; "" without one
    std::uint32_t color = 0xFFFFFFFFu;
    std::uint32_t glow = 0;    // "Ec": the light it gives itself, 0 without one
    std::string glow_texture;  // "Et": added unlit to the lit surface (windows), lower case; "" without one
    float opacity = 1;         // Oc, when the material type blends
    bool two_sided = false;
};

// The finest picture of one node of a texture library, nullptr if it has none.
const UtfNode* texture_data(const UtfNode& texture);

// Collects the libraries of several files. The first definition of a name wins.
struct MaterialLibrary {
    std::map<std::uint32_t, Material> materials;  // by name_crc
    std::map<std::string, Image> textures;        // by lower-case name

    void add(const Utf& utf);
    // nullptr if unknown.
    const Material* material(std::uint32_t crc) const;
    const Image* texture(const std::string& name) const;
};

}  // namespace fl
