// Bounds-checked little-endian reads. Every format reader goes through this: a broken or hostile file ends in an
// exception, never in a read outside the buffer.
#pragma once
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

namespace fl {

struct ByteView {
    const std::uint8_t* data = nullptr;
    size_t size = 0;

    ByteView slice(size_t offset, size_t length) const {
        if (offset > size || length > size - offset) throw std::runtime_error("read outside the data");
        return {data + offset, length};
    }

    template <class T>
    T read(size_t offset) const {
        T value;
        std::memcpy(&value, slice(offset, sizeof(T)).data, sizeof(T));
        return value;
    }

    // Zero-terminated string starting at `offset`.
    std::string cstring(size_t offset) const {
        const ByteView rest = slice(offset, offset <= size ? size - offset : 0);
        const void* end = rest.size ? std::memchr(rest.data, 0, rest.size) : nullptr;
        if (!end) throw std::runtime_error("string without terminator");
        return std::string(reinterpret_cast<const char*>(rest.data), static_cast<const char*>(end));
    }
};

}  // namespace fl
