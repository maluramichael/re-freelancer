#include "installer.h"

#include <windows.h>

#include <objbase.h>
#include <shlobj.h>

#include <cstring>

#include "config/settings.h"
#include "resource.h"

namespace fl::setup {
namespace {

struct Payload {
    int id;
    const char* name;
    bool program;  // must be gone after uninstalling, otherwise it failed
};

constexpr Payload kPayload[] = {{IDR_ENGINE, "freelancer.exe", true},
                                {IDR_LAUNCHER, "re-freelancer-launcher.exe", true},
                                {IDR_LICENSE, "LICENSE.txt", false},
                                {IDR_NOTICE, "NOTICE.txt", false},
                                {IDR_THIRD_PARTY, "THIRD_PARTY.txt", false}};
constexpr char kSetupName[] = "re-freelancer-setup.exe";
constexpr char kLinkName[] = "re-freelancer.lnk";  // points to the launcher
constexpr char kIniName[] = "freelancer.ini";
constexpr char kUninstallKey[] = "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\re-freelancer";
constexpr char kTestKey[] = "Software\\re-freelancer-test";
constexpr char kGameValue[] = "GameDir";

std::string special_folder(int csidl) {
    char path[MAX_PATH] = {};
    if (FAILED(SHGetFolderPathA(nullptr, csidl | CSIDL_FLAG_CREATE, nullptr, SHGFP_TYPE_CURRENT, path))) return "";
    return path;
}

std::string self_path() {
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    return path;
}

bool exists(const std::string& path) {
    return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool make_directory(const std::string& dir) {
    return SHCreateDirectoryExA(nullptr, dir.c_str(), nullptr) == ERROR_SUCCESS || exists(dir);
}

std::string setup_copy(const Places& places) {
    return places.install_dir + "\\" + kSetupName;
}

bool running_from_copy(const Places& places) {
    return lstrcmpiA(self_path().c_str(), setup_copy(places).c_str()) == 0;
}

bool write_payload(int id, const std::string& path) {
    const HRSRC found = FindResourceA(nullptr, MAKEINTRESOURCEA(id), MAKEINTRESOURCEA(10));  // RT_RCDATA
    const HGLOBAL loaded = found ? LoadResource(nullptr, found) : nullptr;
    const void* data = loaded ? LockResource(loaded) : nullptr;
    if (!data) return false;
    const DWORD size = SizeofResource(nullptr, found);
    const HANDLE file =
        CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(file, data, size, &written, nullptr) && written == size;
    CloseHandle(file);
    return ok;
}

std::string write_files(const Places& places) {
    const std::string& dir = places.install_dir;
    if (!make_directory(dir)) return "Could not create the folder " + dir + ".";
    for (const Payload& file : kPayload)
        if (!write_payload(file.id, dir + "\\" + file.name))
            return "Could not write to " + dir + ". Is the game or the launcher still running?";
    // A copy of the setup for uninstalling. A setup that already runs from there stays.
    if (!running_from_copy(places) && !CopyFileA(self_path().c_str(), setup_copy(places).c_str(), FALSE))
        return "Could not write " + setup_copy(places) + ".";
    return "";
}

// The only thing the program needs to know from the setup. Other settings in the file stay.
bool remember_game(const Places& places, const std::string& game) {
    const std::string path = places.install_dir + "\\" + kIniName;
    IniFile ini = load_ini(path);
    ini.write("game", "folder", game);
    return save_ini(path, ini);
}

bool make_link(const std::string& link, const std::string& target) {
    IShellLinkA* shortcut = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkA,
                                reinterpret_cast<void**>(&shortcut))))
        return false;
    shortcut->SetPath(target.c_str());
    shortcut->SetWorkingDirectory(target.substr(0, target.find_last_of('\\')).c_str());
    shortcut->SetIconLocation(target.c_str(), 0);  // our own icon
    shortcut->SetDescription("re-freelancer");
    IPersistFile* file = nullptr;
    wchar_t wide[MAX_PATH] = {};
    MultiByteToWideChar(CP_ACP, 0, link.c_str(), -1, wide, MAX_PATH - 1);
    const bool ok = SUCCEEDED(shortcut->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&file))) &&
                    SUCCEEDED(file->Save(wide, TRUE));
    if (file) file->Release();
    shortcut->Release();
    return ok;
}

bool link_in(const std::string& dir, const std::string& target) {
    return make_directory(dir) && make_link(dir + "\\" + kLinkName, target);
}

void set_text(HKEY key, const char* name, const std::string& value) {
    RegSetValueExA(key, name, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()),
                   static_cast<DWORD>(value.size()) + 1);
}

void set_number(HKEY key, const char* name, DWORD value) {
    RegSetValueExA(key, name, 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof(value));
}

bool write_apps_entry(const Places& places, const std::string& game) {
    HKEY key = nullptr;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, places.apps_key.c_str(), 0, nullptr, 0, KEY_WRITE, nullptr, &key, nullptr) !=
        ERROR_SUCCESS)
        return false;
    const std::string setup = "\"" + setup_copy(places) + "\"";
    set_text(key, "DisplayName", "re-freelancer");
    set_text(key, "DisplayVersion", FREELANCER_VERSION);
    set_text(key, "Publisher", "re-freelancer");
    set_text(key, "DisplayIcon", installed_launcher(places));
    set_text(key, "InstallLocation", places.install_dir);
    set_text(key, "UninstallString", setup + " /uninstall" + places.uninstall_args);
    set_text(key, "QuietUninstallString", setup + " /S /uninstall" + places.uninstall_args);
    set_text(key, kGameValue, game);
    set_number(key, "NoModify", 1);
    set_number(key, "NoRepair", 1);
    RegCloseKey(key);
    return true;
}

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

// freelancer.ini is the player's as soon as it holds anything besides what remember_game writes.
void remove_untouched_ini(const std::string& path) {
    const IniFile ini = load_ini(path);
    IniFile ours;
    ours.write("game", "folder", ini.read("game", "folder"));
    if (ini.text() == ours.text()) DeleteFileA(path.c_str());
}

}  // namespace

Places user_places() {
    Places places;
    places.install_dir = special_folder(CSIDL_LOCAL_APPDATA) + "\\Programs\\re-freelancer";
    places.start_menu_dir = special_folder(CSIDL_PROGRAMS) + "\\re-freelancer";
    places.desktop_dir = special_folder(CSIDL_DESKTOPDIRECTORY);
    places.apps_key = kUninstallKey;
    return places;
}

Places test_places(const std::string& root) {
    const std::string at = full_path(root);
    Places places;
    places.install_dir = at + "\\app";
    places.start_menu_dir = at + "\\startmenu\\re-freelancer";
    places.desktop_dir = at + "\\desktop";
    places.apps_key = std::string(kTestKey) + "\\Uninstall";
    places.uninstall_args = " /testroot \"" + at + "\"";
    return places;
}

std::string full_path(const std::string& path) {
    char full[MAX_PATH] = {};
    if (path.empty() || !GetFullPathNameA(path.c_str(), MAX_PATH, full, nullptr)) return path;
    std::string out = full;
    if (out.size() > 3 && out.back() == '\\') out.pop_back();
    return out;
}

std::vector<std::string> likely_game_folders(const Places& places) {
    // The key is named in the game's programs, the value AppPath in its setup program; not checked against a registry
    // that the original setup wrote. A 32-bit program reads it from WOW6432Node by itself.
    const RegistryValue entries[] = {
        {HKEY_CURRENT_USER, places.apps_key.c_str(), kGameValue},
        {HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Microsoft Games\\Freelancer\\1.0", "AppPath"}};
    std::vector<std::string> folders;
    for (const RegistryValue& entry : entries) {
        const std::string folder = read_text(entry);
        if (!folder.empty()) folders.push_back(full_path(folder));
    }
    folders.push_back(special_folder(CSIDL_PROGRAM_FILES) + "\\Microsoft Games\\Freelancer");
    return folders;
}

std::string installed_launcher(const Places& places) {
    return places.install_dir + "\\" + kPayload[1].name;
}

bool is_installed(const Places& places) {
    return exists(installed_launcher(places));
}

std::string install(const Places& places, const Choice& choice) {
    std::string problem = write_files(places);
    if (!problem.empty()) return problem;
    if (!remember_game(places, choice.game)) return "Could not write freelancer.ini to " + places.install_dir + ".";
    const std::string launcher = installed_launcher(places);
    if (!link_in(places.start_menu_dir, launcher)) return "Could not create the Start menu shortcut.";
    if (choice.desktop && !link_in(places.desktop_dir, launcher)) return "Could not create the desktop shortcut.";
    if (!write_apps_entry(places, choice.game)) return "Could not write the Apps entry.";
    return "";
}

std::string uninstall(const Places& places) {
    const std::string& dir = places.install_dir;
    for (const Payload& file : kPayload) {
        const std::string path = dir + "\\" + file.name;
        if (exists(path) && !DeleteFileA(path.c_str()) && file.program)
            return "Could not remove " + path + ". Is the game or the launcher still running?";
    }
    remove_untouched_ini(dir + "\\" + kIniName);
    DeleteFileA((places.start_menu_dir + "\\" + kLinkName).c_str());
    RemoveDirectoryA(places.start_menu_dir.c_str());
    DeleteFileA((places.desktop_dir + "\\" + kLinkName).c_str());
    RegDeleteKeyA(HKEY_CURRENT_USER, places.apps_key.c_str());
    if (!places.uninstall_args.empty()) RegDeleteKeyA(HKEY_CURRENT_USER, kTestKey);  // only if empty
    if (!running_from_copy(places)) {
        DeleteFileA(setup_copy(places).c_str());
        RemoveDirectoryA(dir.c_str());  // fails and keeps the folder while the player's files are in it
    }
    return "";
}

void remove_own_copy(const Places& places) {
    if (!running_from_copy(places)) return;
    // A running program cannot delete itself: cmd waits a moment, then removes the copy and the empty folder.
    std::string command = "cmd.exe /c ping -n 3 127.0.0.1 >nul & del /f /q \"" + setup_copy(places) + "\" & rd \"" +
                          places.install_dir + "\"";
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    char system[MAX_PATH] = {};  // a working folder outside, or cmd would hold ours
    GetSystemDirectoryA(system, MAX_PATH);
    if (!CreateProcessA(nullptr, &command[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, system, &startup,
                        &process))
        return;
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
}

}  // namespace fl::setup
