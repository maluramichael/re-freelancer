// The game's INI files: most are binary ("BINI"), a few are plain text. Both give the same sections (docs/formate.md).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/files.h"

namespace fl {

struct IniValue {
    enum class Type { Bool, Int, Float, String };
    Type type = Type::String;
    std::int32_t integer = 0;  // Bool and Int
    float real = 0.0f;         // Float
    std::string text;          // String; plain text files only have this type
};

struct IniEntry {
    std::string name;
    std::vector<IniValue> values;
};

struct IniSection {
    std::string name;
    std::vector<IniEntry> entries;
};

// Keeps order and repeated names: the game relies on both ("sounds = ..." appears many times).
// Throws std::runtime_error on a damaged BINI file.
std::vector<IniSection> parse_ini(const Bytes& bytes);

bool is_bini(const Bytes& bytes);

}  // namespace fl
