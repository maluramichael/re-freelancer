// Format readers against small files built here: runs without game data (CI).
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <string>

#include "assets/ini.h"
#include "assets/utf.h"
#include "re/test.h"

namespace {

using re::test::check;

void put(fl::Bytes& bytes, std::uint32_t value, int width = 4) {
    for (int i = 0; i < width; ++i) bytes.push_back(static_cast<std::uint8_t>(value >> (8 * i)));
}

void put_text(fl::Bytes& bytes, const std::string& text) {
    bytes.insert(bytes.end(), text.begin(), text.end());
}

// Root folder "\" with one file "Data" holding "abc". `peer` of the file node is 0 unless a test breaks it.
fl::Bytes sample_utf(std::uint32_t peer = 0) {
    const std::string names("\\\0Data\0", 7);
    constexpr std::uint32_t kHeader = 56, kEntry = 44, kNodes = 2 * kEntry;
    fl::Bytes b;
    put_text(b, "UTF ");
    put(b, 0x101);
    put(b, kHeader);
    put(b, kNodes);
    put(b, 0);
    put(b, kEntry);
    put(b, kHeader + kNodes);
    put(b, static_cast<std::uint32_t>(names.size()));
    put(b, static_cast<std::uint32_t>(names.size()));
    put(b, kHeader + kNodes + static_cast<std::uint32_t>(names.size()));
    b.resize(kHeader);
    const auto node = [&](std::uint32_t next, std::uint32_t name, std::uint32_t flags, std::uint32_t target,
                          std::uint32_t size) {
        const size_t start = b.size();
        for (const std::uint32_t v : {next, name, flags, 0u, target, size, size}) put(b, v);
        b.resize(start + kEntry);
    };
    node(0, 0, 0x10, kEntry, 0);
    node(peer, 2, 0x80, 0, 3);
    put_text(b, names);
    put_text(b, "abc");
    return b;
}

bool throws_on(const fl::Bytes& bytes) {
    try {
        fl::Utf::parse(bytes);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

}  // namespace

RE_TEST(utf_reads_tree) {
    const fl::Utf utf = fl::Utf::parse(sample_utf());
    check(utf.node_count() == 2, "two nodes");
    const fl::UtfNode* data = utf.root().find("data");
    check(data && !data->is_folder && data->data.size == 3, "file node found ignoring case");
    check(data && std::memcmp(data->data.data, "abc", 3) == 0, "file content");
    check(utf.root().find("data/nothing") == nullptr, "missing path");
}

RE_TEST(utf_rejects_damage) {
    fl::Bytes cut = sample_utf();
    cut.resize(cut.size() - 1);
    check(throws_on(cut), "data past the end");
    check(throws_on(sample_utf(44)), "node list that points back to itself");
    fl::Bytes wrong = sample_utf();
    wrong[0] = 'X';
    check(throws_on(wrong), "wrong magic");
}

RE_TEST(ini_reads_binary) {
    const std::string strings("Ship\0nickname\0li_fighter\0", 25);
    fl::Bytes b;
    put_text(b, "BINI");
    put(b, 1);
    put(b, 0);     // string block offset, patched below
    put(b, 0, 2);  // section "Ship"
    put(b, 1, 2);
    put(b, 5, 2);  // entry "nickname" with four values
    put(b, 4, 1);
    put(b, 3, 1);
    put(b, 14);
    put(b, 1, 1);
    put(b, static_cast<std::uint32_t>(-7));
    put(b, 2, 1);
    put(b, 0x3FC00000);  // 1.5f
    put(b, 0, 1);
    put(b, 1, 1);
    const auto offset = static_cast<std::uint32_t>(b.size());
    std::memcpy(b.data() + 8, &offset, 4);
    put_text(b, strings);

    const auto sections = fl::parse_ini(b);
    check(sections.size() == 1 && sections[0].name == "Ship", "one section");
    check(sections.size() == 1 && sections[0].entries.size() == 1, "one entry");
    if (sections.size() != 1 || sections[0].entries.size() != 1) return;
    const fl::IniEntry& entry = sections[0].entries[0];
    check(entry.name == "nickname" && entry.values.size() == 4, "entry name and value count");
    if (entry.values.size() != 4) return;
    check(entry.values[0].text == "li_fighter", "string value");
    check(entry.values[1].integer == -7, "integer value");
    check(entry.values[2].real == 1.5f, "float value");
    check(entry.values[3].type == fl::IniValue::Type::Bool && entry.values[3].integer == 1, "boolean value");
}

RE_TEST(ini_value_of_falls_back) {
    const std::string text = "[Ship]\nempty\nmass = 12.5\nnickname = Li_Fighter\n";
    const auto sections = fl::parse_ini(fl::Bytes(text.begin(), text.end()));
    const fl::IniSection& ship = sections.at(0);
    check(fl::value_of(ship, "missing") == 0 && fl::value_of(ship, "missing", 3) == 3, "missing entry");
    check(fl::value_of(ship, "empty", 3) == 3, "entry without a value");
    check(fl::value_of(ship, "mass", 3) == 12.5f, "entry with a value");
    check(fl::nickname_of(ship) == "li_fighter", "nickname in lower case");
}

RE_TEST(ini_reads_text) {
    const std::string text =
        "; comment\r\n[;Off]\r\nskipped = 1\r\n[Data]\r\n  sounds = a.ini ;note\r\n sounds=b.ini\r\nsize = "
        "1,2\r\nflag\r\n";
    const auto sections = fl::parse_ini(fl::Bytes(text.begin(), text.end()));
    check(sections.size() == 1 && sections[0].name == "Data", "commented-out section is skipped");
    if (sections.size() != 1 || sections[0].entries.size() != 4) {
        check(false, "four entries");
        return;
    }
    const auto& e = sections[0].entries;
    check(e[0].values.size() == 1 && e[0].values[0].text == "a.ini", "comment cut off");
    check(e[1].name == "sounds" && e[1].values[0].text == "b.ini", "repeated name keeps its order");
    check(e[2].values.size() == 2 && e[2].values[1].text == "2", "comma separated values");
    check(e[3].name == "flag" && e[3].values.empty(), "name without value");
}
