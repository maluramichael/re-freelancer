// The game writes names in any case: "Object" and "object" mean the same.
#pragma once
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string>

namespace fl {

inline std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

inline bool same_name(const std::string& a, const std::string& b) {
    return a.size() == b.size() && lower(a) == lower(b);
}

inline void append_utf8(std::string& out, std::uint32_t code) {
    if (code < 0x80) {
        out += static_cast<char>(code);
        return;
    }
    const int extra = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
    out += static_cast<char>((0xF00u >> (extra + 1) & 0xFFu) | (code >> (6 * extra)));
    for (int i = extra - 1; i >= 0; --i) out += static_cast<char>(0x80u | ((code >> (6 * i)) & 0x3Fu));
}

inline std::string to_utf8(const std::u16string& units) {
    std::string out;
    for (size_t i = 0; i < units.size(); ++i) {
        std::uint32_t code = units[i];
        if (code >= 0xD800 && code < 0xDC00 && i + 1 < units.size() && units[i + 1] >= 0xDC00 && units[i + 1] < 0xE000)
            code = 0x10000 + ((code - 0xD800) << 10) + (units[++i] - 0xDC00u);
        append_utf8(out, code);
    }
    return out;
}

// A byte that does not fit UTF-8 is taken as the character of its number (Latin-1).
inline std::u16string to_utf16(const std::string& utf8) {
    std::u16string out;
    for (size_t i = 0; i < utf8.size();) {
        const auto first = static_cast<unsigned char>(utf8[i]);
        const int extra = first >= 0xF0 && first < 0xF8   ? 3
                          : first >= 0xE0 && first < 0xF0 ? 2
                          : first >= 0xC0 && first < 0xE0 ? 1
                                                          : 0;
        std::uint32_t code = extra ? first & (0x3Fu >> extra) : first;
        int got = 0;
        while (got < extra && i + 1 + got < utf8.size() &&
               (static_cast<unsigned char>(utf8[i + 1 + got]) & 0xC0) == 0x80)
            code = code << 6 | (static_cast<unsigned char>(utf8[i + 1 + got++]) & 0x3Fu);
        if (got < extra) code = first, got = 0;
        i += 1 + static_cast<size_t>(got);
        if (code < 0x10000) {
            out += static_cast<char16_t>(code);
            continue;
        }
        out += static_cast<char16_t>(0xD800 + ((code - 0x10000) >> 10));
        out += static_cast<char16_t>(0xDC00 + ((code - 0x10000) & 0x3FF));
    }
    return out;
}

}  // namespace fl
