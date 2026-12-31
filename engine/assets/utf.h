// UTF, the tree container behind .utf, .cmp, .3db, .mat, .txm, .ale and more (docs/formate.md).
#pragma once
#include <string>
#include <vector>

#include "core/byte_view.h"
#include "core/files.h"

namespace fl {

class FileReader;

struct UtfNode {
    std::string name;
    bool is_folder = false;
    std::vector<UtfNode> children;          // folders only
    ByteView data;                          // files only, points into the owning Utf or loaded ranges
    size_t file_offset = 0, file_size = 0;  // leaf ranges of an index

    // Direct child by name, ignoring case. nullptr if there is none.
    const UtfNode* child(const std::string& child_name) const;
    // Path such as "VMeshLibrary/foo.vms", both slashes allowed.
    const UtfNode* find(const std::string& path) const;
};

struct UtfIndex {
    struct Entry {
        std::string name;
        std::uint32_t offset = 0;
    };
    std::vector<Entry> entries;
    Bytes names;
    size_t nodes_at = 0, nodes_size = 0, payload_at = 0;
};

// Names and node offsets of a folder's immediate children. Descendants and payload stay on disk.
UtfIndex index_utf(const FileReader& file, const std::vector<std::string>& folder);

struct UtfBranch {
    UtfBranch() = default;
    ~UtfBranch() = default;
    UtfBranch(UtfBranch&&) noexcept = default;
    UtfBranch& operator=(UtfBranch&&) noexcept = default;
    UtfBranch(const UtfBranch&) = delete;
    UtfBranch& operator=(const UtfBranch&) = delete;

    UtfNode root;
    std::vector<Bytes> payload;  // moving a buffer preserves its bytes and the views into them
};

// The returned tree's data views point into its payload.
UtfBranch read_utf_branch(const FileReader& file, const UtfIndex& index, std::uint32_t offset);

class Utf {
public:
    // Takes over the file content. Throws std::runtime_error if it is not a readable UTF file.
    static Utf parse(Bytes bytes);

    ~Utf() = default;
    Utf(Utf&&) = default;
    Utf& operator=(Utf&&) = default;
    Utf(const Utf&) = delete;  // the nodes point into bytes_
    Utf& operator=(const Utf&) = delete;

    const UtfNode& root() const { return root_; }
    size_t node_count() const { return node_count_; }

private:
    Utf() = default;
    Bytes bytes_;
    UtfNode root_;
    size_t node_count_ = 0;
};

}  // namespace fl
