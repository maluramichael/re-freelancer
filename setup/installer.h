// Installing and removing for one user, without a window (docs/installer.md). After re-nfsu setup/installer.h (own code
// of the same author). Paths are in the code page of the system, as the dialog and freelancer.ini have them; what
// goes to the engine is converted to UTF-8.
#pragma once
#include <string>

namespace fl::setup {

// Every place the setup touches.
struct Places {
    std::string install_dir;
    std::string start_menu_dir;  // our folder in the Start menu
    std::string desktop_dir;
    std::string apps_key;        // below HKEY_CURRENT_USER
    std::string uninstall_args;  // added to UninstallString (test run: the same test folder)
};

struct Choice {
    std::string game;  // folder of the player's installation, only read
    bool desktop = false;
};

// %LOCALAPPDATA%\Programs\re-freelancer, the user's Start menu and desktop, the Apps entry.
Places user_places();
// For test runs: program, Start menu and desktop below root, the entry below HKCU\Software\re-freelancer-test.
Places test_places(const std::string& root);

// Full path without a trailing backslash; "" stays "".
std::string full_path(const std::string& path);

// A CSIDL_* folder of the user, created if missing; "" if Windows has none.
std::string special_folder(int csidl);

std::string installed_launcher(const Places& places);
bool is_installed(const Places& places);

// Both return "" or what went wrong.
std::string install(const Places& places, const Choice& choice);
// Keeps the save game, and freelancer.ini if it holds more than what the setup wrote.
std::string uninstall(const Places& places);

// The setup that runs from the install folder can only delete itself after it has ended. Call last, after every
// message box.
void remove_own_copy(const Places& places);

}  // namespace fl::setup
