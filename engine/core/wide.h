// UTF-8 for the wide functions of Windows. Only for sources that Windows alone compiles.
#pragma once
#include <windows.h>

#include <string>

namespace fl {

inline std::wstring widen(const std::string& utf8) {
    const int bytes = static_cast<int>(utf8.size());
    std::wstring wide(utf8.size(), L'\0');  // a text never has more units than bytes
    if (bytes) wide.resize(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, utf8.data(), bytes, &wide[0], bytes)));
    return wide;
}

}  // namespace fl
