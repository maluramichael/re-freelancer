#include "data/save.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>

#include "assets/ini.h"
#include "core/math.h"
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

// `tstamp` is a Windows FILETIME: 100 ns steps since 1601, the high half first (server.dll 0x06d4ccd0). The original
// takes its local time, we write UTC.
constexpr std::uint64_t kTicksPerSecond = 10000000;
constexpr std::uint64_t kSecondsTo1970 = 11644473600;

long long parse_time(const std::string& high, const std::string& low) {
    const std::uint64_t ticks = static_cast<std::uint64_t>(std::strtoul(high.c_str(), nullptr, 10)) << 32 |
                                (std::strtoul(low.c_str(), nullptr, 10) & 0xFFFFFFFFu);
    const std::uint64_t seconds = ticks / kTicksPerSecond;
    return seconds > kSecondsTo1970 ? static_cast<long long>(seconds - kSecondsTo1970) : 0;
}

std::string time_text(long long time) {
    const std::uint64_t ticks = (static_cast<std::uint64_t>(time) + kSecondsTo1970) * kTicksPerSecond;
    return std::to_string(ticks >> 32) + "," + std::to_string(ticks & 0xFFFFFFFFu);
}

// `description` is every UTF-16 unit as four hex digits (common.dll 0x06303260 WideToHex, 0x063032b0 HexToWide).
std::string parse_wide_hex(const std::string& text) {
    std::u16string units;
    for (size_t i = 0; i + 4 <= text.size(); i += 4) {
        const std::string digits = text.substr(i, 4);
        if (digits.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) break;
        const auto unit = static_cast<char16_t>(std::strtoul(digits.c_str(), nullptr, 16));
        if (!unit) break;
        units += unit;
    }
    return to_utf8(units);
}

std::string wide_hex(const std::string& utf8) {
    std::string text;
    for (const char16_t unit : to_utf16(utf8))
        for (int shift = 12; shift >= 0; shift -= 4) text += kDigits[unit >> shift & 15];
    return text;
}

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
        if (same_name(entry.name, "worth_due")) player.worth_due = to_int(number(entry.values[0]));
        if (same_name(entry.name, "done")) player.done.push_back(first);
        if (same_name(entry.name, "state")) parse_hex(first, player.state);
        if (same_name(entry.name, "job")) parse_hex(first, player.job);
    }
}

void parse_player_entry(const IniEntry& entry, PlayerState& player) {
    if (entry.values.empty()) return;
    const IniValue& first = entry.values[0];
    if (same_name(entry.name, "money")) player.money = to_int(number(first));
    if (same_name(entry.name, "ship_archetype")) player.ship = first.text;
    // the original's name; a save without it has a whole ship
    if (same_name(entry.name, "base_hull_status"))
        player.hull = number(first) > 0 ? std::min(number(first), 1.0f) : 1.0f;
    if (same_name(entry.name, "base")) player.base = first.text;
    if (same_name(entry.name, "rank")) player.rank = to_int(number(first));
    if (same_name(entry.name, "description")) player.description = parse_wide_hex(first.text);
    // not through number(): a float loses the low digits
    if (same_name(entry.name, "tstamp") && entry.values.size() >= 2)
        player.time = parse_time(first.text, entry.values[1].text);
    // house = standing, group: as the original writes it
    if (same_name(entry.name, "house") && entry.values.size() >= 2)
        player.reputation[lower(entry.values[1].text)] = number(first);
    if (same_name(entry.name, "equip"))
        player.equipment.push_back({lower(first.text), entry.values.size() > 1 ? lower(entry.values[1].text) : ""});
    if (same_name(entry.name, "cargo") && entry.values.size() >= 2) {
        int& held = player.cargo[lower(first.text)];
        held = to_int(static_cast<double>(held) + number(entry.values[1]));
    }
}

std::string hex_lines(const char* key, const Bytes& bytes) {
    std::string text;
    for (size_t i = 0; i < bytes.size(); ++i) {
        if (i % kStateLine == 0) text += std::string(key) + " = ";
        text += kDigits[bytes[i] >> 4];
        text += kDigits[bytes[i] & 15];
        if (i % kStateLine == kStateLine - 1 || i + 1 == bytes.size()) text += "\n";
    }
    return text;
}

std::string standing_text(float standing) {
    char text[32];
    std::snprintf(text, sizeof(text), "%.6f", static_cast<double>(standing));
    return text;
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
    if (player.hull < 1) text += "base_hull_status = " + standing_text(player.hull) + "\n";
    if (player.rank) text += "rank = " + std::to_string(player.rank) + "\n";
    if (!player.description.empty()) text += "description = " + wide_hex(player.description) + "\n";
    if (player.time > 0) text += "tstamp = " + time_text(player.time) + "\n";
    for (const auto& house : player.reputation)
        text += "house = " + standing_text(house.second) + ", " + house.first + "\n";
    for (const Mounted& mounted : player.equipment)
        text += "equip = " + mounted.item + (mounted.hardpoint.empty() ? "" : ", " + mounted.hardpoint) + "\n";
    for (const auto& good : player.cargo) text += "cargo = " + good.first + ", " + std::to_string(good.second) + "\n";
    text += "[Story]\n";
    for (const std::string& name : player.done) text += "done = " + name + "\n";
    if (!player.mission.empty()) text += "mission = " + player.mission + "\n";
    if (!player.resume.empty()) text += "resume = " + player.resume + "\n";
    if (player.worth_due) text += "worth_due = " + std::to_string(player.worth_due) + "\n";
    return text + hex_lines("state", player.state) + hex_lines("job", player.job);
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
