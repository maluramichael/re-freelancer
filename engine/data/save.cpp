#include "data/save.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>

#include "assets/ini.h"
#include "core/text.h"

namespace fl {

// The scheme is the one flcodec and the modding tools use (docs/quellen.md): XOR with a key that counts up.
Bytes decode_save(Bytes bytes) {
    constexpr char kMagic[] = "FLS1", kKey[] = "Gene";
    if (bytes.size() < 4 || !std::equal(kMagic, kMagic + 4, bytes.begin())) return bytes;
    bytes.erase(bytes.begin(), bytes.begin() + 4);
    for (size_t i = 0; i < bytes.size(); ++i)
        bytes[i] ^= static_cast<std::uint8_t>(((static_cast<unsigned>(kKey[i % 4]) + i) % 256) | 0x80);
    return bytes;
}

namespace {

constexpr char kDigits[] = "0123456789abcdef";
constexpr size_t kStateLine = 64;  // bytes of the state per line of the file

// The bytes of a `state` line behind the ones before. A damaged line is caught by the state's own checksum.
void parse_hex(const std::string& text, Bytes& out) {
    const auto digit = [](char c) { return static_cast<unsigned>(c <= '9' ? c - '0' : c - 'a' + 10) & 15u; };
    for (size_t i = 0; i + 1 < text.size(); i += 2)
        out.push_back(static_cast<std::uint8_t>(digit(text[i]) << 4 | digit(text[i + 1])));
}

void parse_story(const IniSection& section, PlayerState& player) {
    for (const IniEntry& entry : section.entries) {
        if (entry.values.empty()) continue;
        const std::string& first = entry.values[0].text;
        if (same_name(entry.name, "mission")) player.mission = first;
        if (same_name(entry.name, "resume")) player.resume = first;
        if (same_name(entry.name, "done")) player.done.push_back(first);
        if (same_name(entry.name, "state")) parse_hex(first, player.state);
    }
}

void parse_player_entry(const IniEntry& entry, PlayerState& player) {
    if (entry.values.empty()) return;
    const IniValue& first = entry.values[0];
    if (same_name(entry.name, "money")) player.money = static_cast<int>(number(first));
    if (same_name(entry.name, "ship_archetype")) player.ship = first.text;
    if (same_name(entry.name, "base")) player.base = first.text;
    if (same_name(entry.name, "rank")) player.rank = static_cast<int>(number(first));
    if (same_name(entry.name, "equip"))
        player.equipment.push_back({lower(first.text), entry.values.size() > 1 ? lower(entry.values[1].text) : ""});
    if (same_name(entry.name, "cargo") && entry.values.size() >= 2)
        player.cargo[lower(first.text)] += static_cast<int>(number(entry.values[1]));
}

}  // namespace

PlayerState parse_player(const Bytes& bytes) {
    PlayerState player;
    for (const IniSection& section : parse_ini(decode_save(bytes))) {
        if (same_name(section.name, "Story")) parse_story(section, player);
        if (!same_name(section.name, "Player")) continue;
        for (const IniEntry& entry : section.entries) parse_player_entry(entry, player);
    }
    return player;
}

std::string player_text(const PlayerState& player) {
    std::string text = "[Player]\nmoney = " + std::to_string(player.money) + "\nship_archetype = " + player.ship + "\n";
    if (!player.base.empty()) text += "base = " + player.base + "\n";
    if (player.rank) text += "rank = " + std::to_string(player.rank) + "\n";
    for (const Mounted& mounted : player.equipment)
        text += "equip = " + mounted.item + (mounted.hardpoint.empty() ? "" : ", " + mounted.hardpoint) + "\n";
    for (const auto& good : player.cargo) text += "cargo = " + good.first + ", " + std::to_string(good.second) + "\n";
    text += "[Story]\n";
    for (const std::string& name : player.done) text += "done = " + name + "\n";
    if (!player.mission.empty()) text += "mission = " + player.mission + "\n";
    if (!player.resume.empty()) text += "resume = " + player.resume + "\n";
    for (size_t i = 0; i < player.state.size(); ++i) {
        if (i % kStateLine == 0) text += "state = ";
        text += kDigits[player.state[i] >> 4];
        text += kDigits[player.state[i] & 15];
        if (i % kStateLine == kStateLine - 1 || i + 1 == player.state.size()) text += "\n";
    }
    return text;
}

PlayerState load_new_player(const Install& install) {
    const std::string path = resolve(install.root, "EXE/NewPlayer.FL");
    if (path.empty()) throw std::runtime_error("EXE/NewPlayer.FL is missing");
    return parse_player(read_file(path));
}

bool write_player(const std::string& path, const PlayerState& player) {
    std::ofstream file(path, std::ios::binary);
    file << player_text(player);
    file.close();
    return !file.fail();
}

}  // namespace fl
