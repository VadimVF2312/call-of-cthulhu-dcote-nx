// port/port.h on Linux
#include <SDL.h>
#include <pthread.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "core/log.h"
#include "port.h"

namespace port {

namespace {
std::vector<std::string> g_args;
std::string g_command_line;
bool g_relaunched = false;
}  // namespace

void Init(int argc, char** argv) {
    for (int i = 0; i < argc; i++) g_args.emplace_back(argv[i]);
    for (int i = 1; i < argc; i++) {
        if (i > 1) g_command_line += ' ';
        g_command_line += argv[i];
        g_relaunched |= std::strcmp(argv[i], "--relaunched") == 0;
    }
}

const std::string& CommandLine() { return g_command_line; }
bool LogToStderr() { return true; }
bool Relaunched() { return g_relaunched; }

// COC_HOME, else the executable's folder
std::filesystem::path HomeDir() {
    static const std::filesystem::path dir = [] {
        if (const char* home = std::getenv("COC_HOME"); home && *home) return std::filesystem::path(home);
        char self[4096] = {};
        ssize_t n = readlink("/proc/self/exe", self, sizeof(self) - 1);
        return std::filesystem::path(std::string(self, n > 0 ? size_t(n) : 0)).parent_path();
    }();
    return dir;
}

void Fatal(const std::string& title, const std::string& text) {
    LOGE("%s", text.c_str());
    logx::Flush();
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title.c_str(), text.c_str(), nullptr);
}

void ThreadEnded() {}

void TakeCore(int) {}

void NameThread(const char* name) {
    char n[16] = {};
    std::strncpy(n, name, sizeof(n) - 1);
    pthread_setname_np(pthread_self(), n);
}

void Breadcrumb(const char*) {}

size_t ThreadStackSize() { return 64u << 20; }
void ThreadStarted() {}

void Exit(int code) {
    logx::Flush();
    std::_Exit(code);
}

// this executable again, the arguments kept and --relaunched added
void Relaunch() {
    logx::Flush();
    char self[4096] = {};
    if (readlink("/proc/self/exe", self, sizeof(self) - 1) <= 0) Exit(1);
    if (!g_relaunched) g_args.emplace_back("--relaunched");
    std::vector<char*> argv;
    for (auto& a : g_args) argv.push_back(a.data());
    argv.push_back(nullptr);
    execv(self, argv.data());
    LOGE("relaunch: cannot start %s (%s)", self, std::strerror(errno));
    Exit(1);
}

}  // namespace port

// ---- crash report (Linux test builds): fault address, host pc and a backtrace on stderr, no gdb needed -------------
#ifdef __linux__
#include <execinfo.h>
#include <signal.h>
#include <ucontext.h>
#include <unistd.h>
#include <cstdio>

namespace {
void CrashHandler(int sig, siginfo_t* si, void* uc_) {
    auto* uc = static_cast<ucontext_t*>(uc_);
    char line[160];
    int n = std::snprintf(line, sizeof line, "\n*** host signal %d at address %p, pc %p\n", sig, si->si_addr,
#if defined(__x86_64__)
                          reinterpret_cast<void*>(uc->uc_mcontext.gregs[REG_RIP]));
#else
                          nullptr);
#endif
    (void)!write(2, line, n);
    void* frames[64];
    int count = backtrace(frames, 64);
    backtrace_symbols_fd(frames, count, 2);
    signal(sig, SIG_DFL);
    raise(sig);
}

__attribute__((constructor)) void InstallCrashHandler() {
    struct sigaction sa {};
    sa.sa_sigaction = CrashHandler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT}) sigaction(sig, &sa, nullptr);
}
}  // namespace
#endif
