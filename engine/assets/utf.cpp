// UTF reader. Layout taken from Librelancer (MIT, LibreLancer/Utf/UtfFile.cs and Node.cs) and checked against every
// file of the game (tests/test_data.cpp).
#include "assets/utf.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <set>
#include <stdexcept>
#include <utility>

#include "core/file_reader.h"

namespace fl {
namespace {

constexpr std::uint32_t kVersion = 0x101;
constexpr std::uint32_t kFolder = 0x10;
constexpr std::uint32_t kFile = 0x80;
constexpr std::uint32_t kMinEntrySize = 28;  // up to and including the used size
constexpr int kMaxDepth = 64;

struct Header {
    size_t nodes = 0, node_size = 0, names = 0, name_size = 0, payload = 0;
};

Header read_header(ByteView file) {
    if (file.read<std::uint32_t>(0) != 0x20465455u) throw std::runtime_error("not a UTF file");
    if (file.read<std::uint32_t>(4) != kVersion) throw std::runtime_error("unknown UTF version");
    if (file.read<std::uint32_t>(20) < kMinEntrySize) throw std::runtime_error("UTF entry size too small");
    return {file.read<std::uint32_t>(8), file.read<std::uint32_t>(12), file.read<std::uint32_t>(24),
            file.read<std::uint32_t>(32), file.read<std::uint32_t>(36)};
}

struct Reader {
    ByteView nodes;
    ByteView names;
    ByteView payload;
    size_t first_data = 0;
    size_t data_size = 0;
    const FileReader* file = nullptr;
    size_t nodes_at = 0, nodes_size = 0;
    Bytes scratch;
    std::set<std::uint32_t> visited;  // guards against loops in the node list

    ByteView entry(std::uint32_t offset) {
        if (!file) return nodes.sub(offset, kMinEntrySize);
        if (offset > nodes_size || kMinEntrySize > nodes_size - offset)
            throw std::runtime_error("UTF node outside the directory");
        scratch = file->read(nodes_at + offset, kMinEntrySize);
        return {scratch.data(), scratch.size()};
    }

    UtfNode node(std::uint32_t offset, int depth, std::uint32_t* sibling = nullptr) {
        if (depth > kMaxDepth) throw std::runtime_error("UTF tree too deep");
        if (!visited.insert(offset).second) throw std::runtime_error("UTF node list loops");
        const ByteView record = entry(offset);
        if (sibling) *sibling = record.read<std::uint32_t>(0);
        const auto flags = record.read<std::uint32_t>(8);
        const auto target = record.read<std::uint32_t>(16);  // first child or position of the data

        UtfNode result;
        result.name = ByteReader(names, record.read<std::uint32_t>(4)).cstring();
        result.is_folder = (flags & kFolder) != 0;
        if (result.is_folder) {
            for (std::uint32_t next = target; next != 0;) result.children.push_back(node(next, depth + 1, &next));
        } else if ((flags & kFile) != 0) {
            const auto used = record.read<std::uint32_t>(24);
            if (used) {
                if (target > data_size || used > data_size - target)
                    throw std::runtime_error("UTF leaf outside the data block");
                if (payload.data)
                    result.data = payload.sub(target, used);
                else {
                    result.file_offset = first_data + target;
                    result.file_size = used;
                }
            }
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
    const Header head = read_header(file);
    if (head.payload > file.size) throw std::runtime_error("UTF data block outside the file");

    Reader reader;
    reader.nodes = file.sub(head.nodes, head.node_size);
    reader.names = file.sub(head.names, head.name_size);
    reader.payload = file.sub(head.payload, file.size - head.payload);
    reader.data_size = reader.payload.size;
    utf.root_ = reader.node(0, 0);
    utf.node_count_ = reader.visited.size();
    return utf;
}

namespace {

std::vector<UtfIndex::Entry> children_at(ByteView nodes, ByteView names, std::uint32_t parent) {
    const ByteView folder = nodes.sub(parent, kMinEntrySize);
    if ((folder.read<std::uint32_t>(8) & kFolder) == 0) return {};
    std::vector<UtfIndex::Entry> children;
    std::set<std::uint32_t> visited;
    for (auto next = folder.read<std::uint32_t>(16); next != 0;) {
        if (!visited.insert(next).second) throw std::runtime_error("UTF node list loops");
        const ByteView entry = nodes.sub(next, kMinEntrySize);
        children.push_back({ByteReader(names, entry.read<std::uint32_t>(4)).cstring(), next});
        next = entry.read<std::uint32_t>(0);
    }
    return children;
}

}  // namespace

UtfIndex index_utf(const FileReader& file, const std::vector<std::string>& folder) {
    const Bytes header = file.read(0, 40);
    const Header head = read_header({header.data(), header.size()});
    constexpr size_t kDirectoryLimit = 32 * 1024 * 1024;
    if (head.payload > file.size() || head.nodes > head.payload || head.names > head.payload ||
        head.node_size > head.payload - head.nodes || head.name_size > head.payload - head.names ||
        head.node_size > kDirectoryLimit || head.name_size > kDirectoryLimit)
        throw std::runtime_error("invalid UTF directory");

    const Bytes nodes = file.read(head.nodes, head.node_size);
    UtfIndex result;
    result.nodes_at = head.nodes;
    result.nodes_size = head.node_size;
    result.payload_at = head.payload;
    result.names = file.read(head.names, head.name_size);
    const ByteView names{result.names.data(), result.names.size()};
    const ByteView records{nodes.data(), nodes.size()};
    std::uint32_t parent = 0;
    for (const std::string& name : folder) {
        const auto children = children_at(records, names, parent);
        const auto found = std::find_if(children.begin(), children.end(),
                                        [&](const UtfIndex::Entry& child) { return same_name(child.name, name); });
        if (found == children.end()) return result;
        parent = found->offset;
    }
    result.entries = children_at(records, names, parent);
    return result;
}

namespace {

void fill_branch(const FileReader& file, UtfNode& node, std::vector<Bytes>& storage, size_t& remaining) {
    if (node.file_size) {
        if (node.file_size > remaining) throw std::runtime_error("UTF branch is too large");
        remaining -= node.file_size;
        storage.push_back(file.read(node.file_offset, node.file_size));
        node.data = {storage.back().data(), storage.back().size()};
    }
    for (UtfNode& child : node.children) fill_branch(file, child, storage, remaining);
}

}  // namespace

UtfBranch read_utf_branch(const FileReader& file, const UtfIndex& index, std::uint32_t offset) {
    if (index.payload_at > file.size()) throw std::runtime_error("UTF payload outside the file");
    Reader reader;
    reader.names = {index.names.data(), index.names.size()};
    reader.first_data = index.payload_at;
    reader.data_size = file.size() - index.payload_at;
    reader.file = &file;
    reader.nodes_at = index.nodes_at;
    reader.nodes_size = index.nodes_size;
    UtfBranch branch;
    branch.root = reader.node(offset, 0);
    size_t remaining = std::min<size_t>(file.size(), 32 * 1024 * 1024);
    fill_branch(file, branch.root, branch.payload, remaining);
    return branch;
}

}  // namespace fl
