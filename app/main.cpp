// freelancer [-data <game folder>]
// First milestone: there is no window yet. The program reads the installation and reports what it can and cannot load.
// Without arguments the game folder is the folder of the program.
#include <cstdio>
#include <exception>
#include <string>

#include "assets/ini.h"
#include "assets/utf.h"
#include "core/files.h"
#include "data/install.h"

namespace {

std::string folder_of(const std::string& program) {
    const size_t slash = program.find_last_of("\\/");
    return slash == std::string::npos ? "." : program.substr(0, slash);
}

bool is_utf(const fl::Bytes& bytes) {
    return bytes.size() >= 4 && bytes[0] == 'U' && bytes[1] == 'T' && bytes[2] == 'F' && bytes[3] == ' ';
}

int report_missing(const fl::Install& install) {
    int missing = 0;
    for (const fl::DataFile& file : install.data_files)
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
        fl::Bytes bytes = fl::read_file(path);
        if (fl::extension(path) == ".ini") {
            fl::parse_ini(bytes);
            ++tally.ini;
        } else if (is_utf(bytes)) {
            fl::Utf::parse(std::move(bytes));
            ++tally.utf;
        }
    } catch (const std::exception& error) {
        std::printf("unreadable: %s: %s\n", path.c_str(), error.what());
        ++tally.broken;
    }
}

int report(const std::string& game) {
    const fl::Install install = fl::open_install(game);
    const int missing = report_missing(install);
    Tally tally;
    for (const std::string& path : fl::list_files(install.data_dir)) read_one(path, tally);
    std::printf("data files listed: %zu (%d missing), INI read: %d, UTF read: %d, unreadable: %d\n",
                install.data_files.size(), missing, tally.ini, tally.utf, tally.broken);
    return tally.broken ? 1 : 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::string game = folder_of(argc > 0 ? argv[0] : "");
    for (int i = 1; i + 1 < argc; ++i)
        if (std::string(argv[i]) == "-data") game = argv[i + 1];

    try {
        return report(game);
    } catch (const std::exception& error) {
        std::printf("%s\n", error.what());
        return 2;
    }
}
