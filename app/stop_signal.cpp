#include "stop_signal.h"

#include <csignal>

namespace fl {
namespace {

// A signal handler can reach nothing but a global.
volatile std::sig_atomic_t g_signal = 0;  // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

void note(int signal) {
    g_signal = signal;
}

void mask(int how) {
    sigset_t both = {};
    sigemptyset(&both);
    sigaddset(&both, SIGTERM);
    sigaddset(&both, SIGINT);
    pthread_sigmask(how, &both, nullptr);
}

}  // namespace

void watch_stop_signals() {
    struct sigaction action = {};
    action.sa_handler = note;
    action.sa_flags = SA_RESTART;  // else the write of a picture into the pipe to ffmpeg fails
    sigemptyset(&action.sa_mask);
    sigaction(SIGTERM, &action, nullptr);
    sigaction(SIGINT, &action, nullptr);
}

int stop_signal() {
    return g_signal;
}

StopSignalsHeld::StopSignalsHeld() {
    mask(SIG_BLOCK);
}

StopSignalsHeld::~StopSignalsHeld() {
    mask(SIG_UNBLOCK);
}

}  // namespace fl
