// New Nintendo 3DS: libctru, citro2d. Two screens, 48 MB for pictures, three cores of 804 MHz.
#include "platform.h"
#include <map>
#include <3ds.h>
#include <malloc.h>
#include <atomic>
#include <cstring>
#include <algorithm>
#include <string>
#include <vector>
#include <sys/stat.h>

extern "C" { u32 __stacksize__ = 256 * 1024; extern u32 n3dsRoom, __ctru_heap_size, __ctru_linear_heap_size; }

namespace platform {
static std::atomic<uint64_t> gWorkUs{ 0 };

const Traits& traits() {
    static const Traits t = [] {
        Traits a;
        a.keyboard = false;
        a.window = false;
        a.keepsAllArt = false;
        a.oneEdition = a.twoScreens = a.coarseEffects = true;
        a.turnColours = N3DS_TurnColours;
        a.soundRate = 44100;
        a.soundBlock = 2048;
        a.loudness = 1.4f;
        a.cores = "ym2608=fmgen dmg=direct";       // the exact ones are too heavy here
        a.coresChoice = false;
        a.portName = "N3DS Port";
        a.readsPicture = false;
        a.writesBehind = true;
        a.steadyFrames = true;
        a.shrinksPictures = true;
        a.logoFilm = true;
        a.loadingEvery = 90;
        a.aheadMb = 6;
        a.windowFlags = SDL_WINDOW_SHOWN;
        a.windowW = 400; a.windowH = 240;
        a.dataFolder = "romfs:/assets";
        a.saveFolder = "sdmc:/3ds/RustyN3DS/";
        return a;
    }();
    return t;
}
void start() {
    osSetSpeedupEnable(true);
    romfsInit();
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/RustyN3DS", 0777);
    // How much memory there is, is the console's choice (New 3DS: 124 MB as a rule, 64 or 96 for a program started in the old way): a .3dsx cannot ask
    bool fresh = false; APT_CheckNew3DS(&fresh);
    if (std::FILE* f = std::fopen("sdmc:/3ds/RustyN3DS/memory.txt", "w")) {
        std::fprintf(f, "%s, memory mode %u, for programs %u MB\nthis game got %.1f MB: %.1f for itself, %.1f for pictures\n", fresh ? "New 3DS" : "old 3DS", (unsigned)OS_KernelConfig->app_memtype,
                     (unsigned)(osGetMemRegionSize(MEMREGION_APPLICATION) >> 20), n3dsRoom / 1048576.0, __ctru_heap_size / 1048576.0, __ctru_linear_heap_size / 1048576.0);
        std::fclose(f);
    }
}
bool enterDataFolder() { return true; }
bool prepareData(SDL_Renderer*, SDL_Window*) { return true; }
void usage(double& cpuSec, float& ramMb) {
    cpuSec = (double)gWorkUs.load(std::memory_order_relaxed) * 1e-6;
    ramMb = (float)((double)mallinfo().uordblks / 1048576.0);
}
void worked(double seconds) { gWorkUs.fetch_add((uint64_t)(seconds * 1e6), std::memory_order_relaxed); }
bool polishMachine() {
    u8 lang = 1;
    if (R_SUCCEEDED(cfguInit())) { CFGU_GetSystemLanguage(&lang); cfguExit(); }
    return false;                                         // (Polish is not among its languages)
}
bool ownTouch(const SDL_Event&) { return true; }
void ownThread(Work) {}                                   // sdl_rest.cpp gives every thread its core

SDL_Texture* pageTarget(SDL_Renderer*, int, int) { return N3DS_CreatePageTarget(); }
bool beginLoadingPicture(SDL_Renderer* r) {
    if (r->inFrame) return false;                         // a file read while a picture is being painted: leave that one alone
    if (C3D_FrameBegin(0)) r->inFrame = true;             // without waiting for the beam: the time belongs to the reading
    N3DS_SelectBottomScreen(r); SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r);
    N3DS_SelectTopScreen(r);
    return true;
}
void endLoadingPicture(SDL_Renderer*) {}

// The screens
void upper(SDL_Renderer* r, float x, float y, float sx, float sy, SDL_Texture* into) {
    if (into) N3DS_SelectTarget(r, into, x, y, sx, sy); else N3DS_SelectTopScreen(r, x, y, sx, sy);
}
void panel(SDL_Renderer* r) { N3DS_SelectBottomScreen(r); }
void screensDone(SDL_Renderer*) {}
SDL_Texture* smallTarget(SDL_Renderer* r, int w, int h) { return SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, w, h); }
bool panelTouch(const SDL_Event& e, int& x, int& y) {
    if (e.type != SDL_FINGERDOWN) return false;
    x = (int)(e.tfinger.x * 320.0f); y = (int)(e.tfinger.y * 240.0f);
    return true;
}

// The art: R16C files (tools: pack_n3ds_assets.py) hold 16 bits a dot as the card wants them, in runs
static std::map<std::string, std::vector<uint8_t>> kept;       // whole files read ahead by the other thread
static LightLock keptLock = 1;                                 // open
static size_t keptBytes = 0;
static std::string packedName(const char* path) {
    std::string file = path;
    if (const size_t dot = file.rfind('.'); dot != std::string::npos) file.resize(dot);
    return file + ".r16c";
}
bool keepFile(const char* path) {
    const std::string file = packedName(path);
    LightLock_Lock(&keptLock);
    const bool there = kept.count(file) != 0, room = keptBytes < traits().aheadMb * 1048576u;
    LightLock_Unlock(&keptLock);
    if (there || !room) return true;
    std::FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    std::vector<uint8_t> all((size_t)std::max(0l, std::ftell(f)));
    std::fseek(f, 0, SEEK_SET);
    const bool whole = std::fread(all.data(), 1, all.size(), f) == all.size();
    std::fclose(f);
    if (!whole) return false;
    LightLock_Lock(&keptLock);
    keptBytes += all.size();
    kept[file] = std::move(all);
    LightLock_Unlock(&keptLock);
    return true;
}
void forgetFiles() {
    LightLock_Lock(&keptLock);
    kept.clear(); keptBytes = 0;
    LightLock_Unlock(&keptLock);
}
static bool readPacked(const char* path, std::vector<uint16_t>& px, int& w, int& h, bool& soft) {
    const std::string file = packedName(path);
    uint32_t head[4] = {};
    static std::vector<uint8_t> in;
    in.clear();
    LightLock_Lock(&keptLock);
    if (const auto it = kept.find(file); it != kept.end()) { in = std::move(it->second); keptBytes -= in.size(); kept.erase(it); }
    LightLock_Unlock(&keptLock);
    std::FILE* f = in.size() > 16 ? nullptr : std::fopen(file.c_str(), "rb");
    if (!f && in.size() <= 16) return false;
    if (!f) { std::memcpy(head, in.data(), 16); in.erase(in.begin(), in.begin() + 16); }
    bool ok = !f ? !std::memcmp(head, "R16C", 4) && head[1] && head[2] && head[1] <= 4096 && head[2] <= 8192 : std::fread(head, 1, 16, f) == 16 && !std::memcmp(head, "R16C", 4) && head[1] && head[2] && head[1] <= 4096 && head[2] <= 8192;
    if (ok && f) {
        std::fseek(f, 0, SEEK_END);
        const long size = std::ftell(f) - 16;
        std::fseek(f, 16, SEEK_SET);
        ok = size > 0;
        if (ok) { in.resize((size_t)size); ok = std::fread(in.data(), 1, in.size(), f) == in.size(); }
    }
    if (f) std::fclose(f);
    if (!ok) return false;
    w = (int)head[1]; h = (int)head[2]; soft = head[3] == 1;
    const size_t total = (size_t)w * h;
    px.resize(total);
    size_t s = 0, d = 0;
    auto word = [&](size_t at) { return (uint16_t)(in[at] | in[at + 1] << 8); };
    while (s + 2 <= in.size() && d < total) {
        const uint16_t c = word(s);
        const size_t n = (size_t)(c & 0x7FFF) + 1;
        s += 2;
        size_t take = std::min(n, total - d);
        if (c & 0x8000) {
            if (s + 2 > in.size()) break;
            std::fill_n(px.data() + d, take, word(s));
            s += 2;
        } else {
            take = std::min(take, (in.size() - s) / 2);
            std::memcpy(px.data() + d, in.data() + s, take * 2);
            s += n * 2;
        }
        d += take;
    }
    std::fill(px.begin() + (long)d, px.end(), (uint16_t)0);
    return true;
}
SDL_Texture* packedPicture(SDL_Renderer* r, const char* path, bool silhouette, int* w, int* h) {
    static std::vector<uint16_t> px;
    int pw = 0, ph = 0; bool soft = false;
    if (!readPacked(path, px, pw, ph, soft)) return nullptr;
    const std::string name = path;
    if (name.size() > 11 && !name.compare(name.size() - 11, 11, "_light.rgba") && pw >= 576) {      // light of the candles: the half for low lines, in columns the card can take
        const int all = ph / 64, cols = all > 16 ? 3 : 1, down = (all + cols - 1) / cols;
        std::vector<uint16_t> half((size_t)288 * cols * 64 * down, 0);
        for (int c = 0; c < all; ++c) for (int y = 0; y < 64; ++y)
            std::memcpy(&half[(size_t)(c % down * 64 + y) * (288 * cols) + (size_t)(c / down) * 288], &px[(size_t)(c * 64 + y) * pw], 288 * 2);
        px.swap(half); pw = 288 * cols; ph = 64 * down;
    }
    if (silhouette) for (uint16_t& v : px) v = soft ? ((v & 15) ? (uint16_t)(0xFFF0 | (v & 15)) : 0) : ((v & 1) ? 0xFFFF : 0);
    SDL_Texture* t = SDL_CreateTexture(r, soft ? SDL_PIXELFORMAT_RGBA4444 : SDL_PIXELFORMAT_RGBA5551, SDL_TEXTUREACCESS_STATIC, pw, ph);
    if (!t) return nullptr;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(t, nullptr, px.data(), pw * 2);
    if (w) *w = pw;
    if (h) *h = ph;
    return t;
}
SDL_Texture* layerPicture(SDL_Renderer* r, int w, int h, const uint8_t* dots, const uint32_t* palette) {
    uint16_t ink[256];
    for (int i = 0; i < 256; ++i) { const uint32_t c = palette[i]; ink[i] = (uint16_t)((c >> 3 & 31) << 11 | (c >> 11 & 31) << 6 | (c >> 19 & 31) << 1 | (c >> 31)); }
    const size_t n = (size_t)w * h;
    size_t a = 0, b = n;
    while (a < n && !(ink[dots[a]] & 1)) ++a;
    while (b > a && !(ink[dots[b - 1]] & 1)) --b;
    SDL_Texture* t = N3DS_CreateLayer(r, w, h, (int)(a / w) >= h ? 0 : (int)(a / w), b > a ? (int)((b - 1) / w) + 1 : 1);
    if (!t) return nullptr;
    static std::vector<uint16_t> thin;
    thin.resize(n);
    if (b > a) { const size_t top = a / w * w, end = std::min(n, (b - 1) / w * w + w + (size_t)w * 8); std::fill(thin.begin(), thin.end(), (uint16_t)0); for (size_t i = top; i < end; ++i) thin[i] = ink[dots[i]]; }
    else std::fill(thin.begin(), thin.end(), (uint16_t)0);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(t, nullptr, thin.data(), w * 2);
    return t;
}
bool pictureBack(SDL_Texture* t, std::vector<uint32_t>& px) { return N3DS_ReadTexture(t, px); }
void layersBegin(SDL_Renderer* r) { N3DS_LayersBegin(r); }
void layersEnd(SDL_Renderer* r) { N3DS_LayersEnd(r); }
bool repaintLayer(SDL_Texture*, const uint8_t*, size_t, const uint32_t*, const uint32_t*) { return false; }
bool swapLast(SDL_Texture* was, SDL_Texture* now, const SDL_FRect& at) { return N3DS_SwapLast(was, now, at); }

std::FILE* pipeTo(const char*) { return nullptr; }
void pipeEnd(std::FILE*) {}
void run(const std::function<bool()>& frame) { while (aptMainLoop() && frame()) {} }
int finish(int code) { romfsExit(); return code; }
}
