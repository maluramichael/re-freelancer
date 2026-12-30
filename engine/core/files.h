// File access for the engine. No std::filesystem: whether the v141 implementation runs on XP has not been checked.
#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace fl {

using Bytes = std::vector<std::uint8_t>;

// Whole file into memory. Throws std::runtime_error if it cannot be read.
Bytes read_file(const std::string& path);

// Finds `relative` below `root`, ignoring case and accepting both slashes: the game's INI files write
// "solar\solararch.ini" for DATA/SOLAR/solararch.ini. Returns "" if there is no such file or folder.
std::string resolve(const std::string& root, const std::string& relative);

// For the tests of other editions: resolve() finds nothing of these names (lower case) any more.
void pretend_missing(std::set<std::string> names);

// All files below `dir`, as full paths with '/' separators, in name order.
std::vector<std::string> list_files(const std::string& dir);

// Lower-case extension with the dot (".cmp"), "" without one.
std::string extension(const std::string& path);

}  // namespace fl
