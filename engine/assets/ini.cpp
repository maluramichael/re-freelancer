// BINI layout taken from Librelancer (MIT, LibreLancer.Data/Ini/BinaryIniParser.cs) and checked against every INI file
// of the game (tests/test_data.cpp).
#include "assets/ini.h"

#include <cstdlib>

#include "core/text.h"

#include <cstring>
#include <stdexcept>
#include <utility>

#include "core/byte_view.h"

namespace fl {
namespace {

// A boolean takes one byte, the other types four. `pos` moves past the value.
IniValue read_value(const ByteView& body, const ByteView& strings, size_t& pos) {
    IniValue value;
    const auto type = body.read<std::uint8_t>(pos++);
    if (type == 0) {
        value.type = IniValue::Type::Bool;
        value.integer = body.read<std::uint8_t>(pos++) != 0;
        return value;
    }
    if (type == 1) {
        value.type = IniValue::Type::Int;
        value.integer = body.read<std::int32_t>(pos);
    } else if (type == 2) {
        value.type = IniValue::Type::Float;
        value.real = body.read<float>(pos);
    } else if (type == 3) {
        value.text = ByteReader(strings, body.read<std::uint32_t>(pos)).cstring();
    } else {
        throw std::runtime_error("unknown BINI value type " + std::to_string(type));
    }
    pos += 4;
    return value;
}

IniSection read_section(const ByteView& body, const ByteView& strings, size_t& pos) {
    IniSection section;
    section.name = ByteReader(strings, body.read<std::uint16_t>(pos)).cstring();
    const auto entry_count = body.read<std::uint16_t>(pos + 2);
    pos += 4;
    section.entries.resize(entry_count);
    for (IniEntry& entry : section.entries) {
        entry.name = ByteReader(strings, body.read<std::uint16_t>(pos)).cstring();
        const auto value_count = body.read<std::uint8_t>(pos + 2);
        pos += 3;
        entry.values.reserve(value_count);
        for (int v = 0; v < value_count; ++v) entry.values.push_back(read_value(body, strings, pos));
    }
    return section;
}

std::vector<IniSection> parse_binary(const Bytes& bytes) {
    const ByteView file{bytes.data(), bytes.size()};
    if (file.read<std::uint32_t>(4) != 1) throw std::runtime_error("unknown BINI version");
    const size_t strings_offset = file.read<std::uint32_t>(8);
    const ByteView body = file.sub(0, strings_offset);  // throws if the offset lies outside
    const ByteView strings = file.sub(strings_offset, file.size - strings_offset);

    std::vector<IniSection> sections;
    size_t pos = 12;
    while (pos < body.size) sections.push_back(read_section(body, strings, pos));
    return sections;
}

std::string trim(const std::string& s) {
    const size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return "";
    return s.substr(first, s.find_last_not_of(" \t\r\n") - first + 1);
}

std::vector<IniValue> split_values(const std::string& list) {
    std::vector<IniValue> values;
    size_t from = 0;
    while (from <= list.size()) {
        size_t comma = list.find(',', from);
        if (comma == std::string::npos) comma = list.size();
        IniValue value;
        value.text = trim(list.substr(from, comma - from));
        values.push_back(std::move(value));
        from = comma + 1;
    }
    return values;
}

// "name = a, b" or a bare "name".
IniEntry read_line(const std::string& code) {
    IniEntry entry;
    const size_t equals = code.find('=');
    entry.name = trim(code.substr(0, equals));
    if (equals != std::string::npos) entry.values = split_values(code.substr(equals + 1));
    return entry;
}

std::vector<IniSection> parse_text(const std::string& text) {
    std::vector<IniSection> sections;
    bool skipping = true;  // before the first section, and inside a commented-out one ("[;Display]")
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        const std::string line = trim(text.substr(start, end - start));
        start = end + 1;
        if (!line.empty() && line.front() == '[') {
            skipping = line.size() < 2 || line[1] == ';';
            if (!skipping) sections.push_back({trim(line.substr(1, line.find(']') - 1)), {}});
            continue;
        }
        const std::string code = trim(line.substr(0, line.find(';')));
        if (!skipping && !code.empty()) sections.back().entries.push_back(read_line(code));
    }
    return sections;
}

}  // namespace

bool is_bini(const Bytes& bytes) {
    return bytes.size() >= 4 && std::memcmp(bytes.data(), "BINI", 4) == 0;
}

std::vector<IniSection> parse_ini(const Bytes& bytes) {
    if (is_bini(bytes)) return parse_binary(bytes);
    return parse_text(std::string(bytes.begin(), bytes.end()));
}

const IniEntry* find_entry(const IniSection& section, const char* name) {
    for (const IniEntry& entry : section.entries)
        if (same_name(entry.name, name)) return &entry;
    return nullptr;
}

std::string text_value(const IniSection& section, const char* name) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? entry->values[0].text : std::string();
}

float number(const IniValue& value) {
    if (value.type == IniValue::Type::Float) return value.real;
    if (value.type != IniValue::Type::String) return static_cast<float>(value.integer);
    return std::strtof(value.text.c_str(), nullptr);
}

std::vector<float> numbers(const IniSection& section, const char* name) {
    std::vector<float> values;
    if (const IniEntry* entry = find_entry(section, name))
        for (const IniValue& value : entry->values) values.push_back(number(value));
    return values;
}

float value_of(const IniSection& section, const char* name, float fallback) {
    const IniEntry* entry = find_entry(section, name);
    return entry && !entry->values.empty() ? number(entry->values[0]) : fallback;
}

std::string nickname_of(const IniSection& section) {
    return lower(text_value(section, "nickname"));
}

}  // namespace fl
