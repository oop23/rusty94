// Answers for every machine with a whole SDL2.
#include "platform.h"
#include "window_size.h"
#include <cstring>

namespace platform {
bool polishMachine() {
    bool polish = false;
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (SDL_Locale* a = SDL_GetPreferredLocales()) { polish = a->language && !std::strncmp(a->language, "pl", 2); SDL_free(a); }
#endif
    return polish;
}
SDL_Texture* packedPicture(SDL_Renderer*, const char*, bool, int*, int*) { return nullptr; }
bool keepFile(const char*) { return false; }
void forgetFiles() {}
// A machine whose card reads the picture from the very memory the program writes to: a plane can be changed where it lies.
// Elsewhere a locked picture comes back empty.
static bool planesInPlace = false;
SDL_Texture* layerPicture(SDL_Renderer* r, int w, int h, const uint8_t* dots, const uint32_t* palette) {
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, planesInPlace ? SDL_TEXTUREACCESS_STREAMING : SDL_TEXTUREACCESS_STATIC, w, h);
    static std::vector<uint32_t> px;
    px.resize((size_t)w * h);
    for (size_t i = 0; i < px.size(); ++i) px[i] = palette[dots[i]];
    if (t) SDL_UpdateTexture(t, nullptr, px.data(), w * 4);
    return t;
}
bool repaintLayer(SDL_Texture* t, const uint8_t* runs, size_t n, const uint32_t* was, const uint32_t* now) {
    int w = 0, h = 0, pitch = 0;
    void* to = nullptr;
    if (!planesInPlace || !t || SDL_QueryTexture(t, nullptr, nullptr, &w, &h) != 0 || SDL_LockTexture(t, nullptr, &to, &pitch) != 0) return false;
    uint32_t* row = static_cast<uint32_t*>(to);
    int x = 0, y = 0;
    for (size_t i = 0; i + 1 < n && y < h; i += 2) {
        int left = runs[i];
        const uint32_t c = now[runs[i + 1]];
        const bool other = was[runs[i + 1]] != c;
        while (left > 0 && y < h) {
            const int k = left < w - x ? left : w - x;
            if (other) for (uint32_t* q = row + x, *e = q + k; q < e; ++q) *q = c;
            left -= k; x += k;
            if (x == w) { x = 0; ++y; row += pitch / 4; }
        }
    }
    SDL_UnlockTexture(t);
    return true;
}
bool pictureBack(SDL_Texture*, std::vector<uint32_t>&) { return false; }
void layersBegin(SDL_Renderer*) {}
void layersEnd(SDL_Renderer*) {}
bool swapLast(SDL_Texture*, SDL_Texture*, const SDL_FRect&) { return false; }
SDL_Texture* pageTarget(SDL_Renderer* r, int w, int h) { return SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w, h); }

static SDL_Texture* loadingOver = nullptr;      // what was being painted when a file had to be read
bool beginLoadingPicture(SDL_Renderer* r) {
    SDL_PumpEvents();
    loadingOver = SDL_GetRenderTarget(r);
    SDL_SetRenderTarget(r, nullptr);
    winsize::serve(SDL_RenderGetWindow(r));      // F11 while the files are read
    return true;
}
void endLoadingPicture(SDL_Renderer* r) { SDL_SetRenderTarget(r, loadingOver); }

#ifndef __EMSCRIPTEN__                       // there the browser turns the wheel (web/web.cpp)
void run(const std::function<bool()>& frame) { while (frame()) {} }
#endif
}
