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

// First entry of that name, ignoring case. nullptr if there is none.
const IniEntry* find_entry(const IniSection& section, const char* name);
// Text of the first value of that entry, "" if there is none.
std::string text_value(const IniSection& section, const char* name);
// A value as a number, whether the file is binary or text. 0 for other text.
float number(const IniValue& value);
// All values of the first entry of that name, none if the section has no such entry.
std::vector<float> numbers(const IniSection& section, const char* name);
// First value of that entry as a number, `fallback` if there is none.
float value_of(const IniSection& section, const char* name, float fallback = 0);
// The section's "nickname" in lower case, "" if there is none.
std::string nickname_of(const IniSection& section);

}  // namespace fl
