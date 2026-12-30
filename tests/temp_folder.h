// A folder of a test among the temporary files, which the test frame puts beside the test program. Each case takes a
// name of its own: cases can run at the same time.
#pragma once
#include <cstdio>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <cstdlib>
#endif

#include "core/files.h"
#include "re/test.h"

inline void make_folder(const std::string& path) {
    re::test::check(fl::make_folder(path), "folder " + path);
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

// The same without files: what an earlier run left in it is removed.
inline std::string empty_folder(const std::string& name) {
    const std::string folder = make_temp_folder(name);
    for (const std::string& file : fl::files_in(folder)) std::remove(file.c_str());
    return folder;
}

// An empty `saves` folder with nothing beside it: an `autosave.fl` there would be that of an older version.
inline std::string empty_save_folder(const std::string& name) {
    const std::string folder = empty_folder(name) + "/saves";
    make_folder(folder);
    for (const std::string& file : fl::files_in(folder)) std::remove(file.c_str());
    return folder;
}
