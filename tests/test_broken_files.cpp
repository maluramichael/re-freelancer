// Broken game files must end in an exception or in a result, never in a crash, a read out of bounds, a loop without an
// end or a giant allocation. The cases change bytes of files at random places, always the same ones (seeded). They find
// most under the sanitizers (job "sanitizers" in .github/workflows/platforms.yml). FREELANCER_TEST_BROKEN_ROUNDS sets
// how often each file is changed.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <new>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

#include "assets/dll.h"
#include "assets/effect.h"
#include "assets/figure.h"
#include "assets/ini.h"
#include "assets/material.h"
#include "assets/model.h"
#include "assets/motion.h"
#include "assets/sphere.h"
#include "assets/sur.h"
#include "assets/texture.h"
#include "assets/wave.h"
#include "config/settings.h"
#include "core/archive.h"
#include "core/files.h"
#include "data/mission.h"
#include "data/save.h"
#include "data/scene_script.h"
#include "data/script.h"
#include "data/texts.h"
#include "re/test.h"

using re::test::check;

namespace {

using fl::Bytes;
using Reader = std::function<void(const Bytes&)>;

struct Place {
    size_t offset, size;
};

fl::ByteView view(const Bytes& bytes) {
    return {bytes.data(), bytes.size()};
}

// An exception with a message is the right answer to a broken file. Running out of memory is not: then a size from the
// file was believed.
void expect_handled(const std::string& what, const Bytes& bytes, const Reader& read) {
    try {
        read(bytes);
    } catch (const std::bad_alloc&) {
        check(false, what + ": a size from the file was allocated unchecked");
    } catch (const std::length_error&) {
        check(false, what + ": a size from the file was allocated unchecked");
    } catch (const std::exception& error) {
        if (!*error.what()) check(false, what + ": an exception without a message");
    }
}

// mt19937 gives the same numbers everywhere, the distributions of the standard library do not.
size_t below(std::mt19937& random, size_t limit) {
    return limit == 0 ? 0 : random() % limit;
}

// Overwrites a value of 1, 2 or 4 bytes with one that is likely to hurt: limits, small numbers, neighbours of the old.
void change_value(Bytes& bytes, size_t at, std::mt19937& random) {
    static constexpr std::uint32_t kNasty[] = {0,          1,          2,          0x7f,       0xff,
                                               0x7fff,     0xffff,     0x10000,    0x7fffffff, 0x80000000,
                                               0xfffffff8, 0xffffffff, 0x3ffffffe, 0x7f800000, 0x7fc00000};
    static constexpr size_t kWidths[] = {1, 2, 4};
    const size_t width = std::min(kWidths[below(random, 3)], bytes.size() - at);
    std::uint32_t value = 0;
    std::memcpy(&value, bytes.data() + at, width);
    const size_t kind = below(random, 3);
    if (kind == 0)
        value = kNasty[below(random, sizeof(kNasty) / sizeof(kNasty[0]))];
    else if (kind == 1)
        value = static_cast<std::uint32_t>(random());
    else
        value += static_cast<std::uint32_t>(below(random, 9)) - 4u;
    std::memcpy(bytes.data() + at, &value, width);
}

int rounds(int normal) {
    const char* text = std::getenv("FREELANCER_TEST_BROKEN_ROUNDS");
    return text ? std::atoi(text) : normal;
}

// Changes one to four values, half of them in the first bytes of a place, where the counts and offsets are. One round
// in eight also cuts the file off.
void read_changed(const std::string& what, const Bytes& original, const std::vector<Place>& places, int count,
                  const Reader& read) {
    if (original.empty() || places.empty()) {
        check(false, what + ": nothing to change");
        return;
    }
    read(original);  // the whole file is read: the case changes something that is used
    std::mt19937 random(0x1234567u);
    for (int round = 0; round < count; ++round) {
        Bytes bytes = original;
        for (size_t n = below(random, 4) + 1; n > 0; --n) {
            const Place& place = places[below(random, places.size())];
            const size_t reach = below(random, 2) == 0 ? std::min<size_t>(place.size, 0x40) : place.size;
            change_value(bytes, place.offset + below(random, reach), random);
        }
        if (below(random, 8) == 0) bytes.resize(below(random, bytes.size()));
        expect_handled(what + " round " + std::to_string(round), bytes, read);
    }
}

Bytes game_file(const std::string& game, const std::string& name) {
    const std::string path = fl::resolve(game, name);
    if (path.empty()) throw std::runtime_error("no " + name);
    return fl::read_file(path);
}

void read_changed_file(const std::string& game, const std::string& name, int count, const Reader& read,
                       size_t reach = size_t(-1)) {
    const Bytes bytes = game_file(game, name);
    read_changed(name, bytes, {{0, std::min(reach, bytes.size())}}, count, read);
}

// The header, the node list, the names and the data of every leaf of a UTF file: without that nearly every change
// lands in the pixels and vertices.
std::vector<Place> utf_places(const Bytes& bytes) {
    const fl::ByteView file = view(bytes);
    const auto node_offset = file.read<std::uint32_t>(8), node_size = file.read<std::uint32_t>(12);
    const auto entry_size = file.read<std::uint32_t>(20);
    const auto names_offset = file.read<std::uint32_t>(24), names_size = file.read<std::uint32_t>(32);
    const auto payload = file.read<std::uint32_t>(36);
    std::vector<Place> places{{0, 56}, {node_offset, node_size}, {names_offset, names_size}};
    for (size_t at = node_offset; at + entry_size <= node_offset + node_size; at += entry_size) {
        const bool leaf = (file.read<std::uint32_t>(at + 8) & 0x80u) != 0;
        const auto used = file.read<std::uint32_t>(at + 24);
        if (leaf && used > 0) places.push_back({payload + file.read<std::uint32_t>(at + 16), used});
    }
    return places;
}

void read_motions(const fl::Utf& utf) {
    if (const fl::UtfNode* scripts = utf.root().find("Animation/Script"))
        for (const fl::UtfNode& script : scripts->children) fl::read_motion(script);
}

void read_model(const fl::Utf& utf) {
    const fl::Model model = fl::load_model(utf);
    fl::pose_parts(model, {});
    fl::Vec3 center;
    float radius = 0;
    fl::model_bounds(model, center, radius);
}

void read_figure(const fl::Utf& utf) {
    const fl::Figure figure = fl::load_figure(utf);
    std::vector<fl::Vertex> skinned;
    fl::skin(figure, fl::bind_pose(figure), skinned);
}

void read_planet(const fl::Utf& utf) {
    fl::load_sphere(utf);
}

void read_effects(const fl::Utf& utf) {
    fl::parse_effects(utf);
}

void read_animations(const fl::Utf& utf) {
    fl::parse_frame_animations(utf);
}

void read_materials(const fl::Utf& utf) {
    fl::MaterialLibrary().add(utf);
}

using UtfReader = void (*)(const fl::Utf&);
constexpr UtfReader kUtfReaders[] = {read_model,      read_figure,    read_planet, read_effects,
                                     read_animations, read_materials, read_motions};

// Every reader of UTF files gets every file: the wrong kind of file is just another broken one.
void read_utf(const Bytes& bytes) {
    const fl::Utf utf = fl::Utf::parse(bytes);
    for (const UtfReader reader : kUtfReaders) expect_handled("UTF reader", bytes, [&](const Bytes&) { reader(utf); });
}

void read_ini(const Bytes& bytes) {
    const std::vector<fl::IniSection> sections = fl::parse_ini(bytes);
    fl::parse_mission(sections);
    fl::parse_player(bytes);
    fl::read_settings(fl::IniFile(std::string(bytes.begin(), bytes.end())));
}

void read_scene(const Bytes& bytes) {
    fl::read_scene_script(fl::parse_script(bytes));
}

void read_sur(const Bytes& bytes) {
    fl::parse_sur(view(bytes));
}

void read_dll(const Bytes& bytes) {
    const fl::ResourceTexts texts = fl::parse_resource_dll(view(bytes));
    for (const auto& card : texts.infocards) {
        fl::card_lines(card.second);
        fl::plain_words(card.second);
    }
}

void read_texture(const Bytes& bytes) {
    fl::decode_texture(view(bytes));
}

void read_wave(const Bytes& bytes) {
    fl::decode_wave(view(bytes));
}

void read_state(const Bytes& bytes) {
    fl::Archive archive(view(bytes));
    std::vector<std::string> names;
    std::map<std::string, std::vector<int>> groups;
    std::set<int> numbers;
    std::deque<fl::Mat4> places;
    archive(names, groups, numbers, places);
}

void append(Bytes& bytes, std::uint32_t value) {
    const auto* p = reinterpret_cast<const std::uint8_t*>(&value);
    bytes.insert(bytes.end(), p, p + sizeof(value));
}

Bytes text(const std::string& characters) {
    return Bytes(characters.begin(), characters.end());
}

Bytes wave(std::uint16_t format, std::uint16_t bits, std::uint32_t data_size) {
    Bytes out = text("RIFF");
    append(out, 0);
    const Bytes head = text("WAVEfmt ");
    out.insert(out.end(), head.begin(), head.end());
    append(out, 16);
    append(out, format | 1u << 16);  // one channel
    append(out, 44100);
    append(out, 88200);
    append(out, 2u | static_cast<std::uint32_t>(bits) << 16);
    const Bytes data = text("data");
    out.insert(out.end(), data.begin(), data.end());
    append(out, data_size);
    return out;
}

// A Lua 3.2 chunk that builds `depth` tables inside each other.
Bytes nested_tables(int depth) {
    Bytes code = {255, 0};                                                // stack size, parameters
    for (int i = 0; i < depth; ++i) code.insert(code.end(), {22, 0});     // Table
    for (int i = 1; i < depth; ++i) code.insert(code.end(), {29, 0, 1});  // SetList: one value into the table below
    code.insert(code.end(), {25, 0, 0});                                  // SetGlobal, the end
    const auto number = [](Bytes& out, std::uint32_t value) {
        for (int shift = 24; shift >= 0; shift -= 8) out.push_back(static_cast<std::uint8_t>(value >> shift));
    };
    Bytes chunk = {0x1B, 'L', 'u', 'a', 0x32, 0};
    number(chunk, 0);  // line
    number(chunk, 0);  // source name
    number(chunk, static_cast<std::uint32_t>(code.size()));
    chunk.insert(chunk.end(), code.begin(), code.end());
    number(chunk, 0);  // locals
    number(chunk, 1);  // constants: the name of the global
    chunk.push_back(2);
    number(chunk, 2);
    chunk.insert(chunk.end(), {'a', 0});
    return chunk;
}

bool throws(const std::function<void()>& run) {
    try {
        run();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

}  // namespace

// The chunk sizes of these files wrap around in 32 bit: the reader stood still.
RE_TEST(broken_wave_chunk_size_wraps) {
    for (const std::uint32_t size : {0xffffffffu, 0xfffffff8u, 0xfffffff7u, 0xfffffff0u}) {
        Bytes bytes = wave(1, 16, size);
        append(bytes, 0);
        expect_handled("chunk size " + std::to_string(size), bytes, read_wave);
    }
    check(fl::decode_wave(view(wave(1, 16, 0))).samples.empty(), "a sound without samples is read as empty");
}

RE_TEST(broken_sur_list_size_wraps) {
    for (const std::uint32_t count : {0x3fffffffu, 0x3ffffffeu}) {
        Bytes bytes = text("vers");
        append(bytes, 0x40000000u);  // 2.0f
        append(bytes, 1);            // part
        append(bytes, 0xffffffffu);  // chunks
        const Bytes tag = text("hpid");
        bytes.insert(bytes.end(), tag.begin(), tag.end());
        append(bytes, count);
        check(throws([&] { fl::parse_sur(view(bytes)); }), "a list longer than the file is refused");
    }
}

RE_TEST(broken_script_nested_too_deep) {
    check(fl::parse_script(nested_tables(3)).items.size() == 1, "tables inside tables are read");
    check(throws([] { fl::parse_script(nested_tables(200000)); }), "tables inside tables without end are refused");
}

RE_TEST(broken_numbers_in_a_save) {
    const fl::PlayerState player = fl::parse_player(
        text("[Player]\nmoney = 1e30\nrank = -1e30\ncargo = gold, 2e9\ncargo = gold, 2e9\n[Story]\nworth_due = nan\n"));
    check(player.money > 0 && player.rank < 0 && player.cargo.at("gold") > 0 && player.worth_due == 0,
          "numbers beyond an int stop at its ends");
}

// Needs no game data: every reader, with its magic in front of zeros, ones or random bytes, in many lengths.
RE_TEST(broken_blocks_of_every_kind) {
    Bytes utf = text("UTF ");
    append(utf, 0x101);
    Bytes bini = text("BINI");
    append(bini, 1);
    Bytes sur = text("vers");
    append(sur, 0x40000000u);
    const struct {
        const char* name;
        Bytes magic;
        Reader read;
    } readers[] = {
        {"utf", utf, read_utf},
        {"ini", bini, read_ini},
        {"ini text", text("[Trigger]\nact_ = "), read_ini},
        {"script", {0x1B, 'L', 'u', 'a', 0x32, 0}, read_scene},
        {"script text", text("entities = {"), read_scene},
        {"sur", sur, read_sur},
        {"dll", text("MZ"), read_dll},
        {"dds", text("DDS "), read_texture},
        {"tga", {0, 1, 1}, read_texture},
        {"wave", wave(1, 8, 0x100), read_wave},
        {"mp3", wave(0x55, 0, 0x100), read_wave},
        {"save", text("FLS1"), [](const Bytes& b) { fl::parse_player(b); }},
        {"state", {}, read_state},
    };
    std::mt19937 random(0x2468ace1u);
    for (const auto& reader : readers) {
        for (const size_t size : {0u, 1u, 4u, 16u, 0x7cu, 0x100u, 0x1000u}) {
            const std::string what = std::string(reader.name) + ", " + std::to_string(size) + " bytes";
            for (const int fill : {0, 0xff, -1}) {
                for (int round = 0; round < (fill < 0 ? rounds(20) : 1); ++round) {
                    Bytes bytes = reader.magic;
                    for (size_t i = 0; i < size; ++i)
                        bytes.push_back(static_cast<std::uint8_t>(fill < 0 ? random() : fill));
                    expect_handled(what, bytes, reader.read);
                }
            }
        }
    }
}

RE_TEST_DATA(broken_models_and_materials) {
    const struct {
        const char* name;
        UtfReader reader;  // the one the file is for
    } files[] = {{"DATA/SHIPS/LIBERTY/LI_ELITE/li_elite.cmp", read_model},
                 {"DATA/CHARACTERS/BODIES/li_male_elite_body.dfm", read_figure},
                 {"DATA/SOLAR/PLANETS/planet_crater/planet_crater_800.sph", read_planet},
                 {"DATA/SOLAR/Solar_mat_dockable01.mat", read_materials},
                 {"DATA/FX/ENGINES/gf_br_smallengine01.ale", read_effects},
                 {"DATA/FX/animated.txm", read_animations},
                 {"DATA/CHARACTERS/ANIMATIONS/HandMale.anm", read_motions}};
    for (const auto& file : files) {
        const Bytes bytes = game_file(game_dir, file.name);
        file.reader(fl::Utf::parse(bytes));  // the whole file is read: the case changes something that is used
        read_changed(file.name, bytes, utf_places(bytes), rounds(60), read_utf);
    }
}

RE_TEST_DATA(broken_data_files) {
    read_changed_file(game_dir, "DATA/MISSIONS/M01a/m01a.ini", rounds(100), read_ini);
    read_changed_file(game_dir, "EXE/NewPlayer.FL", rounds(200), [](const Bytes& b) { fl::parse_player(b); });
    read_changed_file(game_dir, "DATA/SCRIPTS/BASES/Ambi_Lightning.thn", rounds(200), read_scene);
    read_changed_file(game_dir, "DATA/SHIPS/LIBERTY/LI_ELITE/li_elite.sur", rounds(200), read_sur);
    read_changed_file(game_dir, "EXE/NameResources.dll", rounds(30), read_dll, 0x4000);
}

// The first file of each kind below DATA, so that no case depends on one name.
RE_TEST_DATA(broken_pictures_and_sounds) {
    const std::vector<std::string> files = fl::list_files(fl::resolve(game_dir, "DATA"));
    const struct {
        const char* extension;
        Reader read;
    } kinds[] = {{".tga", read_texture}, {".wav", read_wave}};
    for (const auto& kind : kinds) {
        const auto found = std::find_if(files.begin(), files.end(),
                                        [&](const std::string& path) { return fl::extension(path) == kind.extension; });
        if (found == files.end()) continue;
        const Bytes bytes = fl::read_file(*found);
        read_changed(*found, bytes, {{0, bytes.size()}}, rounds(60), kind.read);
    }
}
