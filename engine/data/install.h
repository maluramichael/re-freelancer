// An installed game: EXE/Freelancer.ini names the data folder and every data file the game loads.
#pragma once
#include <memory>
#include <string>
#include <vector>

#include "core/log_sink.h"

namespace fl {

class MotionLibrary;

struct DataFile {
    std::string key;   // entry in [Data], for example "solar" or "sounds"
    std::string path;  // resolved path, "" if the file is missing
    std::string name;  // as written in Freelancer.ini
};

struct Install {
    std::string root;      // folder that holds DATA and EXE
    std::string data_dir;  // resolved DATA folder
    std::vector<DataFile> data_files;
    std::vector<std::string> resource_dlls;  // [Resources]: names and texts
    std::shared_ptr<MotionLibrary> motions;  // shared by the rooms and scenes of this installation
    LogSink log;                             // told what of this installation is left out
};

// Throws std::runtime_error if `root` is not a game folder.
Install open_install(const std::string& root);

// The data files Freelancer.ini names that this installation does not have.
std::vector<DataFile> missing_files(const Install& install);

// The end of a start or a mission: a file the game cannot do without. Always throws std::runtime_error.
[[noreturn]] void missing_file(const std::string& name);

}  // namespace fl
