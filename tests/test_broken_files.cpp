// Broken game files must end in an exception or in a result, never in a crash, a read out of bounds, a loop without an
// end or a giant allocation. The cases change bytes of files at random places, always the same ones (seeded). They find
// most under the sanitizers (job "sanitizers" in .github/workflows/platforms.yml). FREELANCER_TEST_BROKEN_ROUNDS sets
// how often each file is changed.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <limits>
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
#include "assets/mesh.h"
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
#include "game/particles.h"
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

// A file to damage, and the places in it where that is done.
struct Sample {
    std::string name;
    Bytes bytes;
    std::vector<Place> places;
};

Sample whole(const std::string& name, const Bytes& bytes, size_t reach = size_t(-1)) {
    return {name, bytes, {{0, std::min(reach, bytes.size())}}};
}

// Changes one to four values, half of them in the first bytes of a place, where the counts and offsets are. One change
// in eight also cuts the file off.
Bytes damaged(const Sample& sample, std::mt19937& random) {
    Bytes bytes = sample.bytes;
    for (size_t n = below(random, 4) + 1; n > 0; --n) {
        const Place& place = sample.places[below(random, sample.places.size())];
        const size_t reach = below(random, 2) == 0 ? std::min<size_t>(place.size, 0x40) : place.size;
        change_value(bytes, place.offset + below(random, reach), random);
    }
    if (below(random, 8) == 0) bytes.resize(below(random, bytes.size()));
    return bytes;
}

void read_changed(const Sample& sample, int count, const Reader& read) {
    if (sample.bytes.empty() || sample.places.empty()) {
        check(false, sample.name + ": nothing to change");
        return;
    }
    read(sample.bytes);  // the whole file is read: the case changes something that is used
    std::mt19937 random(0x1234567u);
    for (int round = 0; round < count; ++round)
        expect_handled(sample.name + " round " + std::to_string(round), damaged(sample, random), read);
}

Bytes game_file(const std::string& game, const std::string& name) {
    const std::string path = fl::resolve(game, name);
    if (path.empty()) throw std::runtime_error("no " + name);
    return fl::read_file(path);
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
    const fl::EffectFile file = fl::parse_effects(utf);
    for (const fl::EffectDef& effect : file.effects) {
        fl::ParticleSystem system(file, effect, 1);
        for (int step = 0; step < 10; ++step) system.update(0.1, {}, 0.5f);
    }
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

// The smallest valid file of each kind, so that the cases reach behind the first checks without game data.
struct Node {
    std::string name;
    Bytes data;
    std::vector<Node> children;  // a folder if not empty
};

void set(Bytes& bytes, size_t at, std::uint32_t value, size_t width = 4) {
    std::memcpy(bytes.data() + at, &value, width);
}

void set_float(Bytes& bytes, size_t at, float value) {
    std::memcpy(bytes.data() + at, &value, 4);
}

Bytes utf_file(const std::vector<Node>& top) {
    constexpr std::uint32_t kHeader = 56, kEntry = 44;
    Bytes nodes, names{0}, payload;
    const std::function<std::uint32_t(const Node&)> add = [&](const Node& node) {
        const auto at = static_cast<std::uint32_t>(nodes.size());
        nodes.resize(nodes.size() + kEntry);
        set(nodes, at + 4, static_cast<std::uint32_t>(names.size()));
        names.insert(names.end(), node.name.begin(), node.name.end());
        names.push_back(0);
        set(nodes, at + 8, node.children.empty() ? 0x80u : 0x10u);
        if (node.children.empty()) {
            set(nodes, at + 16, static_cast<std::uint32_t>(payload.size()));
            set(nodes, at + 24, static_cast<std::uint32_t>(node.data.size()));
            payload.insert(payload.end(), node.data.begin(), node.data.end());
        }
        std::uint32_t last = 0;
        for (const Node& child : node.children) {
            const std::uint32_t added = add(child);
            set(nodes, last ? last : at + 16, added);  // the first child, then the next of the one before
            last = added;
        }
        return at;
    };
    add({"\\", {}, top});
    Bytes out = text("UTF ");
    out.resize(kHeader);
    set(out, 4, 0x101);
    set(out, 8, kHeader);
    set(out, 12, static_cast<std::uint32_t>(nodes.size()));
    set(out, 20, kEntry);
    set(out, 24, static_cast<std::uint32_t>(kHeader + nodes.size()));
    set(out, 32, static_cast<std::uint32_t>(names.size()));
    set(out, 36, static_cast<std::uint32_t>(kHeader + nodes.size() + names.size()));
    for (const Bytes* part : {&nodes, &names, &payload}) out.insert(out.end(), part->begin(), part->end());
    return out;
}

// One triangle of one material.
Bytes model_file() {
    Bytes mesh(16 + 12 + 3 * 2 + 3 * 32);
    set(mesh, 8, 1, 2);       // groups
    set(mesh, 10, 3, 2);      // indices
    set(mesh, 12, 0x112, 2);  // position, normal, one texture place
    set(mesh, 14, 3, 2);      // vertices
    set(mesh, 16 + 8, 3, 2);  // indices of the group
    for (std::uint32_t i = 0; i < 3; ++i) set(mesh, 28 + i * 2, i, 2);
    Bytes ref(60);
    set(ref, 4, fl::name_crc("a.vms"));
    set(ref, 18, 1, 2);
    return utf_file(
        {{"VMeshLibrary", {}, {{"a.vms", {}, {{"VMeshData", mesh, {}}}}}}, {"VMeshPart", {}, {{"VMeshRef", ref, {}}}}});
}

void append_float(Bytes& bytes, float value) {
    bytes.resize(bytes.size() + 4);
    set_float(bytes, bytes.size() - 4, value);
}

void append_word(Bytes& bytes, std::uint32_t value) {
    bytes.resize(bytes.size() + 2);
    set(bytes, bytes.size() - 2, value, 2);
}

// Length, the characters with their zero, padded to an even length.
void append_name(Bytes& bytes, const std::string& name) {
    const size_t length = name.size() + 1;
    append_word(bytes, static_cast<std::uint32_t>(length));
    bytes.insert(bytes.end(), name.begin(), name.end());
    bytes.resize(bytes.size() + 1 + (length & 1));
}

// An emitter that feeds one appearance.
Bytes effect_file(float at_once) {
    Bytes nodes;
    append_float(nodes, 1.1f);
    append(nodes, 2);
    for (const char* kind : {"FxCubeEmitter", "FxBasicAppearance"}) {
        append_name(nodes, kind);
        append_word(nodes, 0x103);  // text
        append(nodes, fl::ale_id("Node_Name"));
        append_name(nodes, kind);
        append_word(nodes, 0x003);  // float
        append(nodes, fl::ale_id("Emitter_InitialParticles"));
        append_float(nodes, at_once);
        append_word(nodes, 0);
    }
    Bytes library;
    append_float(library, 1.1f);
    append(library, 1);
    append_name(library, "effect");
    library.resize(library.size() + 4 * sizeof(float));
    append(library, 2);  // parts: flag, node, parent, index
    for (const std::uint32_t value :
         {0u, fl::ale_id("FxCubeEmitter"), 0u, 1u, 0u, fl::ale_id("FxBasicAppearance"), 0u, 2u})
        append(library, value);
    append(library, 1);  // pairs
    append(library, 1);
    append(library, 2);
    return utf_file({{"ALEffectLib", {}, {{"ALEffectLib", library, {}}}},
                     {"AlchemyNodeLibrary", {}, {{"AlchemyNodeLibrary", nodes, {}}}}});
}

// One trigger with one value of each type.
Bytes ini_file() {
    const std::string strings("Trigger\0nickname\0", 17);
    Bytes out = text("BINI");
    append(out, 1);
    append(out, 0);  // where the strings begin
    append_word(out, 0);
    append_word(out, 1);
    append_word(out, 8);
    out.push_back(3);
    for (const int type : {1, 2, 3}) {
        out.push_back(static_cast<std::uint8_t>(type));
        append(out, 0);
    }
    set(out, 8, static_cast<std::uint32_t>(out.size()));
    out.insert(out.end(), strings.begin(), strings.end());
    return out;
}

// One hull of one face.
Bytes sur_file() {
    Bytes block(48 + 28 + 16 + 16 + 3 * 16);
    set(block, 32, 48);      // the root node
    set(block, 48 + 4, 28);  // its hull
    set(block, 76, 32);      // the points, from the hull
    set(block, 76 + 8, 4);   // a leaf
    set(block, 76 + 12, 1, 2);
    for (std::uint32_t i = 0; i < 3; ++i) set(block, 92 + 4 + i * 4, i, 2);
    Bytes out = text("vers");
    for (const std::uint32_t value : {0x40000000u, 1u, 1u, 0x66727573u /* surf */}) append(out, value);
    append(out, static_cast<std::uint32_t>(block.size()));
    out.insert(out.end(), block.begin(), block.end());
    return out;
}

Bytes tga_file() {
    Bytes out(18 + 2 * 2 * 4);
    out[2] = 2;  // true colour
    set(out, 12, 2, 2);
    set(out, 14, 2, 2);
    out[16] = 32;
    return out;
}

Bytes dds_file() {
    Bytes out(128 + 8);
    std::memcpy(out.data(), "DDS ", 4);
    set(out, 12, 4);
    set(out, 16, 4);
    std::memcpy(out.data() + 84, "DXT1", 4);
    return out;
}

bool throws(const std::function<void()>& run) {
    try {
        run();
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

// A reader and what a file has to begin with to get past its first check.
struct Kind {
    const char* name;
    Bytes magic;
    Reader read;
};

std::vector<Kind> kinds_of_blocks() {
    Bytes utf = text("UTF ");
    append(utf, 0x101);
    Bytes bini = text("BINI");
    append(bini, 1);
    Bytes sur = text("vers");
    append(sur, 0x40000000u);
    return {{"utf", utf, read_utf},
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
            {"state", {}, read_state}};
}

// The magic with `size` bytes behind it, all `fill`, or random ones for -1.
Bytes block(const Kind& kind, size_t size, int fill, std::mt19937& random) {
    Bytes bytes = kind.magic;
    for (size_t i = 0; i < size; ++i) bytes.push_back(static_cast<std::uint8_t>(fill < 0 ? random() : fill));
    return bytes;
}

void read_blocks(const Kind& kind, size_t size, std::mt19937& random) {
    const std::string what = std::string(kind.name) + ", " + std::to_string(size) + " bytes";
    expect_handled(what + " of zeros", block(kind, size, 0, random), kind.read);
    expect_handled(what + " of ones", block(kind, size, 0xff, random), kind.read);
    for (int round = 0; round < rounds(20); ++round)
        expect_handled(what + " of noise", block(kind, size, -1, random), kind.read);
}

// Plain samples are format 1, MP3 is 0x55: the two have decoders of their own.
bool is_wave_of(const Bytes& bytes, std::uint8_t format) {
    const std::string name = "fmt ";
    const auto at = std::search(bytes.begin(), bytes.end(), name.begin(), name.end());
    return bytes.end() - at > 8 && at[8] == format;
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

RE_TEST(broken_effect_values) {
    for (const float at_once :
         {-3.0f, 1e30f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()})
        expect_handled("at once " + std::to_string(at_once), effect_file(at_once), read_utf);
}

// Needs no game data: the smallest valid files, damaged.
RE_TEST(broken_small_files) {
    Bytes pcm = wave(1, 16, 8);
    pcm.resize(pcm.size() + 8);
    const struct {
        const char* name;
        Bytes bytes;
        Reader read;
    } files[] = {{"model", model_file(), read_utf}, {"effect", effect_file(3), read_utf},
                 {"ini", ini_file(), read_ini},     {"sur", sur_file(), read_sur},
                 {"tga", tga_file(), read_texture}, {"dds", dds_file(), read_texture},
                 {"wave", pcm, read_wave},          {"script", nested_tables(3), read_scene}};
    for (const auto& file : files) read_changed(whole(file.name, file.bytes), rounds(300), file.read);
    read_model(fl::Utf::parse(files[0].bytes));
    check(fl::parse_effects(fl::Utf::parse(files[1].bytes)).effects.size() == 1, "the small effect is read");
}

// Needs no game data: every reader, with its magic in front of zeros, ones or random bytes, in many lengths.
RE_TEST(broken_blocks_of_every_kind) {
    std::mt19937 random(0x2468ace1u);
    for (const Kind& kind : kinds_of_blocks())
        for (const size_t size : {0u, 1u, 4u, 16u, 0x7cu, 0x100u, 0x1000u}) read_blocks(kind, size, random);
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
        read_changed({file.name, bytes, utf_places(bytes)}, rounds(60), read_utf);
    }
}

RE_TEST_DATA(broken_data_files) {
    const auto read_save = [](const Bytes& b) { fl::parse_player(b); };
    const auto sample = [&](const char* name) { return whole(name, game_file(game_dir, name)); };
    read_changed(sample("DATA/MISSIONS/M01a/m01a.ini"), rounds(100), read_ini);
    read_changed(sample("EXE/NewPlayer.FL"), rounds(200), read_save);
    read_changed(sample("DATA/SCRIPTS/BASES/Ambi_Lightning.thn"), rounds(200), read_scene);
    read_changed(sample("DATA/SHIPS/LIBERTY/LI_ELITE/li_elite.sur"), rounds(200), read_sur);
    // the headers and the resource directory lie at the front of a large file
    const std::string dll = "EXE/NameResources.dll";
    read_changed(whole(dll, game_file(game_dir, dll), 0x4000), rounds(30), read_dll);
}

// The first file of each kind below DATA, so that no case depends on one name.
RE_TEST_DATA(broken_pictures_and_sounds) {
    const std::vector<std::string> files = fl::list_files(fl::resolve(game_dir, "DATA"));
    const struct {
        const char* extension;
        std::uint8_t format;  // of a wave file, else 0
        Reader read;
    } kinds[] = {{".tga", 0, read_texture}, {".wav", 1, read_wave}, {".wav", 0x55, read_wave}};
    for (const auto& kind : kinds) {
        const auto found = std::find_if(files.begin(), files.end(), [&](const std::string& path) {
            return fl::extension(path) == kind.extension &&
                   (kind.format == 0 || is_wave_of(fl::read_file(path), kind.format));
        });
        if (found == files.end()) {
            check(false, std::string("no file to change: ") + kind.extension);
            continue;
        }
        const Bytes bytes = fl::read_file(*found);
        read_changed(whole(*found, bytes), rounds(60), kind.read);
    }
}
