// PE and resource layout after the public PE/COFF description; which resource types the game uses is known from
// Librelancer (MIT, Data/Dll/ResourceDll.cs).
#include "assets/dll.h"

#include <stdexcept>
#include <vector>

namespace fl {
namespace {

constexpr std::uint32_t kStringTable = 6;
constexpr std::uint32_t kHtml = 23;
constexpr std::uint32_t kSubdirectory = 0x80000000u;

struct Section {
    ByteView file;
    size_t raw = 0;             // position of the resource section in the file
    std::uint32_t address = 0;  // its address in memory, 0: no resources
};

struct Entry {
    std::uint32_t id = 0;
    std::uint32_t offset = 0;  // inside the resource section
};

Section find_resources(ByteView file) {
    if (file.read<std::uint16_t>(0) != 0x5A4D) throw std::runtime_error("not a PE file");
    const size_t header = file.read<std::uint32_t>(0x3C);
    if (file.read<std::uint32_t>(header) != 0x4550) throw std::runtime_error("not a PE file");
    const size_t count = file.read<std::uint16_t>(header + 6);
    const size_t first = header + 24 + file.read<std::uint16_t>(header + 20);
    for (size_t i = 0; i < count; ++i) {
        const ByteView section = file.sub(first + i * 40, 40);
        if (std::memcmp(section.data, ".rsrc\0\0\0", 8) != 0) continue;
        return {file, section.read<std::uint32_t>(20), section.read<std::uint32_t>(12)};
    }
    return {file, 0, 0};
}

// The entries of the directory at `offset`; named entries are left out, the game only uses numbers.
std::vector<Entry> directory(const Section& section, std::uint32_t offset) {
    const size_t at = section.raw + offset;
    const size_t named = section.file.read<std::uint16_t>(at + 12);
    const size_t numbered = section.file.read<std::uint16_t>(at + 14);
    std::vector<Entry> entries;
    for (size_t i = named; i < named + numbered; ++i) {
        const ByteView entry = section.file.sub(at + 16 + i * 8, 8);
        entries.push_back({entry.read<std::uint32_t>(0), entry.read<std::uint32_t>(4)});
    }
    return entries;
}

std::uint32_t subdirectory(const Entry& entry) {
    if (!(entry.offset & kSubdirectory)) throw std::runtime_error("damaged resource directory");
    return entry.offset & ~kSubdirectory;
}

// The data of the first language of one resource, its number in `language`.
ByteView first_language(const Section& section, const Entry& resource, std::uint32_t& language) {
    const std::vector<Entry> languages = directory(section, subdirectory(resource));
    if (languages.empty() || (languages[0].offset & kSubdirectory))
        throw std::runtime_error("damaged resource directory");
    language = languages[0].id;
    const ByteView data = section.file.sub(section.raw + languages[0].offset, 8);
    const auto address = data.read<std::uint32_t>(0);
    if (address < section.address) throw std::runtime_error("resource outside its section");
    return section.file.sub(section.raw + (address - section.address), data.read<std::uint32_t>(4));
}

void append_utf8(std::string& out, std::uint32_t code) {
    if (code < 0x80) {
        out += static_cast<char>(code);
        return;
    }
    const int extra = code < 0x800 ? 1 : code < 0x10000 ? 2 : 3;
    out += static_cast<char>((0xF00u >> (extra + 1) & 0xFFu) | (code >> (6 * extra)));
    for (int i = extra - 1; i >= 0; --i) out += static_cast<char>(0x80u | ((code >> (6 * i)) & 0x3Fu));
}

// UTF-16 little endian; a single trailing byte is ignored.
std::string from_utf16(ByteView text) {
    std::string out;
    for (size_t at = 0; at + 1 < text.size; at += 2) {
        std::uint32_t code = text.read<std::uint16_t>(at);
        if (code >= 0xD800 && code < 0xDC00 && at + 3 < text.size) {
            const std::uint32_t low = text.read<std::uint16_t>(at + 2);
            if (low >= 0xDC00 && low < 0xE000) {
                code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                at += 2;
            }
        }
        if (at == 0 && code == 0xFEFF) continue;  // byte order mark
        append_utf8(out, code);
    }
    return out;
}

// A block holds 16 strings, each with its length in front.
void add_strings(ByteView block, std::uint32_t block_id, ResourceTexts& texts) {
    if (block_id == 0) throw std::runtime_error("damaged string table");
    size_t at = 0;
    for (std::uint32_t i = 0; i < 16; ++i) {
        const size_t bytes = size_t{block.read<std::uint16_t>(at)} * 2;
        at += 2;
        if (bytes) texts.names.emplace((block_id - 1) * 16 + i, from_utf16(block.sub(at, bytes)));
        at += bytes;
    }
}

}  // namespace

ResourceTexts parse_resource_dll(ByteView file) {
    const Section section = find_resources(file);
    ResourceTexts texts;
    if (!section.address) return texts;
    for (const Entry& type : directory(section, 0)) {
        if (type.id != kStringTable && type.id != kHtml) continue;
        for (const Entry& resource : directory(section, subdirectory(type))) {
            std::uint32_t language = 0;
            const ByteView data = first_language(section, resource, language);
            if (type.id == kStringTable) {
                texts.language = language;
                add_strings(data, resource.id, texts);
            } else {
                texts.infocards.emplace(resource.id, from_utf16(data));
            }
        }
    }
    return texts;
}

}  // namespace fl
