#include "check.h"

#include <cstdio>
#include <exception>

#include "assets/ini.h"
#include "assets/utf.h"
#include "core/files.h"
#include "data/install.h"

namespace fl {
namespace {

bool is_utf(const Bytes& bytes) {
    return bytes.size() >= 4 && bytes[0] == 'U' && bytes[1] == 'T' && bytes[2] == 'F' && bytes[3] == ' ';
}

int report_missing(const Install& install) {
    int missing = 0;
    for (const DataFile& file : install.data_files)
        if (file.path.empty() && file.key != "fonts_dir") {
            std::printf("missing: %s (%s)\n", file.name.c_str(), file.key.c_str());
            ++missing;
        }
    return missing;
}

struct Tally {
    int ini = 0;
    int utf = 0;
    int broken = 0;
};

void read_one(const std::string& path, Tally& tally) {
    try {
        Bytes bytes = read_file(path);
        if (extension(path) == ".ini") {
            parse_ini(bytes);
            ++tally.ini;
        } else if (is_utf(bytes)) {
            Utf::parse(std::move(bytes));
            ++tally.utf;
        }
    } catch (const std::exception& error) {
        std::printf("unreadable: %s: %s\n", path.c_str(), error.what());
        ++tally.broken;
    }
}

}  // namespace

int check_installation(const std::string& game) {
    const Install install = open_install(game);
    const int missing = report_missing(install);
    Tally tally;
    for (const std::string& path : list_files(install.data_dir)) read_one(path, tally);
    std::printf("data files listed: %zu (%d missing), INI read: %d, UTF read: %d, unreadable: %d\n",
                install.data_files.size(), missing, tally.ini, tally.utf, tally.broken);
    return tally.broken ? 1 : 0;
}

}  // namespace fl
