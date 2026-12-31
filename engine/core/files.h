// File access for the engine. Every path is UTF-8, also on Windows. No std::filesystem: whether the v141
// implementation runs on XP has not been checked.
#pragma once
#include <cstddef>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace fl {

using Bytes = std::vector<std::uint8_t>;

// Whole file into memory. Throws std::runtime_error if it cannot be read or is longer than `limit` bytes.
Bytes read_file(const std::string& path, std::size_t limit = static_cast<std::size_t>(-1));

// Replaces what the file held. False if it cannot be written completely.
bool write_file(const std::string& path, const void* data, std::size_t size);

// Stages the whole write beside the target before replacing it.
bool write_file_atomically(const std::string& path, const std::string& data);

// False if there is no such file or it cannot be removed.
bool remove_file(const std::string& path);

// Finds `relative` below `root`, ignoring case and accepting both slashes: the game's INI files write
// "solar\solararch.ini" for DATA/SOLAR/solararch.ini. Returns "" if there is no such file or folder.
std::string resolve(const std::string& root, const std::string& relative);

// For the tests of other editions: resolve() finds nothing of these names (lower case) any more.
void pretend_missing(std::set<std::string> names);

// All files below `dir`, as full paths with '/' separators, in name order.
std::vector<std::string> list_files(const std::string& dir);

// The files of `dir` itself, without its folders, as full paths in name order.
std::vector<std::string> files_in(const std::string& dir);

// Creates one folder. True if it is there afterwards.
bool make_folder(const std::string& path);

// Lower-case extension with the dot (".cmp"), "" without one.
std::string extension(const std::string& path);

}  // namespace fl
