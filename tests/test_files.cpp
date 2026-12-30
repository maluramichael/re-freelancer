#include <cstdio>
#include <ctime>
#include <fstream>
#include <string>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include "core/files.h"
#include "re/test.h"

namespace {

using re::test::check;

constexpr const char* kFolder = "freelancer-test-files";

// A folder that has not changed for a while: only its listing is kept (engine/core/files.cpp). Two calls need two
// times: Linux stamps a change only to the tick, so a time set back to the same value would leave the folder looking
// unchanged.
void age_folder([[maybe_unused]] int hours) {
#ifndef _WIN32
    const time_t then = std::time(nullptr) - static_cast<time_t>(hours) * 3600;
    const timeval old[2] = {{then, 0}, {then, 0}};
    check(utimes(kFolder, old) == 0, "the time of the folder is set back");
#endif
}

void write(const std::string& name) {
    check(std::ofstream(std::string(kFolder) + "/" + name).good(), "written");
}

}  // namespace

RE_TEST(resolve_sees_what_was_added_and_removed) {
#ifdef _WIN32
    _mkdir(kFolder);
#else
    mkdir(kFolder, 0777);
#endif
    std::remove("freelancer-test-files/Later.ini");
    write("First.ini");
    age_folder(2);
    check(!fl::resolve(kFolder, "first.INI").empty(), "found whatever the case");
    check(fl::resolve(kFolder, "later.ini").empty(), "not there yet");
    write("Later.ini");
    check(fl::resolve(kFolder, "later.ini") == std::string(kFolder) + "/Later.ini", "an added file is found");
    age_folder(1);
    check(!fl::resolve(kFolder, "later.ini").empty(), "listed again");
    std::remove("freelancer-test-files/Later.ini");
    check(fl::resolve(kFolder, "later.ini").empty(), "a removed file is gone");
    std::remove("freelancer-test-files/First.ini");
#ifdef _WIN32
    _rmdir(kFolder);
#else
    rmdir(kFolder);
#endif
}
