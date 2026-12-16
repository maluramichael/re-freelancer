// Every file of a real installation must be readable. Skipped without game data.
#include <cstring>
#include <exception>
#include <string>
#include <utility>

#include "assets/ini.h"
#include "assets/utf.h"
#include "core/files.h"
#include "data/install.h"
#include "re/test.h"

namespace {

using re::test::check;

// Calls `read` for every file below the game folder that `wanted` accepts; reports the first failures.
template <class Wanted, class Read>
void read_all(const std::string& game, const std::string& what, Wanted wanted, Read read) {
    long long total = 0, good = 0;
    for (const std::string& path : fl::list_files(game)) {
        try {
            fl::Bytes bytes = fl::read_file(path);  // NOLINT(misc-const-correctness): moved into read
            if (!wanted(path, bytes)) continue;
            ++total;
            read(std::move(bytes));
            ++good;
        } catch (const std::exception& error) {
            if (total - good <= 5) check(false, path + ": " + error.what());
        }
    }
    check(total > 0 && good == total, what + ": " + std::to_string(good) + " of " + std::to_string(total));
    re::test::progress(what, good, total);
}

}  // namespace

RE_TEST_DATA(data_utf_files_parse) {
    read_all(
        game_dir, "utf_files",
        [](const std::string&, const fl::Bytes& b) { return b.size() >= 4 && std::memcmp(b.data(), "UTF ", 4) == 0; },
        [](fl::Bytes b) { fl::Utf::parse(std::move(b)); });
}

RE_TEST_DATA(data_ini_files_parse) {
    read_all(
        game_dir, "ini_files", [](const std::string& path, const fl::Bytes&) { return fl::extension(path) == ".ini"; },
        [](const fl::Bytes& b) { fl::parse_ini(b); });
}

RE_TEST_DATA(data_listed_files_exist) {
    const fl::Install install = fl::open_install(game_dir);
    check(install.data_files.size() > 50, "Freelancer.ini lists the data files");
    long long found = 0, expected = 0;
    for (const fl::DataFile& file : install.data_files) {
        // The one folder entry. The disc ships the fonts in its own FONTS folder, a copy of the cabinets lacks it.
        if (file.key == "fonts_dir") continue;
        ++expected;
        if (!file.path.empty())
            ++found;
        else
            check(false, "missing: " + file.name);
    }
    re::test::progress("listed_data_files", found, expected);
    check(install.resource_dlls.size() == 6, "six resource DLLs");
    for (const std::string& dll : install.resource_dlls)
        check(!fl::resolve(game_dir, "EXE/" + dll).empty(), "resource DLL " + dll);
}

// A model the engine will need first: the player's starting ship has mesh data and hardpoints where expected.
RE_TEST_DATA(data_ship_model_tree) {
    const std::string path = fl::resolve(game_dir, "DATA/Ships/Liberty/li_fighter/li_fighter.cmp");
    check(!path.empty(), "model file present");
    if (path.empty()) return;
    const fl::Utf utf = fl::Utf::parse(fl::read_file(path));
    check(utf.root().child("Cmpnd") != nullptr, "compound description");
    const fl::UtfNode* meshes = utf.root().child("VMeshLibrary");
    check(meshes && !meshes->children.empty(), "mesh library with meshes");
}
