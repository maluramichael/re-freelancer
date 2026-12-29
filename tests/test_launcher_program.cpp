// The finished launcher beside the test program, on every system: draws itself, refuses Play without a game, and Play
// starts freelancer with the chosen switches. Always in the background mode, without a visible window.
#include <chrono>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

#include "re/launcher/system.h"
#include "re/test.h"

using re::test::check;
using namespace re::launcher;

namespace {

constexpr int kOk = 0, kNoGameFolder = 3;  // exit codes of the launcher (docs/launcher.md of anvil)

// A file in a folder of its own beside the test; the launcher takes it for its settings, so the real ones stay.
std::string work_file(const char* name) {
    const std::string dir = join_path(executable_dir(), "launcher-program");
    make_dirs(dir);
    const std::string path = join_path(dir, name);
    std::remove(path.c_str());
    return path;
}

// Its exit code, -1 if it did not start or hung.
int run_launcher(std::vector<std::string> args) {
    Run start;
#ifdef _WIN32
    start.exe = join_path(executable_dir(), "re-freelancer-launcher.exe");
#else
    start.exe = join_path(executable_dir(), "re-freelancer-launcher");
#endif
    start.args = {"-background", "-ini", work_file("freelancer.ini")};
    start.args.insert(start.args.end(), args.begin(), args.end());
    start.wait = true;
    start.timeout_ms = 300000;  // generous: a busy machine gives a child at low priority little time
    const RunResult result = run(start);
    if (!result.started) std::printf("     launcher not started: %s\n", result.error.c_str());
    return result.started && !result.timed_out ? result.exit_code : -1;
}

}  // namespace

RE_TEST(launcher_program_draws_itself_and_refuses_an_empty_folder) {
    const std::string picture = work_file("window.png");
    check(run_launcher({"-shot", picture}) == kOk, "the launcher opens, draws and ends");
    std::string png;
    check(read_file(picture, &png) && png.size() > 20000, "a picture of the window");
    check(run_launcher({"-play", "-data", join_path(executable_dir(), "launcher-program")}) == kNoGameFolder,
          "Play without game data is refused");
}

// The launcher does not wait for the game, so the picture the game writes is what shows that it got the switch.
RE_TEST_DATA(data_launcher_program_play_starts_the_game) {
    const std::string picture = work_file("game.bmp");
    check(run_launcher({"-play", "-data", game_dir, "-set", "-shot=" + picture}) == kOk, "Play starts the game");
    std::string bmp;
    const auto written = [&] { return read_file(picture, &bmp) && bmp.size() > 100000; };
    for (int i = 0; i < 1200 && !written(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(100));
    check(written(), "the game wrote its picture");
}
