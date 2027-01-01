#include "run.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
bool runGame(const std::string& program, const std::function<void()>& idle, const std::function<void(bool)>& show, bool pretend) {
    if (pretend) return true;
    std::string line = "\"" + program + "\"";
    STARTUPINFOA si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{};
    if (!CreateProcessA(program.c_str(), line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return false;
    AllowSetForegroundWindow(pi.dwProcessId);
    WaitForInputIdle(pi.hProcess, 4000);
    show(false);
    while (WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT) idle();
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    show(true);
    return true;
}
#else
#include <sys/wait.h>
#include <unistd.h>
bool runGame(const std::string& program, const std::function<void()>& idle, const std::function<void(bool)>& show, bool pretend) {
    if (pretend) return true;
    const pid_t id = fork();
    if (id < 0) return false;
    if (id == 0) { const std::string s = "./" + program; execl(s.c_str(), s.c_str(), (char*)nullptr); _exit(127); }
    show(false);
    int st = 0; while (waitpid(id, &st, WNOHANG) == 0) idle();
    show(true);
    return !(WIFEXITED(st) && WEXITSTATUS(st) == 127);
}
#endif
