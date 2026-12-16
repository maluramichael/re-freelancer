// Node names taken from Librelancer (MIT, Utf/Mat/Material.cs, TxmFile.cs).
#include "assets/material.h"

#include <cctype>
#include <cmath>

#include "assets/mesh.h"

namespace fl {
namespace {

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::string text_of(const UtfNode& node, const char* child) {
    const UtfNode* leaf = node.child(child);
    if (!leaf) return "";
    size_t length = 0;
    while (length < leaf->data.size && leaf->data.data[length]) ++length;
    return std::string(reinterpret_cast<const char*>(leaf->data.data), length);
}

std::uint32_t color_of(const UtfNode& node) {
    const UtfNode* leaf = node.child("Dc");
    if (!leaf || leaf->data.size < 12) return 0xFFFFFFFFu;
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
    material.color = color_of(node);
    material.two_sided = material.type.find("Two") != std::string::npos;
    return material;
}

}  // namespace

void MaterialLibrary::add(const Utf& utf) {
    if (const UtfNode* library = utf.root().child("material library"))
        for (const UtfNode& node : library->children)
            if (node.is_folder) materials.emplace(name_crc(node.name), read_material(node));
    const UtfNode* library = utf.root().child("texture library");
    if (!library) return;
    for (const UtfNode& node : library->children) {
        const UtfNode* data = node.child("MIPS");
        if (!data) data = node.child("MIP0");
        if (!data) data = node.child("MIPU");
        const std::string name = lower(node.name);
        if (data && !textures.count(name)) textures.emplace(name, decode_texture(data->data));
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
