#include <cstdio>
#include <ctime>
#include <fstream>
#include <stdexcept>
#include <string>

#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#endif

#include "config/settings.h"
#include "core/files.h"
#include "data/save_slots.h"
#include "re/file.h"
#include "re/test.h"
#include "temp_folder.h"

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

void write_file(const std::string& path) {
    check(std::ofstream(path).good(), "written " + path);
}

void remove_folder(const std::string& path) {
#ifdef _WIN32
    _rmdir(path.c_str());
#else
    rmdir(path.c_str());
#endif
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
    remove_folder(kFolder);
}

// The cases below pin what fl::resolve and fl::read_file do today, so that a replacement shows where it differs.
RE_TEST(resolve_ignores_case_and_takes_both_slashes) {
    const std::string root = make_temp_folder("freelancer-test-resolve-case");
    make_folder(root + "/Data");
    make_folder(root + "/Data/Ships");
    make_folder(root + "/Data/Ships/Liberty");
    const std::string file = root + "/Data/Ships/Liberty/li_elite.ini";
    write_file(file);
    check(fl::resolve(root, "data\\SHIPS/liberty\\LI_ELITE.INI") == file, "the spelling on disk, joined with '/'");
    check(fl::resolve(root, "\\data//.\\ships/liberty/li_elite.ini") == file, "empty parts and '.' are skipped");
    check(fl::resolve(root, "data/ships/") == root + "/Data/Ships", "a folder is found too");
    std::remove(file.c_str());
    remove_folder(root + "/Data/Ships/Liberty");
    remove_folder(root + "/Data/Ships");
    remove_folder(root + "/Data");
    remove_folder(root);
}

RE_TEST(resolve_says_when_a_file_is_missing) {
    const std::string root = make_temp_folder("freelancer-test-resolve-missing");
    write_file(root + "/There.ini");
    check(fl::resolve(root, "gone.ini").empty(), "a missing file is an empty string");
    check(fl::resolve(root, "gone/there.ini").empty(), "a missing folder too");
    check(fl::resolve(root, "there.ini/more").empty(), "nothing lies below a file");
    check(fl::resolve(root + "/gone", "there.ini").empty(), "a missing root");
    // Windows finds There.ini by each of these names; resolve() takes only an entry of the very name.
    check(fl::resolve(root, "there.ini.").empty(), "a trailing dot names no file");
    check(fl::resolve(root, "there.ini ").empty(), "nor a trailing space");
    check(fl::resolve(root, "there.i<").empty(), "'<' is no wildcard");
    check(fl::resolve(root, "there.in>").empty(), "nor '>'");
    // Nothing is looked up, so the root comes back even if it is not there.
    check(fl::resolve(root + "/gone", "") == root + "/gone", "an empty path is the root");
    std::remove((root + "/There.ini").c_str());
    remove_folder(root);
}

RE_TEST(resolve_goes_up_with_two_dots) {
    const std::string root = make_temp_folder("freelancer-test-resolve-up");
    make_folder(root + "/EXE");
    make_folder(root + "/DATA");
    write_file(root + "/EXE/Freelancer.ini");
    check(fl::resolve(root + "/EXE", "..\\data") == root + "/EXE/../DATA", "'..' stays in the path");
    check(fl::resolve(root, "exe/../data") == root + "/EXE/../DATA", "also in the middle");
    // Looks like a fault: '..' is appended without a look, so these name a path although nothing is there.
    check(fl::resolve(root + "/gone", "..") == root + "/gone/..", "up from a missing folder");
    check(fl::resolve(root, "exe/freelancer.ini/..") == root + "/EXE/Freelancer.ini/..", "up from a file");
    std::remove((root + "/EXE/Freelancer.ini").c_str());
    remove_folder(root + "/EXE");
    remove_folder(root + "/DATA");
    remove_folder(root);
}

RE_TEST(read_file_names_a_missing_file) {
    const std::string path = make_temp_folder("freelancer-test-read") + "/gone.ini";
    std::string what;
    try {
        fl::read_file(path);
    } catch (const std::runtime_error& error) {
        what = error.what();
    }
    check(what == "cannot open " + path, "the message names the path: " + what);
    remove_folder(path.substr(0, path.size() - std::string("/gone.ini").size()));
}

// A folder with an umlaut, a Cyrillic letter and a space: no code page of Windows has both letters. re::dir_exists
// asks for the name in UTF-8, else a folder with garbled letters would pass as well.
RE_TEST(report_folder_names_umlaut_cyrillic_space) {
    const std::string root = make_temp_folder("freelancer-test-names");
    const std::string folder = root + "/Spi\xc3\xa4l \xd0\x96";
    make_folder(folder);
    check(re::dir_exists(folder), "the folder has the name that was asked for");

    fl::IniFile ini;
    ini.write("game", "folder", "x");
    check(fl::save_ini(folder + "/Freelancer.ini", ini), "a file is written");
    check(fl::resolve(root, "spi\xc3\xa4l \xd0\x96/FREELANCER.ini") == folder + "/Freelancer.ini", "resolve finds it");
    check(fl::list_files(root) == std::vector<std::string>{folder + "/Freelancer.ini"}, "list_files too");
    check(fl::read_file(folder + "/Freelancer.ini").size() == ini.text().size(), "read_file reads it");
    check(fl::remove_file(folder + "/Freelancer.ini") && !re::file_exists(folder + "/Freelancer.ini"), "removed");

    fl::PlayerState player;
    player.base = "Li01_01_Base";
    const std::string save = fl::write_save(folder, player, "Spi\xc3\xa4l");
    check(save == folder + "/save-1.fl" && re::file_exists(save), "a save is written: " + save);
    check(fl::list_saves(folder).size() == 1, "and listed");
    check(fl::delete_save(save) && fl::list_saves(folder).empty(), "and deleted");
    check(re::remove_dir(folder) && re::remove_dir(root), "nothing is left");
}
