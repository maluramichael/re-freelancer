// UTF reader. Layout taken from Librelancer (MIT, LibreLancer/Utf/UtfFile.cs and Node.cs) and checked against every
// file of the game (tests/test_data.cpp).
#include "assets/utf.h"

#include <cctype>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <utility>

namespace fl {
namespace {

constexpr std::uint32_t kVersion = 0x101;
constexpr std::uint32_t kFolder = 0x10;
constexpr std::uint32_t kFile = 0x80;
constexpr std::uint32_t kMinEntrySize = 28;  // up to and including the used size
constexpr int kMaxDepth = 64;

struct Reader {
    ByteView nodes;
    ByteView names;
    ByteView payload;
    std::set<std::uint32_t> visited;  // guards against loops in the node list

    UtfNode node(std::uint32_t offset, int depth) {
        if (depth > kMaxDepth) throw std::runtime_error("UTF tree too deep");
        if (!visited.insert(offset).second) throw std::runtime_error("UTF node list loops");
        const ByteView entry = nodes.sub(offset, kMinEntrySize);
        const auto flags = entry.read<std::uint32_t>(8);
        const auto target = entry.read<std::uint32_t>(16);  // first child or position of the data

        UtfNode result;
        result.name = ByteReader(names, entry.read<std::uint32_t>(4)).cstring();
        result.is_folder = (flags & kFolder) != 0;
        if (result.is_folder) {
            for (std::uint32_t next = target; next != 0; next = nodes.read<std::uint32_t>(next))
                result.children.push_back(node(next, depth + 1));
        } else if ((flags & kFile) != 0) {
            const auto used = entry.read<std::uint32_t>(24);
            if (used > 0) result.data = payload.sub(target, used);
        }
        return result;
    }
};

bool same_name(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    return true;
}

}  // namespace

const UtfNode* UtfNode::child(const std::string& child_name) const {
    for (const UtfNode& c : children)
        if (same_name(c.name, child_name)) return &c;
    return nullptr;
}

const UtfNode* UtfNode::find(const std::string& path) const {
    const UtfNode* current = this;
    size_t start = 0;
    while (current && start < path.size()) {
        size_t end = path.find_first_of("\\/", start);
        if (end == std::string::npos) end = path.size();
        if (end > start) current = current->child(path.substr(start, end - start));
        start = end + 1;
    }
    return current;
}

Utf Utf::parse(Bytes bytes) {
    Utf utf;
    utf.bytes_ = std::move(bytes);
    const ByteView file{utf.bytes_.data(), utf.bytes_.size()};
    if (file.read<std::uint32_t>(0) != 0x20465455u) throw std::runtime_error("not a UTF file");  // "UTF "
    if (file.read<std::uint32_t>(4) != kVersion) throw std::runtime_error("unknown UTF version");
    const auto node_offset = file.read<std::uint32_t>(8);
    const auto node_size = file.read<std::uint32_t>(12);
    const auto entry_size = file.read<std::uint32_t>(20);
    const auto names_offset = file.read<std::uint32_t>(24);
    const auto names_size = file.read<std::uint32_t>(32);
    const auto payload_offset = file.read<std::uint32_t>(36);
    if (entry_size < kMinEntrySize) throw std::runtime_error("UTF entry size too small");
    if (payload_offset > file.size) throw std::runtime_error("UTF data block outside the file");

    Reader reader;
    reader.nodes = file.sub(node_offset, node_size);
    reader.names = file.sub(names_offset, names_size);
    reader.payload = file.sub(payload_offset, file.size - payload_offset);
    utf.root_ = reader.node(0, 0);
    utf.node_count_ = reader.visited.size();
    return utf;
}

}  // namespace fl
