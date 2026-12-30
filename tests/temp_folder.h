// A folder of a test among the temporary files, which the test frame puts beside the test program. Each case takes a
// name of its own: cases can run at the same time.
#pragma once
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>

#include <cstdlib>
#endif

#include "re/test.h"

inline void make_folder(const std::string& path) {
#ifdef _WIN32
    const bool made = CreateDirectoryA(path.c_str(), nullptr) != 0 || GetLastError() == ERROR_ALREADY_EXISTS;
#else
    const bool made = mkdir(path.c_str(), 0777) == 0 || errno == EEXIST;
#endif
    re::test::check(made, "folder " + path);
}

inline std::string make_temp_folder(const std::string& name) {
#ifdef _WIN32
    char temp[MAX_PATH] = {};
    GetTempPathA(MAX_PATH, temp);
    const std::string folder = std::string(temp) + name;
#else
    const char* temp = std::getenv("TMPDIR");
    const std::string folder = std::string(temp ? temp : ".") + "/" + name;
#endif
    make_folder(folder);
    return folder;
}
