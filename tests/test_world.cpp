// Texts, textures and star systems of the game, checked over everything there is. Skipped without game data.
// Nothing of the game's texts is printed, only numbers.
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <exception>
#include <set>
#include <string>
#include <vector>

#include "assets/dll.h"
#include "assets/ini.h"
#include "assets/material.h"
#include "core/bmp.h"
#include "core/files.h"
#include "core/text.h"
#include "data/install.h"
#include "data/reputation.h"
#include "data/scenery.h"
#include "data/texts.h"
#include "data/universe.h"
#include "re/test.h"
#include "render/soft_renderer.h"
#include "render/system_scene.h"

namespace {

using re::test::check;

void put(std::vector<std::uint8_t>& file, size_t at, std::uint32_t value, size_t bytes = 4) {
    for (size_t i = 0; i < bytes; ++i) file.at(at + i) = static_cast<std::uint8_t>(value >> (8 * i));
}

// A DLL that holds one string table with "Hi" as its second string, and nothing else.
std::vector<std::uint8_t> tiny_dll() {
    constexpr size_t kPe = 0x40, kSection = kPe + 24, kRaw = 0x200, kAddress = 0x1000;
    std::vector<std::uint8_t> file(kRaw + 0x100);
    put(file, 0, 0x5A4D, 2);
    put(file, 0x3C, kPe);
    put(file, kPe, 0x4550);
    put(file, kPe + 6, 1, 2);  // one section, no optional header
    std::memcpy(file.data() + kSection, ".rsrc", 5);
    put(file, kSection + 12, kAddress);
    put(file, kSection + 20, kRaw);
    // type 6 -> block 3 -> one language -> data
    for (const size_t directory : {0x00, 0x18, 0x30}) put(file, kRaw + directory + 14, 1, 2);
    put(file, kRaw + 0x10, 6);
    put(file, kRaw + 0x14, 0x80000018u);
    put(file, kRaw + 0x28, 3);
    put(file, kRaw + 0x2C, 0x80000030u);
    put(file, kRaw + 0x44, 0x48);
    put(file, kRaw + 0x48, kAddress + 0x60);
    put(file, kRaw + 0x4C, 36);
    put(file, kRaw + 0x62, 2, 2);  // the first string is empty
    put(file, kRaw + 0x64, 'H', 2);
    put(file, kRaw + 0x66, 'i', 2);
    return file;
}

struct Count {
    long long total = 0;
    long long good = 0;
    std::string first_bad;

    void pass() {
        ++total;
        ++good;
    }
    void fail(const std::string& what) {
        ++total;
        if (first_bad.empty()) first_bad = what;
    }
    void expect_name(const std::string& found, const std::string& what) {
        if (found.empty())
            fail(what);
        else
            pass();
    }
    void report(const char* key) const {
        check(total > 0 && good == total, std::string(key) + ": " + std::to_string(good) + " of " +
                                              std::to_string(total) +
                                              (first_bad.empty() ? "" : ", first: " + first_bad));
        re::test::progress(key, good, total);
    }
};

void count_textures(const fl::UtfNode& library, const std::string& path, Count& count) {
    for (const fl::UtfNode& node : library.children) {
        const fl::UtfNode* data = fl::texture_data(node);
        if (!data) continue;  // a folder without a picture
        try {
            fl::decode_texture(data->data);
            count.pass();
        } catch (const std::exception& error) {
            count.fail(path + " " + node.name + ": " + error.what());
        }
    }
}

bool is_utf_file(const std::string& path) {
    static const std::set<std::string> kinds{".utf", ".cmp", ".3db", ".mat", ".txm", ".sph", ".dfm", ".ale"};
    return kinds.count(fl::extension(fl::lower(path))) > 0;
}

}  // namespace

RE_TEST(resource_dll_strings) {
    const std::vector<std::uint8_t> file = tiny_dll();
    const fl::ResourceTexts texts = fl::parse_resource_dll({file.data(), file.size()});
    check(texts.names.size() == 1 && texts.names.count(33) && texts.names.at(33) == "Hi", "string 33 of block 3");
    bool rejected = false;
    try {
        fl::parse_resource_dll({file.data(), 0x250});
    } catch (const std::exception&) {
        rejected = true;
    }
    check(rejected, "a cut file is rejected");
}

RE_TEST_DATA(data_all_textures_decode) {
    Count count;
    for (const std::string& path : fl::list_files(game_dir)) {
        if (!is_utf_file(path)) continue;
        const fl::Utf utf = fl::Utf::parse(fl::read_file(path));
        if (const fl::UtfNode* library = utf.root().child("texture library")) count_textures(*library, path, count);
    }
    count.report("textures");
}

// Every name the systems and their objects ask for exists in the resource DLLs.
RE_TEST_DATA(data_names_resolve) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    check(!texts.names.empty() && !texts.infocards.empty(), "names and infocards read");
    Count count;
    for (const fl::StarSystem& listed : fl::list_systems(install)) {
        const fl::StarSystem system = fl::load_system(install, listed.nickname);
        if (system.name) count.expect_name(texts.name(system.name), system.nickname);
        for (const fl::SystemObject& object : system.objects)
            if (object.name) count.expect_name(texts.name(object.name), object.nickname);
    }
    count.report("names");
}

RE_TEST_DATA(data_all_systems_load) {
    const fl::Install install = fl::open_install(game_dir);
    Count count;
    for (const fl::StarSystem& listed : fl::list_systems(install)) {
        try {
            fl::load_scenery(install, fl::load_system(install, listed.nickname));
            count.pass();
        } catch (const std::exception& error) {
            count.fail(listed.nickname + ": " + error.what());
        }
    }
    count.report("systems");
}

// Whose a base is decides whether it takes the player: every place one lands at names a faction of the game.
RE_TEST_DATA(data_bases_have_factions) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::FactionBook factions = fl::load_factions(install);
    int bases = 0, without = 0;
    for (const fl::StarSystem& listed : fl::list_systems(install))
        for (const fl::SystemObject& object : fl::load_system(install, listed.nickname).objects) {
            if (object.dock_with.empty()) continue;
            ++bases;
            if (factions.find(object.faction)) continue;
            ++without;
            std::printf("     %s of %s: '%s'\n", object.nickname.c_str(), object.dock_with.c_str(),
                        object.faction.c_str());
        }
    std::printf("     %d docks of bases, %d without a faction\n", bases, without);
    check(bases > 100 && without == 0, "every dock of a base has a faction");
}

RE_TEST_DATA(data_system_picture) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Scenery scenery = fl::load_scenery(install, fl::load_system(install, "Li01"));
    const size_t focus = fl::focus_body(scenery, "");
    check(scenery.bodies.size() > 20, "objects of the start system: " + std::to_string(scenery.bodies.size()));
    check(fl::same_name(scenery.bodies[focus].type, "PLANET"), "looks at a planet: " + scenery.bodies[focus].nickname);
    const fl::Scene scene = fl::show_system(scenery, focus, 0.0f, 16.0f / 9.0f);
    const fl::Image image = fl::render_software(scene, 1920, 1080);
    const auto covered = std::count_if(image.pixels.begin(), image.pixels.end(),
                                       [&](std::uint32_t pixel) { return pixel != scene.background; });
    check(covered > 300000, "planet and stations cover pixels: " + std::to_string(covered));
    check(std::set<std::uint32_t>(image.pixels.begin(), image.pixels.end()).size() > 2000, "textured");
    fl::write_bmp(game_dir + "/../system.bmp", image);  // .local/system.bmp, to look at
}
