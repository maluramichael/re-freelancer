// Collision shapes, checked against all files of the game.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>

#include "assets/model.h"
#include "assets/sur.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "re/test.h"

using re::test::check;

RE_TEST(sur_rejects_damaged_files) {
    for (const std::string& text :
         {std::string(""), std::string("vers\0\0\0\0", 8), std::string("vers\0\0\0@abc", 11)}) {
        bool thrown = false;
        try {
            fl::parse_sur({reinterpret_cast<const std::uint8_t*>(text.data()), text.size()});
        } catch (const std::exception&) {
            thrown = true;
        }
        check(thrown, "an exception, not a read outside the data");
    }
}

namespace {

// How many parts of a collision file are the whole model or one of its parts.
size_t parts_in_model(const std::vector<fl::SurPart>& sur, const std::string& model_path) {
    const fl::Model model = fl::load_model(fl::Utf::parse(fl::read_file(model_path)));
    return static_cast<size_t>(std::count_if(sur.begin(), sur.end(), [&](const fl::SurPart& part) {
        return part.id == 0 || std::any_of(model.parts.begin(), model.parts.end(), [&](const fl::ModelPart& named) {
                   return fl::name_crc(named.name) == part.id;
               });
    }));
}

}  // namespace

RE_TEST_DATA(data_all_collision_files_parse) {
    const fl::Install install = fl::open_install(game_dir);
    int files = 0, bad = 0, headerless = 0;
    size_t parts = 0, hulls = 0, matched = 0, named = 0;
    for (const std::string& path : fl::list_files(install.data_dir)) {
        if (fl::extension(fl::lower(path)) != ".sur") continue;
        ++files;
        try {
            const fl::Bytes bytes = fl::read_file(path);
            // A dozen files of the game are bare numbers without the "vers" header, leftovers of an older tool.
            if (bytes.size() < 4 || std::memcmp(bytes.data(), "vers", 4) != 0) {
                ++headerless;
                continue;
            }
            const std::vector<fl::SurPart> sur = fl::parse_sur({bytes.data(), bytes.size()});
            parts += sur.size();
            for (const fl::SurPart& part : sur) hulls += part.hulls.size();
            // Parts must find their model part.
            const std::string model_path = path.substr(0, path.size() - 4) + ".cmp";
            if (!std::ifstream(model_path)) continue;
            named += sur.size();
            matched += parts_in_model(sur, model_path);
        } catch (const std::exception& error) {
            std::printf("     %s: %s\n", path.c_str(), error.what());
            ++bad;
        }
    }
    std::printf("     %d files (%d without header), %zu parts, %zu hulls, %zu of %zu parts found in their model\n",
                files, headerless, parts, hulls, matched, named);
    check(files > 300 && bad == 0 && headerless < 20 && hulls > 8000, "all collision files");
    check(named > 0 && matched * 20 > named * 19, "parts belong to model parts");
}
