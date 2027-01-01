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
SDL_Texture* layerPicture(SDL_Renderer* r, int w, int h, const uint8_t* dots, const uint32_t* palette) {
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    static std::vector<uint32_t> px;
    px.resize((size_t)w * h);
    for (size_t i = 0; i < px.size(); ++i) px[i] = palette[dots[i]];
    if (t) SDL_UpdateTexture(t, nullptr, px.data(), w * 4);
    return t;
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
