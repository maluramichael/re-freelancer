#include "data/install.h"

#include <stdexcept>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "data/motion_library.h"

namespace fl {
namespace {}  // namespace

Install open_install(const std::string& root) {
    Install install;
    install.root = root;
    const std::string config = resolve(root, "EXE/Freelancer.ini");
    if (config.empty())
        throw std::runtime_error("no Freelancer installation in " + root +
                                 ": EXE/Freelancer.ini is missing (check your installation)");
    const std::vector<IniSection> sections = parse_ini(read_file(config));

    std::string data_path;
    for (const IniSection& section : sections) {
        const std::string name = lower(section.name);
        for (const IniEntry& entry : section.entries) {
            if (entry.values.empty()) continue;
            const std::string& value = entry.values.front().text;
            if (name == "freelancer" && lower(entry.name) == "data path") data_path = value;
            if (name == "resources" && lower(entry.name) == "dll") install.resource_dlls.push_back(value);
            if (name == "data") install.data_files.push_back({lower(entry.name), "", value});
        }
    }
    // "data path" is relative to EXE.
    install.data_dir = resolve(resolve(root, "EXE"), data_path);
    if (data_path.empty() || install.data_dir.empty())
        throw std::runtime_error("data folder not found in " + config + " (check your installation)");
    for (DataFile& file : install.data_files) file.path = resolve(install.data_dir, file.name);
    install.motions = std::make_shared<MotionLibrary>();
    return install;
}

std::vector<DataFile> missing_files(const Install& install) {
    std::vector<DataFile> missing;
    for (const DataFile& file : install.data_files)
        if (file.path.empty() && file.key != "fonts_dir") missing.push_back(file);  // a folder, not a file
    return missing;
}

void missing_file(const std::string& name) {
    throw std::runtime_error("missing game file: " + name + " (check your installation)");
}

}  // namespace fl
