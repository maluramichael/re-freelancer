// The resource DLLs of the game hold its names (string tables) and longer descriptions (XML in HTML resources).
// The file is read as data, never loaded as a program, so this works on every platform.
#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "core/byte_view.h"

namespace fl {

struct ResourceTexts {
    std::map<std::uint32_t, std::string> names;      // string table, by id inside the DLL, UTF-8
    std::map<std::uint32_t, std::string> infocards;  // HTML resources, by id inside the DLL, UTF-8
    std::uint32_t language = 0;                      // of the first string table, as Windows numbers them (1031)
};

// Throws std::runtime_error if `file` is not a PE file or its resources are damaged. A DLL without resources is empty.
ResourceTexts parse_resource_dll(ByteView file);

}  // namespace fl
