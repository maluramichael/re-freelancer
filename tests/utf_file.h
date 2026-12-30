// A UTF file made up by a test: a tree of named nodes, the leaves with their bytes.
#pragma once
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "core/files.h"

namespace fltest {

struct Node {
    std::string name;
    fl::Bytes data;
    std::vector<Node> children;  // a folder if not empty
};

inline void set(fl::Bytes& bytes, size_t at, std::uint32_t value, size_t width = 4) {
    std::memcpy(bytes.data() + at, &value, width);
}

inline fl::Bytes utf_file(const std::vector<Node>& top) {
    constexpr std::uint32_t kHeader = 56, kEntry = 44;
    fl::Bytes nodes, names{0}, payload;
    const std::function<std::uint32_t(const Node&)> add = [&](const Node& node) {
        const auto at = static_cast<std::uint32_t>(nodes.size());
        nodes.resize(nodes.size() + kEntry);
        set(nodes, at + 4, static_cast<std::uint32_t>(names.size()));
        names.insert(names.end(), node.name.begin(), node.name.end());
        names.push_back(0);
        set(nodes, at + 8, node.children.empty() ? 0x80u : 0x10u);
        if (node.children.empty()) {
            set(nodes, at + 16, static_cast<std::uint32_t>(payload.size()));
            set(nodes, at + 24, static_cast<std::uint32_t>(node.data.size()));
            payload.insert(payload.end(), node.data.begin(), node.data.end());
        }
        std::uint32_t last = 0;
        for (const Node& child : node.children) {
            const std::uint32_t added = add(child);
            set(nodes, last ? last : at + 16, added);  // the first child, then the next of the one before
            last = added;
        }
        return at;
    };
    add({"\\", {}, top});
    fl::Bytes out{'U', 'T', 'F', ' '};
    out.resize(kHeader);
    set(out, 4, 0x101);
    set(out, 8, kHeader);
    set(out, 12, static_cast<std::uint32_t>(nodes.size()));
    set(out, 20, kEntry);
    set(out, 24, static_cast<std::uint32_t>(kHeader + nodes.size()));
    set(out, 32, static_cast<std::uint32_t>(names.size()));
    set(out, 36, static_cast<std::uint32_t>(kHeader + nodes.size() + names.size()));
    for (const fl::Bytes* part : {&nodes, &names, &payload}) out.insert(out.end(), part->begin(), part->end());
    return out;
}

}  // namespace fltest
