// Two screens shown on one: the small wide one (800 x 240 half-wide dots) above, the glass panel under it. For looking at the
// layout of such a machine on a PC (RUSTY_CONSOLE=2), and for a machine with one large screen that wants that layout.
#include "platform.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace platform {
static SDL_Texture* panelPicture = nullptr;
static float shownAt(SDL_Renderer* r) { int w = 800, h = 960; SDL_GetRendererOutputSize(r, &w, &h); return std::max(0.25f, std::min((float)w / 800.0f, (float)h / 960.0f)); }
static bool shownTwice() { return traits().twoScreens; }
static SDL_Texture* made(SDL_Renderer* r, SDL_Texture*& t, int w, int h) {
    if (!t && (t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h))) { SDL_SetRenderTarget(r, t); SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r); }
    return t;
}
// The upper screen is painted into the window itself: a page that paints into a place of its own finds its scale again there.
void screensDone(SDL_Renderer* r) {
    if (!shownTwice()) return;
    SDL_SetRenderTarget(r, nullptr);
    SDL_RenderSetClipRect(r, nullptr);
    SDL_RenderSetViewport(r, nullptr);
    const float k = shownAt(r);
    SDL_RenderSetScale(r, k, k);
    const SDL_Rect low{ 0, 480, 800, 480 }, at{ 80, 480, 640, 480 };
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderFillRect(r, &low);
    if (panelPicture) SDL_RenderCopy(r, panelPicture, nullptr, &at);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
}
void upper(SDL_Renderer* r, float x, float y, float sx, float sy, SDL_Texture* into) {
    if (!shownTwice()) return;
    SDL_SetRenderTarget(r, into);
    int lw = 0, lh = 0;
    if (!into) { SDL_RenderGetLogicalSize(r, &lw, &lh); if (lw) SDL_RenderSetLogicalSize(r, 0, 0); }
    const float k = into ? 1.0f : 2.0f * shownAt(r);
    int tw = 800, th = 480;                                 // of the window, or of `into`
    if (into) SDL_QueryTexture(into, nullptr, nullptr, &tw, &th); else { tw = (int)(400.0f * k); th = (int)(240.0f * k); }
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetClipRect(r, nullptr);
    SDL_RenderSetScale(r, sx * k, sy * k);
    const SDL_Rect view{ (int)std::lround(x / sx), (int)std::lround(y / sy), (int)((float)tw / (sx * k) - x / sx), (int)((float)th / (sy * k) - y / sy) };
    SDL_RenderSetViewport(r, &view);                        // the offset as a view, counted in dots of the page
}
void panel(SDL_Renderer* r) {
    if (!shownTwice()) return;
    SDL_SetRenderTarget(r, made(r, panelPicture, 320, 240));
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_RenderSetViewport(r, nullptr);
    SDL_RenderSetClipRect(r, nullptr);
}
SDL_Texture* smallTarget(SDL_Renderer* r, int w, int h) { return shownTwice() ? SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, w, h) : nullptr; }
bool panelTouch(const SDL_Event& e, int& x, int& y) {
    if (!shownTwice() || e.type != SDL_MOUSEBUTTONDOWN) return false;
    x = e.button.x / 2 - 40; y = e.button.y / 2 - 240;      // of a window that is not resized
    return x >= 0 && x < 320 && y >= 0 && y < 240;
}
}
