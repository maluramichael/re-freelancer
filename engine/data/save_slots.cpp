#include "data/save_slots.h"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <exception>

#include "core/files.h"
#include "core/text.h"
#include "re/file.h"

namespace fl {
namespace {

constexpr size_t kMostFiles = 1000;
constexpr size_t kMostBytes = 16 * 1024 * 1024;
constexpr char kPrefix[] = "save-";

std::string name_of(const std::string& path) {
    return lower(path.substr(path.find_last_of("\\/") + 1));
}

// The number of "save-<number>.fl", 0 for any other name.
unsigned long number_of(const std::string& name) {
    if (name.rfind(kPrefix, 0) != 0) return 0;
    const std::string digits = name.substr(sizeof(kPrefix) - 1, name.size() - (sizeof(kPrefix) - 1) - 3);
    // at most nine digits, so that the next number still fits
    if (digits.size() > 9 || digits.find_first_not_of("0123456789") != std::string::npos) return 0;
    return std::strtoul(digits.c_str(), nullptr, 10);
}

// The `*.fl` of the folder, the autosave first and then the highest numbers: what the cap drops is the oldest.
std::vector<std::string> save_files(const std::string& folder) {
    std::vector<std::string> files;
    for (const std::string& path : files_in(folder))
        if (extension(path) == ".fl") files.push_back(path);
    const auto rank = [](const std::string& path) {
        const std::string name = name_of(path);
        return name == "autosave.fl" ? static_cast<unsigned long>(-1) : number_of(name);
    };
    std::stable_sort(files.begin(), files.end(),
                     [&](const std::string& a, const std::string& b) { return rank(a) > rank(b); });
    return files;
}

// Adds the file if there is something to continue from in it.
void add_slot(const std::string& path, std::vector<SaveSlot>& slots) {
    try {
        PlayerState player = parse_player(read_file(path, kMostBytes));
        if (!player.loadable()) return;
        slots.push_back({path, player.description, player.time, name_of(path) == "autosave.fl", std::move(player)});
    } catch (const std::exception&) {
        return;  // a broken or missing file is no save: the others are still listed
    }
}

}  // namespace

std::vector<SaveSlot> list_saves(const std::string& folder, const std::string& older) {
    std::vector<SaveSlot> slots;
    const std::vector<std::string> files = save_files(folder);
    const bool own =
        std::any_of(files.begin(), files.end(), [](const std::string& path) { return name_of(path) == "autosave.fl"; });
    if (!own && !older.empty()) add_slot(older, slots);
    for (const std::string& path : files) {
        if (slots.size() >= kMostFiles) break;
        add_slot(path, slots);
    }
    // of two saves of one second the higher number stays first
    std::stable_sort(slots.begin(), slots.end(), [](const SaveSlot& a, const SaveSlot& b) { return a.time > b.time; });
    return slots;
}

std::string write_save(const std::string& folder, const PlayerState& player, const std::string& description) {
    if (!make_folder(folder)) return "";
    unsigned long highest = 0;
    for (const std::string& path : save_files(folder)) highest = std::max(highest, number_of(name_of(path)));
    const std::string path = folder + "/" + kPrefix + std::to_string(highest + 1) + ".fl";
    PlayerState saved = player;
    saved.description = description;
    saved.time = static_cast<long long>(std::time(nullptr));
    return write_player(path, saved) ? path : "";
}

bool delete_save(const std::string& file) {
    return re::file_exists(file) && re::remove_file(file);  // false: nothing was there
}

}  // namespace fl
