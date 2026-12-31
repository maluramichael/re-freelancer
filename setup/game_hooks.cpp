#include "game_hooks.h"

#include <windows.h>

#include <shlobj.h>

#include "config/settings.h"
#include "re/file.h"

namespace fl::setup {
namespace {

struct RegistryValue {
    HKEY root;
    const char* key;
    const char* name;
};

std::string read_text(const RegistryValue& value) {
    HKEY key = nullptr;
    if (RegOpenKeyExA(value.root, value.key, 0, KEY_READ, &key) != ERROR_SUCCESS) return "";
    char text[MAX_PATH + 1] = {};
    DWORD size = MAX_PATH, type = 0;
    const LONG result = RegQueryValueExA(key, value.name, nullptr, &type, reinterpret_cast<BYTE*>(text), &size);
    RegCloseKey(key);
    return result == ERROR_SUCCESS && type == REG_SZ ? std::string(text) : std::string();
}

}  // namespace

std::vector<std::string> likely_game_folders(const Places& places) {
    // The key is named in the game's programs, the value AppPath in its setup program; not checked against a registry
    // that the original setup wrote. A 32-bit program reads it from WOW6432Node by itself.
    const RegistryValue entries[] = {
        {HKEY_CURRENT_USER, places.apps_key.c_str(), kGameValue},
        {HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", "AppPath"}};
    std::vector<std::string> folders;
    for (const RegistryValue& entry : entries) {
        const std::string folder = read_text(entry);
        if (!folder.empty()) folders.push_back(re::from_ansi(full_path(folder)));
    }
    folders.push_back(re::from_ansi(special_folder(CSIDL_PROGRAM_FILES)) + "\\Microsoft Games\\Freelancer");
    return folders;
}

bool remember_game(const Places& places, const std::string& game) {
    const std::string path = re::from_ansi(places.install_dir + "\\" + kIniName);
    re::IniFile ini = load_ini(path);
    ini.set("game", "folder", re::from_ansi(game));
    return save_ini(path, ini);
}

void remove_untouched_ini(const std::string& path) {
    const re::IniFile ini = load_ini(re::from_ansi(path));
    re::IniFile ours = new_ini();
    ours.set("game", "folder", ini.get("game", "folder").value_or(""));
    if (ini.text() == ours.text()) DeleteFileA(path.c_str());
}

}  // namespace fl::setup
