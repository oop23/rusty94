#pragma once
#include <SDL.h>
#include <cmath>
#include <utility>

// West "Ultra-HiRez": graphics redrawn on all 400 lines (assets/west_uhr, tools/ultra_hirez.py), square pixels.
// A picture that exists in that form hangs on its 200-line texture as a twin of twice the height. While `on` (only while
// the world is drawn in that mode) every copy takes the twin instead, with the source rectangle doubled; the world itself
// keeps its 200-line coordinates on a target of twice the height. A graphic without a twin simply looks as in the 1:2 mode.
namespace uhr {
inline bool on = false;
// The world of the 1:2 and Ultra-HiRez modes is drawn at half height and stretched afterwards. A picture turned in that
// grid comes out slanted and squeezed, so while `tall` is set every turn is made on square pixels and then halved.
inline bool tall = false;

inline SDL_Texture* twin(SDL_Texture* t) { return t ? static_cast<SDL_Texture*>(SDL_GetTextureUserData(t)) : nullptr; }

inline SDL_Texture* pick(SDL_Texture* t, const SDL_Rect*& src, SDL_Rect& store) {
    SDL_Texture* h = on ? twin(t) : nullptr;
    if (!h) return t;
    Uint8 r = 255, g = 255, b = 255, a = 255;
    SDL_BlendMode bm = SDL_BLENDMODE_BLEND;
    SDL_GetTextureColorMod(t, &r, &g, &b); SDL_SetTextureColorMod(h, r, g, b);
    SDL_GetTextureAlphaMod(t, &a); SDL_SetTextureAlphaMod(h, a);
    SDL_GetTextureBlendMode(t, &bm); SDL_SetTextureBlendMode(h, bm);
    if (src) { store = SDL_Rect{ src->x, src->y * 2, src->w, src->h * 2 }; src = &store; }
    return h;
}
inline int copy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_Rect* d) {
    SDL_Rect q; t = pick(t, s, q); return SDL_RenderCopy(r, t, s, d);
}
inline int turned(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect& d, double a, const SDL_FPoint* c, SDL_RendererFlip f) {
    int tw = 1, th = 1;
    SDL_QueryTexture(t, nullptr, nullptr, &tw, &th);
    SDL_Color m{ 255, 255, 255, 255 };
    SDL_GetTextureColorMod(t, &m.r, &m.g, &m.b);
    SDL_GetTextureAlphaMod(t, &m.a);
    float u0 = s ? s->x / (float)tw : 0.0f, u1 = s ? (s->x + s->w) / (float)tw : 1.0f;
    float v0 = s ? s->y / (float)th : 0.0f, v1 = s ? (s->y + s->h) / (float)th : 1.0f;
    if (f & SDL_FLIP_HORIZONTAL) std::swap(u0, u1);
    if (f & SDL_FLIP_VERTICAL) std::swap(v0, v1);
    const float cx = c ? c->x : d.w * 0.5f, cy = c ? c->y : d.h * 0.5f, ca = (float)std::cos(a * 0.017453292519943), sa = (float)std::sin(a * 0.017453292519943);
    SDL_Vertex v[4];
    for (int i = 0; i < 4; ++i) {
        const float x = (i & 1 ? d.w : 0.0f) - cx, y = ((i & 2 ? d.h : 0.0f) - cy) * 2.0f;
        v[i] = SDL_Vertex{ { d.x + cx + x * ca - y * sa, d.y + cy + (x * sa + y * ca) * 0.5f }, m, { i & 1 ? u1 : u0, i & 2 ? v1 : v0 } };
    }
    static const int kQuad[6] = { 0, 1, 2, 2, 1, 3 };
    return SDL_RenderGeometry(r, t, v, 4, kQuad, 6);
}
inline int copyEx(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_Rect* d, double a, const SDL_Point* c, SDL_RendererFlip f) {
    SDL_Rect q; t = pick(t, s, q);
    if (tall && d && t && std::fmod(a, 180.0) != 0.0) {
        const SDL_FRect fd{ (float)d->x, (float)d->y, (float)d->w, (float)d->h };
        const SDL_FPoint fc{ c ? (float)c->x : 0.0f, c ? (float)c->y : 0.0f };
        return turned(r, t, s, fd, a, c ? &fc : nullptr, f);
    }
    return SDL_RenderCopyEx(r, t, s, d, a, c, f);
}
inline int copyExF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* s, const SDL_FRect* d, double a, const SDL_FPoint* c, SDL_RendererFlip f) {
    SDL_Rect q; t = pick(t, s, q);
    if (tall && d && t && std::fmod(a, 180.0) != 0.0) return turned(r, t, s, *d, a, c, f);
    return SDL_RenderCopyExF(r, t, s, d, a, c, f);
}
inline void (*onDestroy)(SDL_Texture*) = nullptr;       // lit copies (flash, assets.h) go with their sheet
inline void detachTwin(SDL_Texture* t) {
    if (!t) return;
    if (SDL_Texture* h = twin(t)) {
        if (onDestroy) onDestroy(h);
        SDL_SetTextureUserData(t, nullptr);
        SDL_DestroyTexture(h);
    }
}
inline void destroy(SDL_Texture* t) {
    if (onDestroy && t) { onDestroy(t); if (twin(t)) onDestroy(twin(t)); }
    if (SDL_Texture* h = twin(t)) SDL_DestroyTexture(h);
    SDL_DestroyTexture(t);
}
// The colours the program itself draws with (panels, bars, rain) in the 15 bits of West too, see hiColor() in image_file.h
inline bool hiColour = false;                                     // set for every picture: West, not Eastern
inline int drawColour(SDL_Renderer* r, int red, int green, int blue, int a) {
    const auto q = [](int v) { v = ((v & 255) * 31 + 127) / 255; return (Uint8)(v << 3 | v >> 2); };
    return hiColour ? SDL_SetRenderDrawColor(r, q(red), q(green), q(blue), (Uint8)a) : SDL_SetRenderDrawColor(r, (Uint8)red, (Uint8)green, (Uint8)blue, (Uint8)a);
}
}
#define SDL_SetRenderDrawColor uhr::drawColour
#define SDL_RenderCopy uhr::copy
#define SDL_RenderCopyEx uhr::copyEx
#define SDL_RenderCopyExF uhr::copyExF
#define SDL_DestroyTexture uhr::destroy
