// Node names taken from Librelancer (MIT, Utf/Mat/Material.cs, TxmFile.cs).
#include "assets/material.h"

#include <algorithm>
#include <cmath>

#include "assets/mesh.h"
#include "core/text.h"

namespace fl {
namespace {

std::string text_of(const UtfNode& node, const char* child) {
    const UtfNode* leaf = node.child(child);
    if (!leaf) return "";
    size_t length = 0;
    while (length < leaf->data.size && leaf->data.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(leaf->data.data), length);
}

// Three floats 0..1, `fallback` without them.
std::uint32_t color_of(const UtfNode& node, const char* name, std::uint32_t fallback) {
    const UtfNode* leaf = node.child(name);
    if (!leaf || leaf->data.size < 12) return fallback;
    std::uint32_t color = 0xFF000000u;
    for (int i = 0; i < 3; ++i) {
        const float value = leaf->data.read<float>(static_cast<size_t>(i) * 4);
        const float clamped = value < 0 ? 0 : value > 1 ? 1 : value;
        color |= static_cast<std::uint32_t>(std::lround(clamped * 255.0f)) << (16 - 8 * i);
    }
    return color;
}

Material read_material(const UtfNode& node) {
    Material material;
    material.name = node.name;
    material.type = text_of(node, "Type");
    material.texture = lower(text_of(node, "Dt_name"));
    material.color = color_of(node, "Dc", 0xFFFFFFFFu);
    // The original draws a type with "Et" by a class that knows no "Ec" (shading.dll 0x06eb5db0, DcDtEcEt by the map in
    // dacom.ini), and one with "Bt" by a class that knows no "Et" (0x06eb4990).
    if (material.type.find("Et") != std::string::npos && material.type.find("Bt") == std::string::npos)
        material.glow_texture = lower(text_of(node, "Et_name"));
    else
        material.glow = color_of(node, "Ec", 0) & 0xFFFFFFu;
    if (const UtfNode* opacity = node.child("Oc"); opacity && opacity->data.size >= sizeof(float)) {
        const float value = opacity->data.read<float>(0);
        if (std::isfinite(value)) material.opacity = std::clamp(value, 0.0f, 1.0f);
    }
    material.two_sided = material.type.find("Two") != std::string::npos;
    return material;
}

}  // namespace

const UtfNode* texture_data(const UtfNode& texture) {
    for (const char* name : {"MIPS", "MIP0", "MIPU"})
        if (const UtfNode* data = texture.child(name)) return data;
    return nullptr;
}

void MaterialLibrary::add(const Utf& utf) {
    if (const UtfNode* library = utf.root().child("material library"))
        for (const UtfNode& node : library->children)
            if (node.is_folder) materials.emplace(name_crc(node.name), read_material(node));
    const UtfNode* library = utf.root().child("texture library");
    if (!library) return;
    for (const UtfNode& node : library->children) {
        const UtfNode* data = texture_data(node);
        const std::string name = lower(node.name);
        // The models count v from the row that is stored first, although the TGA headers call that one the lowest.
        if (data && !textures.count(name)) textures.emplace(name, decode_texture(data->data, TgaRows::AsStored));
    }
}

const Material* MaterialLibrary::material(std::uint32_t crc) const {
    const auto found = materials.find(crc);
    return found == materials.end() ? nullptr : &found->second;
}

const Image* MaterialLibrary::texture(const std::string& name) const {
    const auto found = textures.find(lower(name));
    return found == textures.end() ? nullptr : &found->second;
}

}  // namespace fl
