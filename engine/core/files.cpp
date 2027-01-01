#include "core/file_reader.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>

#include "re/file.h"

#ifdef _WIN32
#include "core/wide.h"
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

using File = std::unique_ptr<std::FILE, int (*)(std::FILE*)>;

#ifdef _WIN32
File open_file(const std::string& path, const char* mode) {
    return {_wfopen(widen(path).c_str(), widen(mode).c_str()), &std::fclose};
}

std::string narrow(const std::wstring& wide) {
    std::string utf8(wide.size() * 3, '\0');  // a unit never takes more bytes
    if (utf8.empty()) return utf8;
    utf8.resize(static_cast<size_t>(WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()),
                                                        &utf8[0], static_cast<int>(utf8.size()), nullptr, nullptr)));
    return utf8;
}
#else
File open_file(const std::string& path, const char* mode) {
    return {std::fopen(path.c_str(), mode), &std::fclose};
}
#endif

std::vector<Item> list_folder(const std::string& dir) {
    std::vector<Item> items;
#ifdef _WIN32
    WIN32_FIND_DATAW found;
    HANDLE handle = FindFirstFileW(widen(dir + "/*").c_str(), &found);
    if (handle == INVALID_HANDLE_VALUE) return items;
    do {
        const std::string name = narrow(found.cFileName);
        if (name != "." && name != "..")
            items.push_back({name, (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0});
    } while (FindNextFileW(handle, &found));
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

#ifdef _WIN32
std::vector<Item> folder_items(const std::string& dir) {
    return list_folder(dir);
}
#else
long long nanoseconds(const timespec& time) {
    return static_cast<long long>(time.tv_sec) * 1000000000 + time.tv_nsec;
}

// The last listing of a folder while the folder is unchanged: every resolve() reads each folder of its path, which
// is half of the CPU time of a story scene on a Mac. A folder changed in the last seconds is always read again, as
// the next change could leave the same time stamp.
std::vector<Item> folder_items(const std::string& dir) {
    struct Listing {
        ino_t inode = 0;
        // In nanoseconds: a change and a time set back may fall into one second.
        long long modified = 0;
        long long changed = 0;
        std::vector<Item> items;
    };
    thread_local std::map<std::string, Listing> listings;
    struct stat info = {};
    if (stat(dir.c_str(), &info) != 0 || std::time(nullptr) - info.st_mtime <= 2) return list_folder(dir);
#ifdef __APPLE__
    const long long modified = nanoseconds(info.st_mtimespec);
    const long long changed = nanoseconds(info.st_ctimespec);
#else
    const long long modified = nanoseconds(info.st_mtim);
    const long long changed = nanoseconds(info.st_ctim);
#endif
    Listing& listing = listings[dir];
    if (listing.inode != info.st_ino || listing.modified != modified || listing.changed != changed)
        listing = {info.st_ino, modified, changed, list_folder(dir)};
    return listing.items;
}
#endif

std::set<std::string>& pretended() {
    static std::set<std::string> names;
    return names;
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

// The entry of `dir` whose name in lower case is `wanted`, as the folder writes it; empty if there is none.
std::string entry_named(const std::string& dir, const std::string& part, const std::string& wanted) {
#ifdef _WIN32
    // Windows looks up one name without case. Listing the folder for every part of every path was half of the time a
    // level load spends on the effect catalogue. A short 8.3 name, a trailing dot or space and the wildcards '<', '>'
    // and '"' find an entry of another name, and a folder with case-sensitive names finds only the exact case: the
    // listing decides then (tests/test_files.cpp resolve_says_when_a_file_is_missing).
    if (part.find_first_of("*?") == std::string::npos) {
        WIN32_FIND_DATAW found;
        const HANDLE handle = FindFirstFileW(widen(dir + "/" + part).c_str(), &found);
        if (handle != INVALID_HANDLE_VALUE) {
            FindClose(handle);
            std::string name = narrow(found.cFileName);
            if (lower(name) == wanted) return name;
        }
    }
#else
    (void)part;
#endif
    std::string match;
    for (const Item& item : folder_items(dir))
        if (lower(item.name) == wanted) match = item.name;
    return match;
}

}  // namespace

FileReader::FileReader(const std::string& path) : path_(path), file_(open_file(path, "rb")) {
    if (!file_) throw std::runtime_error("cannot open " + path);
    if (std::fseek(file_.get(), 0, SEEK_END) != 0) throw std::runtime_error("cannot seek " + path);
    const long end = std::ftell(file_.get());
    if (end < 0) throw std::runtime_error("cannot measure " + path);
    size_ = static_cast<size_t>(end);
}

Bytes FileReader::read(size_t offset, size_t count) const {
    if (offset > size_ || count > size_ - offset) throw std::runtime_error("range outside " + path_);
    if (std::fseek(file_.get(), static_cast<long>(offset), SEEK_SET) != 0)
        throw std::runtime_error("cannot seek " + path_);
    Bytes bytes(count);
    if (count && std::fread(bytes.data(), 1, count, file_.get()) != count)
        throw std::runtime_error("cannot read " + path_);
    bytes_read_ += count;
    return bytes;
}

Bytes read_file(const std::string& path, std::size_t limit) {
    const File file = open_file(path, "rb");
    if (!file) throw std::runtime_error("cannot open " + path);
    Bytes bytes;
    std::uint8_t chunk[65536];
    for (;;) {
        const size_t got = std::fread(chunk, 1, sizeof(chunk), file.get());
        if (got > limit - bytes.size()) throw std::runtime_error("too large: " + path);
        bytes.insert(bytes.end(), chunk, chunk + got);
        // A short read is the end of the file or an error; reading on would be undefined after an error.
        if (got < sizeof(chunk)) break;
    }
    if (std::ferror(file.get())) throw std::runtime_error("cannot read " + path);
    return bytes;
}

bool write_file_atomically(const std::string& path, const std::string& data) {
    return re::write_file(path, data);
}

bool write_file(const std::string& path, const void* data, std::size_t size) {
    File file = open_file(path, "wb");
    if (!file) return false;
    const bool written = std::fwrite(data, 1, size, file.get()) == size;
    return std::fclose(file.release()) == 0 && written;
}

bool remove_file(const std::string& path) {
#ifdef _WIN32
    return DeleteFileW(widen(path).c_str()) != 0;
#else
    return std::remove(path.c_str()) == 0;
#endif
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
        const std::string wanted = lower(part);
        if (pretended().count(wanted)) return "";
        const std::string match = entry_named(path, part, wanted);
        if (match.empty()) return "";
        path += "/" + match;
    }
    return path;
}

void pretend_missing(std::set<std::string> names) {
    pretended() = std::move(names);
}

std::vector<std::string> list_files(const std::string& dir) {
    std::vector<std::string> out;
    collect(dir, out);
    return out;
}

std::vector<std::string> files_in(const std::string& dir) {
    std::vector<std::string> out;
    for (const Item& item : list_folder(dir))
        if (!item.is_folder) out.push_back(dir + "/" + item.name);
    return out;
}

bool make_folder(const std::string& path) {
#ifdef _WIN32
    const std::wstring wide = widen(path);
    if (CreateDirectoryW(wide.c_str(), nullptr) != 0) return true;
    const DWORD attributes = GetFileAttributesW(wide.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
#else
    if (mkdir(path.c_str(), 0777) == 0) return true;
    struct stat info = {};
    return stat(path.c_str(), &info) == 0 && S_ISDIR(info.st_mode);
#endif
}

std::string extension(const std::string& path) {
    const size_t dot = path.find_last_of('.');
    const size_t slash = path.find_last_of("\\/");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return "";
    return lower(path.substr(dot));
}

}  // namespace fl
