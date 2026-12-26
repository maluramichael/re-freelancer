#include "core/files.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <utility>

#ifdef _WIN32
#include <windows.h>
#else
#include <dirent.h>
#include <sys/stat.h>
#endif

namespace fl {
namespace {

struct Item {
    std::string name;
    bool is_folder;
};

// The game's file names are plain ASCII, so the narrow APIs are enough.
std::vector<Item> list_folder(const std::string& dir) {
    std::vector<Item> items;
#ifdef _WIN32
    WIN32_FIND_DATAA found;
    HANDLE handle = FindFirstFileA((dir + "/*").c_str(), &found);
    if (handle == INVALID_HANDLE_VALUE) return items;
    do {
        const std::string name = found.cFileName;
        if (name != "." && name != "..")
            items.push_back({name, (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    } while (FindNextFileA(handle, &found));
    FindClose(handle);
#else
    DIR* handle = opendir(dir.c_str());
    if (!handle) return items;
    while (const dirent* entry = readdir(handle)) {
        const std::string name = entry->d_name;
        if (name == "." || name == "..") continue;
        // The entry says what it is: a stat of each one made every resolve() slow on a network file system (WSL).
        if (entry->d_type == DT_DIR || entry->d_type == DT_REG) {
            items.push_back({name, entry->d_type == DT_DIR});
            continue;
        }
        struct stat info = {};
        if (stat((dir + "/" + name).c_str(), &info) == 0) items.push_back({name, S_ISDIR(info.st_mode)});
    }
    closedir(handle);
#endif
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.name < b.name; });
    return items;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

void collect(const std::string& dir, std::vector<std::string>& out) {
    for (const Item& item : list_folder(dir)) {
        const std::string path = dir + "/" + item.name;
        if (item.is_folder)
            collect(path, out);
        else
            out.push_back(path);
    }
}

}  // namespace

Bytes read_file(const std::string& path) {
    const std::unique_ptr<std::FILE, int (*)(std::FILE*)> file(std::fopen(path.c_str(), "rb"), &std::fclose);
    if (!file) throw std::runtime_error("cannot open " + path);
    Bytes bytes;
    std::uint8_t chunk[65536];
    for (;;) {
        const size_t got = std::fread(chunk, 1, sizeof(chunk), file.get());
        bytes.insert(bytes.end(), chunk, chunk + got);
        // A short read is the end of the file or an error; reading on would be undefined after an error.
        if (got < sizeof(chunk)) break;
    }
    if (std::ferror(file.get())) throw std::runtime_error("cannot read " + path);
    return bytes;
}

std::string resolve(const std::string& root, const std::string& relative) {
    std::string path = root;
    size_t start = 0;
    while (start < relative.size()) {
        size_t end = relative.find_first_of("\\/", start);
        if (end == std::string::npos) end = relative.size();
        const std::string part = relative.substr(start, end - start);
        start = end + 1;
        if (part.empty() || part == ".") continue;
        if (part == "..") {
            path += "/..";
            continue;
        }
        std::string match;
        const std::string wanted = lower(part);
        for (const Item& item : list_folder(path))
            if (lower(item.name) == wanted) match = item.name;
        if (match.empty()) return "";
        path += "/" + match;
    }
    return path;
}

std::vector<std::string> list_files(const std::string& dir) {
    std::vector<std::string> out;
    collect(dir, out);
    return out;
}

std::string extension(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("\\/");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    return lower(path.substr(dot));
}

}  // namespace fl
