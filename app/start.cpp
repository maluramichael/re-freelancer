#include "start.h"

#include <exception>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/utsname.h>
#endif

#include "assets/dll.h"
#include "core/files.h"
#include "freelancer_version.h"

namespace fl {
namespace {

std::string system_name() {
#ifdef _WIN32
    // GetVersionEx is deprecated and answers what the manifest of the program says; ntdll answers the truth.
    using RtlGetVersion = LONG(WINAPI*)(OSVERSIONINFOW*);
    const auto get = reinterpret_cast<RtlGetVersion>(GetProcAddress(GetModuleHandleA("ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW version{};
    version.dwOSVersionInfoSize = sizeof(version);
    if (!get || get(&version) != 0) return "Windows";
    return "Windows " + std::to_string(version.dwMajorVersion) + "." + std::to_string(version.dwMinorVersion) + "." +
           std::to_string(version.dwBuildNumber);
#else
    utsname name{};
    if (uname(&name) != 0) return "unknown system";
    return std::string(name.sysname) + " " + name.release + " " + name.machine;
#endif
}

// Which edition of the original: the size of its program and the language of its texts. Only for the log, so nothing
// here ends a start.
std::string edition(const std::string& game) {
    const std::string program = resolve(game, "EXE/Freelancer.exe"), texts = resolve(game, "EXE/resources.dll");
    std::string found = "EXE/Freelancer.exe ";
    try {
        found += program.empty() ? "missing" : std::to_string(read_file(program).size()) + " bytes";
        if (!texts.empty()) {
            const Bytes dll = read_file(texts);
            found += ", texts in language " + std::to_string(parse_resource_dll({dll.data(), dll.size()}).language);
        }
    } catch (const std::exception& error) {
        found += std::string(", ") + error.what();
    }
    return found;
}

}  // namespace

Install open_game(const std::string& game, const LogSink& log) {
    tell(log, "re-freelancer " FREELANCER_VERSION);
    tell(log, "system: " + system_name());
    tell(log, "game folder: " + game);
    tell(log, "edition: " + edition(game));
    tell(log, "start: game data");
    Install install = open_install(game);
    install.log = log;
    for (const DataFile& file : missing_files(install))
        tell(log, "not in this installation: " + file.name + " (" + file.key + ")");
    return install;
}

}  // namespace fl
