// Windows and Linux
#include "../common/desktop.inl"
#include "../common/two_screens_shown.inl"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define PSAPI_VERSION 2
#include <psapi.h>
#else
#include <unistd.h>
#endif

namespace platform {
// This program waits for the new one: whoever started the game (a launcher) sees it end only when the last of them does.
static int startAgain(const char* game) {
#ifdef _WIN32
    wchar_t me[1024], id[256];
    const DWORD n = GetModuleFileNameW(nullptr, me, 1024);
    if (!n || n >= 1024 || !MultiByteToWideChar(CP_UTF8, 0, game, -1, id, 256)) return 1;
    std::wstring line = L"\"" + std::wstring(me) + L"\" --game \"" + id + L"\"";
    STARTUPINFOW si{}; si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(me, line.data(), nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) return 1;
    CloseHandle(pi.hThread);
    DWORD code = 0;
    WaitForSingleObject(pi.hProcess, INFINITE); GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hProcess);
    return (int)code;
#else
    char me[4096];
    const ssize_t n = readlink("/proc/self/exe", me, sizeof me - 1);
    if (n <= 0) return 1;
    me[n] = 0;
    execl(me, me, "--game", game, (char*)nullptr);
    return 1;
#endif
}
const Traits& traits() {
    static const Traits t = [] {
        Traits a;
        a.startAgain = startAgain;
        a.touch = std::getenv("RUSTY_TOUCH") != nullptr;      // test: the buttons of the phone on a PC
        planesInPlace = std::getenv("RUSTY_INPLACE") != nullptr;      // test, with the picture drawn by the processor
        if (std::getenv("RUSTY_CONSOLE")) {      // test: what a console can and cannot do, looked at on a PC
            a.keyboard = a.window = a.keepsAllArt = a.readsPicture = false;
            a.steadyFrames = a.mapTap = true;
            a.startAgain = nullptr;
            if (std::getenv("RUSTY_CONSOLE")[0] == '2') {      // the one with two screens
                a.mapTap = false;
                a.twoScreens = a.oneEdition = a.coarseEffects = a.shrinksPictures = true;
                a.windowW = 800; a.windowH = 960;
            }
        }
#ifdef RUSTY_LOGO_FILM
        a.logoFilm = true;
#endif
        return a;
    }();
    return t;
}
void start() {
#ifdef _WIN32
    if (!SDL_GetHint(SDL_HINT_RENDER_DRIVER)) SDL_SetHint(SDL_HINT_RENDER_DRIVER, "direct3d11");   // the one the game is tested with; SDL takes another where it is missing
#endif
}

bool enterDataFolder() {
#ifndef _WIN32
    if (access("assets", F_OK) != 0)      // started from a file manager: the data lie beside the program
        if (char* bp = SDL_GetBasePath()) { if (chdir(bp) != 0) std::fprintf(stderr, "no folder %s\n", bp); SDL_free(bp); }
#endif
    return true;
}
bool prepareData(SDL_Renderer* r, SDL_Window*) {
    // SDL sends its corners to Direct3D through eight buffers in turn and makes one anew, 10-40 ms each, whenever a picture has more
    // of them than ever before: that was felt when the last boss fell apart. So all eight are made large here, by dots nobody sees.
    SDL_RendererInfo i{};
    if (SDL_GetRendererInfo(r, &i) == 0 && i.name && (!std::strcmp(i.name, "direct3d11") || !std::strcmp(i.name, "direct3d"))) {
        const std::vector<SDL_Rect> dots(10000, SDL_Rect{ -9, -9, 1, 1 });
        for (int k = 0; k < 8; ++k) { SDL_RenderFillRects(r, dots.data(), (int)dots.size()); SDL_RenderFlush(r); }
    }
    return true;
}

void usage(double& cpuSec, float& ramMb) {
    cpuSec = 0.0; ramMb = 0.0f;
#ifdef _WIN32
    FILETIME c, e, k, u;
    if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
        auto t = [](const FILETIME& f) { return (double)(((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime) * 1e-7; };
        cpuSec = t(k) + t(u);
    }
    PROCESS_MEMORY_COUNTERS m{};
    if (K32GetProcessMemoryInfo(GetCurrentProcess(), &m, sizeof(m))) ramMb = (float)((double)m.WorkingSetSize / 1048576.0);
#endif
}
}
