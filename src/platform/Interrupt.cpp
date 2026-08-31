#include "Interrupt.hpp"

#include <csignal>
#include <signal.h> // POSIX sigaction, не гарантируется <csignal>

namespace {

volatile std::sig_atomic_t g_interrupted = 0;

extern "C" void handleSigint(int) {
    g_interrupted = 1;
}

} // namespace

namespace interrupt {

void install() {
    struct sigaction action = {};
    action.sa_handler = &handleSigint;
    sigemptyset(&action.sa_mask);
    action.sa_flags = 0; // без SA_RESTART: readline/getline должны вернуться с EINTR
    sigaction(SIGINT, &action, nullptr);
}

bool requested() {
    return g_interrupted != 0;
}

void reset() {
    g_interrupted = 0;
}

} // namespace interrupt
