// Android. The game's data travels inside the APK (assets/data/...) and is copied to the app's own folder at the
// first start, because the whole game reads plain files. files.txt lists "md5 size path"; after an update only the
// files that changed are copied. The working folder becomes the app's folder, so saves and settings land there too.
#include "../common/desktop.inl"
#include "../common/one_screen.inl"
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>
#include <string>
#include <vector>

namespace androidBoot {
inline std::string readAll(const std::string& p) {
    std::string s;
    if (SDL_RWops* f = SDL_RWFromFile(p.c_str(), "rb")) {
        char b[65536]; size_t n;
        while ((n = SDL_RWread(f, b, 1, sizeof(b))) > 0) s.append(b, n);
        SDL_RWclose(f);
    }
    return s;
}
struct Entry { std::string md5, path; long long size = 0; };
inline std::vector<Entry> parse(const std::string& t) {
    std::vector<Entry> v; std::istringstream in(t); std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t a = line.find(' '), b = a == std::string::npos ? a : line.find(' ', a + 1);
        if (b == std::string::npos) continue;
        Entry e; e.md5 = line.substr(0, a); e.size = std::atoll(line.c_str() + a + 1); e.path = line.substr(b + 1);
        v.push_back(e);
    }
    return v;
}
inline void makeDirs(const std::string& p) {
    for (size_t i = p.find('/'); i != std::string::npos; i = p.find('/', i + 1)) mkdir(p.substr(0, i).c_str(), 0755);
}
// false: something could not be written (no room)
inline bool unpack(SDL_Renderer* r) {
    const char* home = SDL_AndroidGetInternalStoragePath();
    if (!home || chdir(home) != 0) return false;
    const std::string list = readAll("data/files.txt");       // not in the app's folder, so it comes from the APK
    if (list.empty()) return false;
    std::string old;
    if (std::FILE* f = std::fopen("installed.txt", "rb")) { char b[65536]; size_t n; while ((n = std::fread(b, 1, sizeof(b), f)) > 0) old.append(b, n); std::fclose(f); }
    if (old == list) return true;
    std::map<std::string, std::string> had;
    for (const auto& e : parse(old)) had[e.path] = e.md5;
    const auto files = parse(list);
    long long total = 1, done = 0;
    for (const auto& e : files) total += e.size;
    Uint32 drawn = 0;
    std::vector<char> buf(1 << 18);
    for (const auto& e : files) {
        struct stat st{};
        const auto h = had.find(e.path);
        if (!(h != had.end() && h->second == e.md5 && stat(e.path.c_str(), &st) == 0 && st.st_size == e.size)) {
            makeDirs(e.path);
            SDL_RWops* in = SDL_RWFromFile(("data/" + e.path).c_str(), "rb");
            std::FILE* out = in ? std::fopen(e.path.c_str(), "wb") : nullptr;
            bool ok = out != nullptr;
            long long got = 0; size_t n;
            while (ok && (n = SDL_RWread(in, buf.data(), 1, buf.size())) > 0) { ok = std::fwrite(buf.data(), 1, n, out) == n; got += (long long)n; }
            if (out) ok = std::fclose(out) == 0 && ok;
            if (in) SDL_RWclose(in);
            if (!ok || got != e.size) { SDL_Log("unpack failed: %s (%lld of %lld)", e.path.c_str(), got, e.size); return false; }
        }
        done += e.size;
        if (r && SDL_GetTicks() - drawn > 50) {
            drawn = SDL_GetTicks();
            SDL_Event ev; while (SDL_PollEvent(&ev)) if (ev.type == SDL_QUIT) return false;
            int w = 1, hh = 1; SDL_GetRendererOutputSize(r, &w, &hh);
            SDL_SetRenderDrawColor(r, 6, 4, 12, 255); SDL_RenderClear(r);
            const SDL_Rect box{ w / 4, hh / 2 - hh / 60, w / 2, hh / 30 };
            SDL_SetRenderDrawColor(r, 196, 152, 74, 255); SDL_RenderDrawRect(r, &box);
            const SDL_Rect bar{ box.x + 4, box.y + 4, (int)((box.w - 8) * done / total), box.h - 8 };
            SDL_SetRenderDrawColor(r, 206, 148, 58, 255); SDL_RenderFillRect(r, &bar);
            SDL_RenderPresent(r);
        }
    }
    std::FILE* f = std::fopen("installed.txt", "wb");
    if (!f) return false;
    const bool ok = std::fwrite(list.data(), 1, list.size(), f) == list.size();
    return std::fclose(f) == 0 && ok;
}
}   // namespace androidBoot

namespace platform {
const Traits& traits() {
    static const Traits t = [] {
        Traits a;
        a.touch = true;
        a.windowFlags |= SDL_WINDOW_FULLSCREEN;      // no status and navigation bars
        return a;
    }();
    return t;
}
void start() {
    SDL_SetHint(SDL_HINT_ACCELEROMETER_AS_JOYSTICK, "0");     // the phone's tilt is no pad
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight Portrait PortraitUpsideDown");
}
bool enterDataFolder() { return true; }                       // prepareData goes there
bool prepareData(SDL_Renderer* r, SDL_Window* w) {
    if (androidBoot::unpack(r)) return true;
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Rusty", "No room for the game's data (about 300 MB).\nBrak miejsca na dane gry (ok. 300 MB).", w);
    return false;
}
void usage(double& cpuSec, float& ramMb) { cpuSec = 0.0; ramMb = 0.0f; }
}
