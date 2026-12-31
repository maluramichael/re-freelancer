// Positional reads of a file at a UTF-8 path.
#pragma once
#include <cstdio>
#include <memory>

#include "core/files.h"

namespace fl {

class FileReader {
public:
    explicit FileReader(const std::string& path);
    size_t size() const { return size_; }
    size_t bytes_read() const { return bytes_read_; }
    Bytes read(size_t offset, size_t count) const;

private:
    std::string path_;
    std::unique_ptr<std::FILE, int (*)(std::FILE*)> file_;
    size_t size_ = 0;
    mutable size_t bytes_read_ = 0;
};

}  // namespace fl
