// -showcase-record makes its pictures from the game time the voyage reports, and a signal ends it with a whole video.
#include <cmath>
#include <string>

#ifndef _WIN32
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <thread>
#endif

#include "data/install.h"
#include "data/texts.h"
#include "game/flight.h"
#include "game/voyage.h"
#include "re/test.h"

RE_TEST_DATA(data_showcase_hears_all_game_time) {
    const fl::Install install = fl::open_install(game_dir);
    const fl::Texts texts = fl::load_texts(install);
    constexpr bool kGerman = false;
    fl::Voyage voyage(install, texts, kGerman);
    voyage.launch("Li01_01_Base");
    double seconds = 0;
    int calls = 0;
    voyage.on_time([&](double passed) {
        seconds += passed;
        ++calls;
    });
    for (int i = 0; i < 100; ++i) voyage.advance(0.1);
    re::test::check(std::abs(seconds - 10) < 2 * fl::kTick, "ten seconds: " + std::to_string(seconds));
    re::test::check(calls >= 599, "after every tick: " + std::to_string(calls));
    voyage.on_time({});
}

#ifndef _WIN32
namespace {

using std::chrono::seconds;

// -story M01a filmed into `video`, as the leader of a process group of its own, so that ffmpeg is in it too.
pid_t start_recording(const std::string& game_dir, const std::string& video) {
    const pid_t child = fork();
    if (child != 0) return child;
    setpgid(0, 0);
    const int nothing = open("/dev/null", O_RDWR);
    if (nothing < 0) _exit(127);
    dup2(nothing, STDIN_FILENO);
    dup2(nothing, STDOUT_FILENO);
    execl(FREELANCER_EXE, FREELANCER_EXE, "-data", game_dir.c_str(), "-story", "M01a", "-showcase-record",
          video.c_str(), "-showcase-speed", "1", "-showcase-nomusic", static_cast<char*>(nullptr));
    _exit(127);
}

// The exit code of the child, -1 if it had to be killed after `limit` or a signal ended it.
int exit_code_within(pid_t child, seconds limit) {
    const auto end = std::chrono::steady_clock::now() + limit;
    int status = 0;
    while (waitpid(child, &status, WNOHANG) == 0) {
        if (std::chrono::steady_clock::now() >= end) {
            kill(-child, SIGKILL);
            waitpid(child, &status, 0);
            return -1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// In seconds, 0 if ffprobe cannot read the file.
double duration(const std::string& video) {
    const std::string call = "ffprobe -v error -show_entries format=duration -of csv=p=0 '" + video + "'";
    std::FILE* probe = popen(call.c_str(), "r");
    char line[64] = "";
    if (!probe) return 0;
    if (!std::fgets(line, sizeof line, probe)) line[0] = 0;
    pclose(probe);
    return std::atof(line);
}

// Films for `before`, sends the signal to the program, or as a terminal does to its whole group, and checks the end.
void check_signal(const std::string& game_dir, int signal, bool whole_group, seconds before) {
    if (std::system("ffmpeg -version >/dev/null 2>&1 && ffprobe -version >/dev/null 2>&1") != 0) {
        std::printf("     skipped: no ffmpeg and ffprobe in PATH\n");
        return;
    }
    const std::string video = std::string(std::getenv("TMPDIR")) + "/signal" + std::to_string(signal) + "-" +
                              std::to_string(getpid()) + ".mp4";
    const pid_t child = start_recording(game_dir, video);
    re::test::check(child > 0, "the program starts");
    if (child <= 0) return;
    std::this_thread::sleep_for(before);
    kill(whole_group ? -child : child, signal);
    const int code = exit_code_within(child, seconds(10));
    re::test::check(code == 128 + signal, "ends within 10 s, exit code " + std::to_string(code));
    const double length = duration(video);
    re::test::check(length > 0, "a video of " + std::to_string(length) + " s");
    for (const char* end : {"", ".video.mkv", ".audio.s16le", ".ffmpeg.log"}) std::remove((video + end).c_str());
}

}  // namespace

RE_TEST_DATA(data_recording_ends_on_sigterm) {
    check_signal(game_dir, SIGTERM, false, seconds(20));
}

RE_TEST_DATA(data_recording_ends_on_ctrl_c) {
    check_signal(game_dir, SIGINT, true, seconds(10));
}
#endif
