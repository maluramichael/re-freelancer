#include "data/voices.h"

#include <cstdio>

#include "assets/ini.h"
#include "core/files.h"
#include "core/text.h"
#include "data/sounds.h"

namespace fl {
namespace {

// A [Voice] starts a voice, by its own name (nickname) or adding to one of another file (extend); the [Sound]
// sections after it are its lines.
void take_voices(const std::vector<IniSection>& sections,
                 std::map<std::string, std::map<std::uint32_t, float>>& decibels) {
    std::string voice;
    for (const IniSection& section : sections) {
        if (same_name(section.name, "Voice")) {
            voice = lower(text_value(section, "nickname"));
            if (voice.empty()) voice = lower(text_value(section, "extend"));
        } else if (same_name(section.name, "Sound")) {
            const IniEntry* level = find_entry(section, "attenuation");
            if (level && !level->values.empty())
                decibels[voice][line_id(text_value(section, "msg"))] = number(level->values.front());
        }
    }
}

}  // namespace

// A CRC with the polynomial 0xA001 moved up to 30 bits, its bytes swapped, the top bit set. The game's ID of a name,
// known to the modders; Librelancer has it as FLHash.CreateID. Every line of every voices file is found by it.
std::uint32_t line_id(const std::string& name) {
    std::uint32_t crc = 0;
    for (const char c : lower(name)) {
        std::uint32_t entry = (crc ^ static_cast<std::uint8_t>(c)) & 0xFFu;
        for (int bit = 0; bit < 8; ++bit) entry = (entry >> 1) ^ ((entry & 1u) ? 0xA001u << 14 : 0u);
        crc = (crc >> 8) ^ entry;
    }
    const std::uint32_t swapped = (crc >> 24) | ((crc >> 8) & 0xFF00u) | ((crc << 8) & 0xFF0000u) | (crc << 24);
    return (swapped >> 2) | 0x80000000u;
}

Voices::Voices(const Install& install) : data_dir_(install.data_dir) {
    for (const DataFile& file : install.data_files)
        if (file.key == "voices" && !file.path.empty()) take_voices(parse_ini(read_file(file.path)), decibel_);
}

const Utf* Voices::file(const std::string& voice) {
    const auto known = files_.find(voice);
    if (known != files_.end()) return known->second.get();
    std::unique_ptr<Utf>& file = files_[voice];
    const std::string path = resolve(data_dir_, "AUDIO/" + voice + ".utf");
    if (path.empty()) return nullptr;
    try {
        file = std::make_unique<Utf>(Utf::parse(read_file(path)));
    } catch (const std::exception& error) {
        std::printf("%s.utf: %s\n", voice.c_str(), error.what());
    }
    return file.get();
}

VoiceLine Voices::find(const std::string& voice, const std::string& line) {
    VoiceLine found;
    const std::string speaker = lower(voice);
    const Utf* utf = speaker.empty() ? nullptr : file(speaker);
    if (!utf) return found;
    const std::uint32_t id = line_id(line);
    char name[11];
    std::snprintf(name, sizeof name, "0x%08X", static_cast<unsigned>(id));
    const UtfNode* node = utf->root().child(name);
    if (!node) return found;
    try {
        found.clip = std::make_shared<const Clip>(decode_wave(node->data));
    } catch (const std::exception& error) {
        std::printf("%s.utf %s: %s\n", speaker.c_str(), name, error.what());
        return found;
    }
    const auto levels = decibel_.find(speaker);
    if (levels == decibel_.end()) return found;
    const auto level = levels->second.find(id);
    if (level != levels->second.end()) found.gain = decibel(level->second);
    return found;
}

}  // namespace fl
