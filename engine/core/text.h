// The game writes names in any case: "Object" and "object" mean the same.
#pragma once
#include <cctype>
#include <string>

namespace fl {

inline std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

inline bool same_name(const std::string& a, const std::string& b) {
    return a.size() == b.size() && lower(a) == lower(b);
}

}  // namespace fl
