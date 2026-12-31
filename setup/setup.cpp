// re-freelancer-setup.exe: installs re-freelancer for players without a build environment (docs/installer.md). Holds
// our own programs and documents, never a file of the game.
//   re-freelancer-setup.exe                       window: choose the game folder, "Install", "Uninstall"
//   re-freelancer-setup.exe /S [/game <folder>] [/desktop] [/force]     install silently
//   re-freelancer-setup.exe /S /uninstall                              uninstall silently
// Exit codes (playbook section 12): 0 ok, 1 error, 3 no game data. 2 (unknown version) does not happen, no version is
// checked; /force is accepted and has no effect.
// For tests: /testroot <folder> (nothing in the user's Start menu, desktop or Apps), and for the window -background,
// -shot <bmp>, -quit. The log is always %TEMP%\re-freelancer-setup.log.
// After re-nfsu setup/setup.cpp (own code of the same author).
#include <windows.h>

#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

#include <cstdio>
#include <memory>
#include <string>

#include "freelancer_version.h"
#include "game_check.h"
#include "game_hooks.h"
#include "installer.h"
#include "re/background.h"
#include "re/file.h"
#include "resource.h"
#include "window_picture.h"

namespace fl::setup {
namespace {

constexpr char kTitle[] = "re-freelancer Setup";
constexpr UINT_PTR kTestTimer = 1;

struct Args {
    bool quiet = false, uninstall = false, desktop = false, background = false, quit = false;
    std::string game, test_root, shot;
};

// Owned by run(); the dialog gets it as its parameter.
struct Setup {
    Args args;
    Places places;
    bool uninstalled = false;
};

bool unattended(const Setup& setup) {
    return setup.args.background || re::background_mode("FREELANCER_BACKGROUND");
}

void note(const std::string& line) {
    char temp[MAX_PATH] = {};
    if (!GetTempPathA(MAX_PATH, temp)) return;
    const std::string path = std::string(temp) + "re-freelancer-setup.log";
    const std::unique_ptr<FILE, int (*)(FILE*)> file(std::fopen(path.c_str(), "a"), &std::fclose);
    if (!file) return;
    SYSTEMTIME t{};
    GetLocalTime(&t);
    std::fprintf(file.get(), "%04u-%02u-%02u %02u:%02u:%02u %s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute,
                 t.wSecond, line.c_str());
}

// A message box, never in an unattended run; always written to the log.
int tell(const Setup& setup, HWND owner, const std::string& text, UINT flags) {
    note(text);
    if (unattended(setup)) return IDNO;
    return MessageBoxA(owner, text.c_str(), kTitle, flags);
}

std::string do_install(const Setup& setup, const Choice& choice) {
    note("Installing to " + setup.places.install_dir + ", game in " + choice.game);
    const std::string error = install(setup.places, choice);
    note(error.empty() ? "Installed" : "Error: " + error);
    return error;
}

std::string do_uninstall(Setup& setup) {
    note("Uninstalling from " + setup.places.install_dir);
    const std::string error = uninstall(setup.places);
    if (error.empty()) setup.uninstalled = true;
    note(error.empty() ? "Uninstalled" : "Error: " + error);
    return error;
}

std::string folder_problem(const std::string& ansi) {
    return game_folder_problem(re::from_ansi(ansi));
}

std::string found_game(const Places& places) {
    std::string ansi;
    re::to_ansi(first_usable(likely_game_folders(places)), &ansi);
    return ansi;
}

std::string dialog_game(HWND dialog) {
    char text[MAX_PATH] = {};
    GetDlgItemTextA(dialog, IDC_GAME, text, MAX_PATH);
    std::string folder = text;
    folder.erase(0, folder.find_first_not_of(" \""));
    folder.erase(folder.find_last_not_of(" \"") + 1);
    return full_path(folder);
}

void refresh(const Setup& setup, HWND dialog) {
    const std::string problem = folder_problem(dialog_game(dialog));
    SetDlgItemTextA(dialog, IDC_STATUS, problem.empty() ? "Game found. Ready to install." : problem.c_str());
    EnableWindow(GetDlgItem(dialog, IDOK), problem.empty());
    EnableWindow(GetDlgItem(dialog, IDC_UNINSTALL), is_installed(setup.places));
}

void browse(HWND dialog) {
    BROWSEINFOA info{};
    info.hwndOwner = dialog;
    info.lpszTitle = "Choose the folder Freelancer is installed in (it contains EXE and DATA).";
    info.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
    const PIDLIST_ABSOLUTE chosen = SHBrowseForFolderA(&info);
    if (!chosen) return;
    char path[MAX_PATH] = {};
    if (SHGetPathFromIDListA(chosen, path)) SetDlgItemTextA(dialog, IDC_GAME, path);
    CoTaskMemFree(chosen);
}

void on_install(const Setup& setup, HWND dialog) {
    const Choice choice{dialog_game(dialog), IsDlgButtonChecked(dialog, IDC_DESKTOP) == BST_CHECKED};
    if (!folder_problem(choice.game).empty()) return;
    const std::string error = do_install(setup, choice);
    if (!error.empty()) {
        tell(setup, dialog, error, MB_OK | MB_ICONERROR);
        return;
    }
    refresh(setup, dialog);
    const std::string done = "re-freelancer " FREELANCER_VERSION
                             " is installed. Start it from the Start menu (re-freelancer).\n\nOpen the launcher now?";
    if (tell(setup, dialog, done, MB_YESNO | MB_ICONINFORMATION) != IDYES) return;
    ShellExecuteA(dialog, nullptr, installed_launcher(setup.places).c_str(), nullptr, setup.places.install_dir.c_str(),
                  SW_SHOWNORMAL);
    DestroyWindow(dialog);
}

void on_uninstall(Setup& setup, HWND dialog) {
    const std::string question = "Remove re-freelancer? Your save game and settings in " + setup.places.install_dir +
                                 " are kept.\n\nYour installation of Freelancer is not touched.";
    if (tell(setup, dialog, question, MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    const std::string error = do_uninstall(setup);
    if (!error.empty()) {
        tell(setup, dialog, error, MB_OK | MB_ICONERROR);
        return;
    }
    tell(setup, dialog, "re-freelancer has been removed.", MB_OK | MB_ICONINFORMATION);
    if (dialog) DestroyWindow(dialog);
}

Setup* setup_of(HWND dialog) {
    return reinterpret_cast<Setup*>(GetWindowLongPtrA(dialog, DWLP_USER));
}

void CALLBACK test_timer(HWND dialog, UINT, UINT_PTR id, DWORD) {
    KillTimer(dialog, id);
    const Args& args = setup_of(dialog)->args;
    if (!args.shot.empty()) write_window_picture(dialog, re::from_ansi(args.shot));
    if (args.quit) DestroyWindow(dialog);
}

void fill(const Setup& setup, HWND dialog) {
    SetWindowTextA(dialog, (std::string(kTitle) + " " FREELANCER_VERSION).c_str());
    SendMessageA(dialog, WM_SETICON, ICON_BIG,
                 reinterpret_cast<LPARAM>(LoadIconA(GetModuleHandleA(nullptr), MAKEINTRESOURCEA(1))));
    std::string game = setup.args.game;
    if (game.empty()) game = found_game(setup.places);
    SetDlgItemTextA(dialog, IDC_GAME, game.c_str());
    SetDlgItemTextA(dialog, IDC_TARGET,
                    ("Installs for you only, without administrator rights, to " + setup.places.install_dir).c_str());
    CheckDlgButton(dialog, IDC_DESKTOP, BST_CHECKED);
    refresh(setup, dialog);
}

void on_command(Setup& setup, HWND dialog, WPARAM wparam) {
    const int id = LOWORD(wparam);
    if (id == IDC_GAME && HIWORD(wparam) == EN_CHANGE) refresh(setup, dialog);
    if (id == IDC_BROWSE) browse(dialog);
    if (id == IDOK) on_install(setup, dialog);
    if (id == IDC_UNINSTALL) on_uninstall(setup, dialog);
    if (id == IDCANCEL) DestroyWindow(dialog);
}

INT_PTR CALLBACK dialog_procedure(HWND dialog, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrA(dialog, DWLP_USER, static_cast<LONG>(lparam));
        const Setup& setup = *setup_of(dialog);
        fill(setup, dialog);
        return unattended(setup) ? FALSE : TRUE;
    }
    Setup* const setup = setup_of(dialog);
    if (message != WM_COMMAND || !setup) return FALSE;
    on_command(*setup, dialog, wparam);
    return TRUE;
}

int run_dialog(Setup& setup) {
    const HWND dialog = CreateDialogParamA(GetModuleHandleA(nullptr), MAKEINTRESOURCEA(IDD_SETUP), nullptr,
                                           dialog_procedure, reinterpret_cast<LPARAM>(&setup));
    if (!dialog) return 1;
    if (unattended(setup))  // visible for PrintWindow, but outside every screen and without the focus
        SetWindowPos(dialog, HWND_BOTTOM, re::kBackgroundPos, re::kBackgroundPos, 0, 0,
                     SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        ShowWindow(dialog, SW_SHOWNORMAL);
    UpdateWindow(dialog);
    if (setup.args.quit || !setup.args.shot.empty()) SetTimer(dialog, kTestTimer, 500, test_timer);
    MSG message;
    while (IsWindow(dialog) && GetMessageA(&message, nullptr, 0, 0) > 0) {
        if (IsDialogMessageA(dialog, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}

void read_switch(Args& args, const char* name) {
    if (lstrcmpiA(name, "/S") == 0) args.quiet = true;
    if (lstrcmpiA(name, "/uninstall") == 0) args.uninstall = true;
    if (lstrcmpiA(name, "/desktop") == 0) args.desktop = true;
    if (lstrcmpiA(name, "-background") == 0) args.background = true;
    if (lstrcmpiA(name, "-quit") == 0) args.quit = true;
}

void read_value(Args& args, const char* name, const char* value) {
    if (lstrcmpiA(name, "/game") == 0) args.game = full_path(value);
    if (lstrcmpiA(name, "/testroot") == 0) args.test_root = value;
    if (lstrcmpiA(name, "-shot") == 0) args.shot = value;
}

Args parse_args() {
    Args args;
    for (int i = 1; i < __argc; ++i) {
        read_switch(args, __argv[i]);
        if (i + 1 < __argc) read_value(args, __argv[i], __argv[i + 1]);
    }
    return args;
}

int run_quiet(Setup& setup) {
    if (setup.args.uninstall) return do_uninstall(setup).empty() ? 0 : 1;
    std::string game = setup.args.game;
    if (game.empty()) game = found_game(setup.places);
    const std::string problem = folder_problem(game);
    if (!problem.empty()) {
        note("Checked \"" + game + "\": " + problem);
        return 3;
    }
    return do_install(setup, {game, setup.args.desktop}).empty() ? 0 : 1;
}

int run() {
    Setup setup;
    setup.args = parse_args();
    setup.places = setup.args.test_root.empty() ? user_places() : test_places(setup.args.test_root);
    note("re-freelancer-setup " FREELANCER_VERSION " started");
    int code = 0;
    if (setup.args.quiet)
        code = run_quiet(setup);
    else if (setup.args.uninstall)
        on_uninstall(setup, nullptr);  // the "Uninstall" button of the Windows settings
    else
        code = run_dialog(setup);
    note("Done, exit code " + std::to_string(code));
    if (setup.uninstalled) remove_own_copy(setup.places);  // only here, after every message box
    return code;
}

}  // namespace
}  // namespace fl::setup

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    InitCommonControls();  // the manifest asks for version 6; without this XP shows no dialog
    CoInitialize(nullptr);
    const int code = fl::setup::run();
    CoUninitialize();
    return code;
}
