// re-freelancer-launcher [-set <section.key or -switch>=<value>]... [-save] [-shot <file.bmp>] [-background]
//                        [-play] [-quit]
// A window with every setting and switch as a control. Play saves freelancer.ini next to the program and starts it.
// -set, -save, -play and -quit drive it without a mouse, -shot writes a picture of the window.
#include <windows.h>

#include <shellapi.h>

#include <algorithm>
#include <string>
#include <vector>

#include "config/launcher_model.h"
#include "config/settings.h"
#include "window_picture.h"

namespace {

constexpr int kRow = 26, kWidth = 460, kLabel = 180, kMargin = 14, kColumn = 700;  // a column ends at this height
constexpr int kPlay = 1000, kSave = 1001, kQuit = 1002;

struct Launcher {
    std::string folder;
    fl::IniFile ini;
    std::vector<HWND> controls;  // one per field
    HWND window = nullptr;
    int offset = 0;   // left edge of the column being built
    int columns = 1;  // so many kWidth wide
    bool background = false;
};

Launcher g_launcher;

std::string text_of(HWND control) {
    std::string text(static_cast<size_t>(GetWindowTextLengthA(control)) + 1, '\0');
    text.resize(static_cast<size_t>(GetWindowTextA(control, &text[0], static_cast<int>(text.size()))));
    return text;
}

std::string value_of(size_t field) {
    const fl::LauncherField& f = fl::launcher_fields()[field];
    const HWND control = g_launcher.controls[field];
    if (f.kind == fl::FieldKind::Check) return SendMessageA(control, BM_GETCHECK, 0, 0) == BST_CHECKED ? "1" : "0";
    return text_of(control);
}

void set_value(size_t field, const std::string& value) {
    const fl::LauncherField& f = fl::launcher_fields()[field];
    const HWND control = g_launcher.controls[field];
    if (f.kind == fl::FieldKind::Check)
        SendMessageA(control, BM_SETCHECK, value == "1" ? BST_CHECKED : BST_UNCHECKED, 0);
    else if (f.kind == fl::FieldKind::Choice)
        SendMessageA(control, CB_SELECTSTRING, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(value.c_str()));
    else
        SetWindowTextA(control, value.c_str());
}

// An unattended run gets no message box, only the exit code.
void complain(const char* what) {
    if (!g_launcher.background) MessageBoxA(g_launcher.window, what, "re-freelancer", MB_OK | MB_ICONERROR);
}

void save() {
    const std::vector<fl::LauncherField>& fields = fl::launcher_fields();
    for (size_t i = 0; i < fields.size(); ++i)
        if (fields[i].section) g_launcher.ini.write(fields[i].section, fields[i].key, value_of(i));
    if (!fl::save_ini(g_launcher.folder + "/freelancer.ini", g_launcher.ini))
        complain("cannot write freelancer.ini");
}

bool play() {
    save();
    std::vector<std::string> values;
    for (size_t i = 0; i < g_launcher.controls.size(); ++i) values.push_back(value_of(i));
    std::string command = fl::quote_argument(g_launcher.folder + "\\freelancer.exe") + fl::engine_arguments(values);
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    // Unattended, what the game prints goes where the launcher's own output goes: a script reads it there.
    if (g_launcher.background) {
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        startup.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
        startup.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    }
    // CREATE_NO_WINDOW: the game is a console program, without it a console window flashes up beside it.
    if (!CreateProcessA(nullptr, &command[0], nullptr, nullptr, g_launcher.background ? TRUE : FALSE, CREATE_NO_WINDOW,
                        nullptr, nullptr, &startup, &process)) {
        complain("freelancer.exe does not start");
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    PostQuitMessage(0);
    return true;
}

HWND control(const char* class_name, const char* text, DWORD style, int x, int y, int w, int h, int id = 0) {
    const HWND handle =
        CreateWindowExA(0, class_name, text, WS_CHILD | WS_VISIBLE | style, x + g_launcher.offset, y, w, h,
                        g_launcher.window,
                        reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), GetModuleHandleA(nullptr), nullptr);
    SendMessageA(handle, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), TRUE);
    return handle;
}

HWND field_control(const fl::LauncherField& field, int y) {
    const int x = kMargin + kLabel, w = kWidth - kLabel - 2 * kMargin;
    if (field.kind == fl::FieldKind::Check) return control("BUTTON", "", BS_AUTOCHECKBOX | WS_TABSTOP, x, y, 20, 20);
    if (field.kind != fl::FieldKind::Choice)
        return control("EDIT", "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, x, y, w, 20);
    const HWND box = control("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP, x, y, w, 200);
    const std::string choices = field.choices;
    for (size_t at = 0; at < choices.size();) {
        size_t end = choices.find('|', at);
        if (end == std::string::npos) end = choices.size();
        const std::string choice = choices.substr(at, end - at);
        SendMessageA(box, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(choice.c_str()));
        at = end + 1;
    }
    return box;
}

// Returns the height the controls need.
int build() {
    const std::vector<fl::LauncherField>& fields = fl::launcher_fields();
    int y = kMargin;
    std::string group;
    int tallest = 0;
    for (const fl::LauncherField& field : fields) {
        if (y + kRow > kColumn) {  // the next column; its first row says the group again
            tallest = std::max(tallest, y);
            ++g_launcher.columns;
            g_launcher.offset += kWidth;
            y = kMargin;
            group.clear();
        }
        if (group != field.group) {
            group = field.group;
            control("STATIC", field.group, SS_ETCHEDHORZ, kMargin, y + 18, kWidth - 2 * kMargin, 2);
            control("STATIC", field.group, 0, kMargin, y, 120, 18);
            y += kRow;
        }
        control("STATIC", field.label, 0, kMargin + 8, y + 3, kLabel - 8, 18);
        g_launcher.controls.push_back(field_control(field, y));
        y += kRow;
    }
    y = std::max(tallest, y) + 8;
    control("BUTTON", "Play", BS_DEFPUSHBUTTON | WS_TABSTOP, kWidth - kMargin - 300, y, 96, 28, kPlay);
    control("BUTTON", "Save", WS_TABSTOP, kWidth - kMargin - 198, y, 96, 28, kSave);
    control("BUTTON", "Quit", WS_TABSTOP, kWidth - kMargin - 96, y, 96, 28, kQuit);
    for (size_t i = 0; i < fields.size(); ++i) {
        const fl::LauncherField& f = fields[i];
        const std::string stored = f.section ? g_launcher.ini.read(f.section, f.key) : "";
        set_value(i, stored.empty() ? f.fallback : stored);
    }
    return y + 28 + kMargin;
}

LRESULT CALLBACK procedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
    if (message == WM_COMMAND && HIWORD(wparam) == BN_CLICKED) {
        if (LOWORD(wparam) == kPlay) play();
        if (LOWORD(wparam) == kSave) save();
        if (LOWORD(wparam) == kQuit || LOWORD(wparam) == IDCANCEL) PostQuitMessage(0);
        return 0;
    }
    if (message == WM_DESTROY) PostQuitMessage(0);
    return DefWindowProcA(handle, message, wparam, lparam);
}

struct Command {
    bool background = false;
    bool save = false;
    bool play = false;
    bool quit = false;
    std::string shot;
    std::vector<std::string> sets;  // section.key=value
};

Command read_command() {
    Command command;
    for (int i = 1; i < __argc; ++i) {
        const std::string name = __argv[i];
        if (name == "-background") command.background = true;
        if (name == "-save") command.save = true;
        if (name == "-play") command.play = true;
        if (name == "-quit") command.quit = true;
        if (i + 1 < __argc && name == "-shot") command.shot = __argv[i + 1];
        if (i + 1 < __argc && name == "-set") command.sets.emplace_back(__argv[i + 1]);
    }
    return command;
}

// A setting is named as in the ini (section.key), a switch of the run as the program knows it (-autopilot).
void apply(const std::string& assignment) {
    const size_t equals = assignment.find('=');
    const std::vector<fl::LauncherField>& fields = fl::launcher_fields();
    for (size_t i = 0; equals != std::string::npos && i < fields.size(); ++i) {
        const fl::LauncherField& field = fields[i];
        const std::string name = field.section ? std::string(field.section) + "." + field.key : field.flag;
        if (assignment.substr(0, equals) == name) set_value(i, assignment.substr(equals + 1));
    }
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    const Command command = read_command();
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    g_launcher.folder = path;
    g_launcher.folder.erase(g_launcher.folder.find_last_of('\\'));
    g_launcher.ini = fl::load_ini(g_launcher.folder + "/freelancer.ini");

    WNDCLASSA window_class{};
    window_class.lpfnWndProc = procedure;
    window_class.hInstance = instance;
    window_class.hIcon = LoadIconA(instance, MAKEINTRESOURCEA(1));  // launcher.rc
    window_class.hCursor = LoadCursorA(nullptr, MAKEINTRESOURCEA(32512));
    window_class.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    window_class.lpszClassName = "re-freelancer-launcher";
    RegisterClassA(&window_class);
    constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    g_launcher.window = CreateWindowExA(WS_EX_CONTROLPARENT, window_class.lpszClassName, "re-freelancer launcher",
                                        kStyle, CW_USEDEFAULT, CW_USEDEFAULT, kWidth, 100, nullptr, nullptr, instance,
                                        nullptr);
    const int height = build();
    RECT area{0, 0, kWidth * g_launcher.columns, height};
    AdjustWindowRect(&area, kStyle, FALSE);
    SetWindowPos(g_launcher.window, nullptr, 0, 0, area.right - area.left, area.bottom - area.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    g_launcher.background = command.background;
    if (command.background)  // visible for PrintWindow, but outside every screen and without the focus
        SetWindowPos(g_launcher.window, HWND_BOTTOM, -32000, -32000, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    else
        ShowWindow(g_launcher.window, SW_SHOW);

    for (const std::string& assignment : command.sets) apply(assignment);
    if (command.save) save();
    if (!command.shot.empty()) {
        UpdateWindow(g_launcher.window);
        fl::write_window_picture(g_launcher.window, command.shot);
    }
    if (command.play && !play()) return 1;
    if (command.quit) return 0;

    MSG message;
    while (GetMessageA(&message, nullptr, 0, 0) > 0) {
        if (IsDialogMessageA(g_launcher.window, &message)) continue;
        TranslateMessage(&message);
        DispatchMessageA(&message);
    }
    return 0;
}
