// Collision shapes, checked against all files of the game.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "assets/model.h"
#include "assets/solid.h"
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

namespace {

// An upright box around the origin.
fl::Solid box(fl::Vec3 half) {
    fl::Solid solid;
    solid.planes = {{{1, 0, 0}, half.x},  {{-1, 0, 0}, half.x}, {{0, 1, 0}, half.y},
                    {{0, -1, 0}, half.y}, {{0, 0, 1}, half.z},  {{0, 0, -1}, half.z}};
    solid.radius = fl::length(half);
    return solid;
}

bool nearby(float a, float b) {
    return a > b - 0.001f && a < b + 0.001f;
}

}  // namespace

RE_TEST(solid_tells_where_a_shot_enters) {
    const std::vector<fl::Solid> hull = {box({10, 10, 100})};
    check(nearby(fl::enters(hull, {-30, 0, 0}, {10, 0, 0}), 0.5f), "from the side, halfway");
    check(nearby(fl::enters(hull, {0, 0, 0}, {50, 0, 0}), 0), "from inside at once");
    check(fl::enters(hull, {-30, 20, 0}, {30, 20, 0}) < 0, "past it, though within its radius");
    check(fl::enters(hull, {-30, 0, 0}, {-20, 0, 0}) < 0, "not that far");
}

// A single triangle is a hull with two planes and no sides: without a limit it would catch every shot of the system.
RE_TEST(solid_flat_hull_ends_at_its_radius) {
    fl::Solid flat;
    flat.planes = {{{0, 0, 1}, 0}, {{0, 0, -1}, 0}};
    flat.radius = 20;
    check(fl::enters({flat}, {0, 0, -10}, {0, 0, 10}) >= 0, "through the middle");
    check(fl::enters({flat}, {500, 0, -10}, {500, 0, 10}) < 0, "far beside it");
}
