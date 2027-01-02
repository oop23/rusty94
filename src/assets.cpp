#include <unordered_map>
#include <cstdlib>
#include "assets.h"
#include "tones.h"
#include "image_file.h"
#include "japanese.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace {
// Colours cut to `most` + 1 levels a channel by the graphics card itself, with plain rectangles: nothing is read back and the processor
// has nothing to do. Multiplied by (m / 255) a channel can only be 0..m, for the picture keeps whole numbers; then it is doubled until it
// is bright again. Every card and console has these two ways of mixing. `add` more levels on top: the way to white.
bool cutOnCard(SDL_Renderer* r, const SDL_Rect* area, int most, int m, int add, bool safe) {
    struct Plain { bool was = uhr::hiColour; Plain() { uhr::hiColour = false; } ~Plain() { uhr::hiColour = was; } } plain;      // these are numbers, not colours: drawColour must not round them
    const auto lay = [&](SDL_BlendMode mode, int c, int a) {
        SDL_SetRenderDrawColor(r, (Uint8)c, (Uint8)c, (Uint8)c, (Uint8)a);
        return SDL_SetRenderDrawBlendMode(r, mode) == 0 && SDL_RenderFillRect(r, area) == 0;
    };
    if (SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_MUL) != 0 || SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_MOD) != 0) return false;
    if (safe) lay(SDL_BLENDMODE_ADD, 2, 255);                // a card that cuts fractions off must not take a level from the art
    lay(SDL_BLENDMODE_MOD, m, 255);
    if (add > 0) lay(SDL_BLENDMODE_ADD, add, 255);
    for (int k = most == 31 ? 3 : 4; k > 0; --k) lay(SDL_BLENDMODE_MUL, 255, 0);      // x 2
    lay(SDL_BLENDMODE_MUL, most == 31 ? 7 : 16, 0);                                    // 248 or 240 up to 255
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    return true;
}
// Drawn by the processor the picture lies in its own memory: there one walk with a table is the cheap way
bool drawnByProcessor(SDL_Renderer* r) {
    static SDL_Renderer* of = nullptr; static bool soft = false;
    if (of != r) { SDL_RendererInfo in{}; of = r; soft = SDL_GetRendererInfo(r, &in) == 0 && (in.flags & SDL_RENDERER_SOFTWARE) && !std::getenv("RUSTY_CARDFADE"); }
    return soft;
}
bool cutByTable(SDL_Renderer* r, const SDL_Rect* area, const uint8_t* to) {
    float sx = 1.0f, sy = 1.0f;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_Rect a{ 0, 0, 0, 0 }, all{ 0, 0, 0, 0 };
    if (SDL_Texture* target = SDL_GetRenderTarget(r)) SDL_QueryTexture(target, nullptr, nullptr, &all.w, &all.h);
    if (area) SDL_IntersectRect(area, &all, &a); else a = all;
    if (a.w <= 0 || a.h <= 0 || sx != 1.0f || sy != 1.0f) return false;
    static std::vector<uint32_t> px;
    static SDL_Texture* tex = nullptr;
    static SDL_Renderer* of = nullptr;
    static int w = 0, h = 0;
    px.resize((size_t)a.w * a.h);
    if (of != r || w != a.w || h != a.h) {
        if (tex && of == r) SDL_DestroyTexture(tex);
        tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, a.w, a.h);
        of = r; w = a.w; h = a.h;
        if (tex) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
    }
    if (!tex || SDL_RenderReadPixels(r, &a, SDL_PIXELFORMAT_ARGB8888, px.data(), a.w * 4) != 0) return false;
    for (uint32_t& c : px) c = 0xFF000000u | (uint32_t)to[c >> 16 & 255] << 16 | (uint32_t)to[c >> 8 & 255] << 8 | to[c & 255];
    return SDL_UpdateTexture(tex, nullptr, px.data(), a.w * 4) == 0 && SDL_RenderCopy(r, tex, nullptr, &a) == 0;
}
}

void fadePalette(SDL_Renderer* r, const SDL_Rect* area, bool west, float amount, bool white) {
    const int most = west ? 31 : 15, steps = west ? 31 : 16, n = std::clamp((int)std::floor(amount * steps + 0.001f), 0, steps);
    if (n == 0) return;
    if (n < steps && hiColorOn()) {
        if (drawnByProcessor(r) || (!west && platform::traits().readsPicture)) {      // Eastern to the last dot as in 1993, where the picture can be read
            uint8_t to[256];
            const int half = west ? steps / 2 : 0;           // 1993 cuts the fraction off; with twice the shades the nearest one is smoother
            for (int i = 0; i < 256; ++i) {
                if (!west && i % 17) {                       // no colour of 1993: a window or a menu of ours, dark ones would go out at once
                    const int v = white ? i + (255 - i) * n / steps : i * (steps - n) / steps;
                    to[i] = (uint8_t)(v >> 3 << 3 | v >> 5);
                    continue;
                }
                int q = (i * most + 127) / 255;
                q = white ? q + ((most - q) * n + half) / steps : (q * (steps - n) + half) / steps;
                to[i] = (uint8_t)(west ? q << 3 | q >> 2 : q * 17);
            }
            if (cutByTable(r, area, to)) return;
        } else {
            const int m = (most * (steps - n) + steps / 2) / steps;
            if (cutOnCard(r, area, most, m, white ? most - m : 0, false)) return;
        }
    }
    const Uint8 full = white ? 255 : 0;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);      // the last step, or a card that cannot: a veil in the same steps
    SDL_SetRenderDrawColor(r, full, full, full, (Uint8)(n * 255 / steps));
    SDL_RenderFillRect(r, area);
}

void colourDepth(SDL_Renderer* r, const SDL_Rect* area) {
    static const bool off = std::getenv("RUSTY_NODEPTH") != nullptr;      // to compare
    if (!hiColorOn() || off) return;
    if (!drawnByProcessor(r)) { cutOnCard(r, area, 31, 31, 0, true); return; }
    uint8_t to[256];
    for (int i = 0; i < 256; ++i) to[i] = hiColor(i);
    cutByTable(r, area, to);
}

int inkStep(float amount) { return std::clamp((int)(amount * (float)INK + 0.06f), 0, INK); }
SDL_Color inkFade(SDL_Color c, int step, bool west) {
    auto one = [&](int v) { v = v * step / INK; return (Uint8)(step >= INK ? v : west ? (v >> 3) << 3 | v >> 5 : (v >> 4) * 17); };
    return { one(c.r), one(c.g), one(c.b), 255 };
}
void inkLevel(SDL_Texture* t, int step, bool west) {
    const SDL_Color c = inkFade({ 255, 255, 255, 255 }, step, west);
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
}

namespace flash {
namespace {
struct Lit { SDL_Texture* step[4] = {}; bool done = false; bool wasPc98 = false; std::vector<uint32_t> px; int next = 1; };
std::unordered_map<SDL_Texture*, Lit> cache;
struct SrcInfo { std::string path; bool silhouette = false; };
std::unordered_map<SDL_Texture*, SrcInfo> srcMap;

void forget(SDL_Texture* t) {
    srcMap.erase(t);
    auto it = cache.find(t);
    if (it == cache.end()) return;
    const Lit l = it->second;
    cache.erase(it);
    for (SDL_Texture* s : l.step) if (s) SDL_DestroyTexture(s);
}

void registerSource(SDL_Texture* t, const std::string& path, bool silhouette) {
    if (t && !path.empty()) srcMap[t] = { path, silhouette };
}

uint32_t pc98GreyColour(uint32_t c) {
    static const uint8_t kPal[16][3] = { {0,0,0}, {10,1,0}, {1,3,5}, {4,5,7}, {8,9,11}, {10,11,13}, {6,2,2}, {7,4,2}, {9,6,4}, {11,8,6}, {12,10,9}, {9,11,2}, {2,7,4}, {0,1,3}, {0,0,0}, {12,13,13} };
    static const uint8_t kGrey[16] = { 0, 8, 9, 6, 12, 6, 2, 3, 4, 5, 6, 11, 10, 4, 14, 15 };
    const int R = (int)(c & 255), G = (int)((c >> 8) & 255), B = (int)((c >> 16) & 255);
    if (R < 6 && G < 6 && B < 6) return c;
    int best = 1 << 30, at = 0;
    for (int k = 1; k < 16; ++k) {
        if (k == 14) continue;
        const int dr = R - kPal[k][0] * 17, dg = G - kPal[k][1] * 17, db = B - kPal[k][2] * 17;
        const int d = dr * dr + dg * dg + db * db;
        if (d < best) { best = d; at = k; }
    }
    const uint32_t g = (uint32_t)kGrey[at] * 17u;
    return (c & 0xFF000000u) | (g << 16) | (g << 8) | g;
}

// one colour of a palette under a strike of strength 1..3
uint32_t litColour(uint32_t c, int step) {
    static const int kStorm[6][3] = { { 8, 10, 22 }, { 24, 40, 60 }, { 58, 92, 108 }, { 110, 150, 156 }, { 184, 214, 208 }, { 240, 248, 232 } };
    static const int kGain[4] = { 100, 114, 138, 168 }, kLean[4] = { 0, 20, 40, 58 };     // per cent
    int v[3] = { (int)(c & 255), (int)(c >> 8 & 255), (int)(c >> 16 & 255) };
    if (std::max({ v[0], v[1], v[2] }) <= 26) return c;
    const int l = std::min(255, (v[0] * 3 + v[1] * 6 + v[2]) * kGain[step] / 1000), k = std::min(4, l / 51), f = l - k * 51;
    uint32_t out = c & 0xFF000000u;
    for (int i = 0; i < 3; ++i) {
        const int storm = kStorm[k][i] + (kStorm[k + 1][i] - kStorm[k][i]) * f / 51, own = std::min(255, v[i] * kGain[step] / 100);
        const int q = std::clamp(own + (storm - own) * kLean[step] / 100, 0, 255) >> 3;
        out |= (uint32_t)(q << 3 | q >> 2) << (8 * i);
    }
    return out;
}
}

void stale(SDL_Texture* t) { if (const auto it = cache.find(t); it != cache.end()) { it->second.done = false; it->second.px.clear(); for (SDL_Texture*& s : it->second.step) if (s) { SDL_DestroyTexture(s); s = nullptr; } } }
uint32_t pc98Grey(uint32_t c) { return pc98GreyColour(c); }
bool sheetOf(SDL_Texture* t, std::vector<uint32_t>& px) {
    auto it = srcMap.find(t);
    ImageFile im;
    if (it == srcMap.end() || !loadImage(it->second.path, im)) return false;
    tones::fix(it->second.path, im);
    px.resize((size_t)im.w * im.h);
    std::memcpy(px.data(), im.px.data(), px.size() * 4);
    if (it->second.silhouette) for (uint32_t& c : px) c = (c & 0xFF000000u) | 0x00FFFFFFu;
    return true;
}

// Where the picture cannot be read back: the sheet itself is read, from the card if that is cheap, else from its file; one
// step of one sheet for every picture drawn, so that it never stops.
static void prepareStep(SDL_Renderer* r, SDL_Texture* t, Lit& lit) {
    int w = 0, h = 0;
    SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
    if (lit.done || lit.px.empty()) {
        lit.done = false; lit.next = 1; lit.wasPc98 = pc98Mode;
        if ((!platform::pictureBack(t, lit.px) && !sheetOf(t, lit.px)) || lit.px.size() != (size_t)w * h) { lit.done = true; lit.px.clear(); return; }
        if (!lean::on) return;
    }
    const int s = lit.next++;
    if (s >= (lit.wasPc98 ? 1 : 3)) lit.done = true;
    std::vector<uint32_t> out(lit.px.size());
    static uint32_t from[1024], to[1024];      // colours worked out already
    std::memset(from, 0, sizeof from); std::memset(to, 0, sizeof to);
    for (size_t i = 0; i < out.size(); ++i) {
        const uint32_t c = lit.px[i];
        if (!(c >> 24)) continue;
        const uint32_t k = (c >> 3 ^ c >> 9 ^ c >> 14 ^ c >> 27) & 1023u;
        if (from[k] != c) { from[k] = c; to[k] = lit.wasPc98 ? pc98GreyColour(c) : litColour(c, s); }
        out[i] = to[k];
    }
    if (lit.done) { lit.px.clear(); lit.px.shrink_to_fit(); }
    if (!(lit.step[s] = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h))) return;
    SDL_UpdateTexture(lit.step[s], nullptr, out.data(), w * 4);
    SDL_SetTextureBlendMode(lit.step[s], SDL_BLENDMODE_BLEND);
}

void prepare(SDL_Renderer* r) {
    uhr::onDestroy = forget;
    for (auto& [t, lit] : cache) {
        if (lit.done && lit.wasPc98 == pc98Mode) continue;
        if (lit.done) {
            for (SDL_Texture*& s : lit.step) { if (s) { SDL_DestroyTexture(s); s = nullptr; } }
        }
        if (!platform::traits().readsPicture) { prepareStep(r, t, lit); return; }
        lit.done = true;
        lit.wasPc98 = pc98Mode;
        int w = 0, h = 0;
        SDL_QueryTexture(t, nullptr, nullptr, &w, &h);
        std::vector<uint32_t> px, out;
        bool ok = false;
        {
            SDL_Texture* rt = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, w, h);
            if (!rt) return;
            SDL_Texture* prev = SDL_GetRenderTarget(r);
            SDL_BlendMode bm = SDL_BLENDMODE_BLEND;
            Uint8 m[4] = { 255, 255, 255, 255 };
            SDL_GetTextureBlendMode(t, &bm); SDL_GetTextureColorMod(t, &m[0], &m[1], &m[2]); SDL_GetTextureAlphaMod(t, &m[3]);
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_NONE); SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255);
            px.resize((size_t)w * h);
            SDL_SetRenderTarget(r, rt);
            (SDL_RenderCopy)(r, t, nullptr, nullptr);
            ok = SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ABGR8888, px.data(), w * 4) == 0;
            SDL_SetRenderTarget(r, prev);
            SDL_SetTextureBlendMode(t, bm); SDL_SetTextureColorMod(t, m[0], m[1], m[2]); SDL_SetTextureAlphaMod(t, m[3]);
            SDL_DestroyTexture(rt);
            if (!ok) return;
        }
        out.resize((size_t)w * h);
        for (int s = 1; s <= 3; ++s) {
            uint32_t last = 0, to = 0;
            for (size_t i = 0; i < px.size(); ++i) {
                if (px[i] != last) { last = px[i]; to = last >> 24 ? litColour(last, s) : 0; }
                out[i] = to;
            }
            if (!(lit.step[s] = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w, h))) return;
            SDL_UpdateTexture(lit.step[s], nullptr, out.data(), w * 4);
            SDL_SetTextureBlendMode(lit.step[s], SDL_BLENDMODE_BLEND);
        }
        return;
    }
}

void copy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect& dst, int step, double ang, SDL_RendererFlip flip) {
    if (!armed || !t) return;
    SDL_Rect q;
    t = uhr::pick(t, src, q);
    const int slot = (pc98Mode && step > 0) ? 1 : std::clamp(step, 0, 3);
    SDL_Texture* l = cache[t].step[slot];
    if (!l) return;
    Uint8 a = 255, cr = 255, cg = 255, cb = 255;
    SDL_GetTextureAlphaMod(t, &a); SDL_SetTextureAlphaMod(l, a);
    SDL_GetTextureColorMod(t, &cr, &cg, &cb); SDL_SetTextureColorMod(l, cr, cg, cb);
    if (platform::swapLast(t, l, dst)) return;               // the same shape in lighter colours
    SDL_RenderCopyExF(r, l, src, &dst, ang, nullptr, flip);
}
}

void SpriteBank::draw(SDL_Renderer* r, bool western, int frame, int dx, int dy, bool flipX,
                      uint8_t modR, uint8_t modG, uint8_t modB, uint8_t alpha) const {
    if (frame < 0 || frame >= (int)frames.size()) return;
    SDL_Texture* t = tex(western);
    if (!t) return;
    const SpriteRect& sr = frames[frame];
    SDL_Rect src{ sr.x, sr.y, sr.w, sr.h };
    SDL_Rect dst{ dx, dy, sr.w, sr.h };
    SDL_SetTextureColorMod(t, modR, modG, modB);
    SDL_SetTextureAlphaMod(t, alpha);
    const bool turn = byCard(western, alpha);
    if (turn) platform::traits().turnColours(r, true);
    SDL_RenderCopyEx(r, t, &src, &dst, 0.0, nullptr, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    if (turn) platform::traits().turnColours(r, false);
    else flash::copy(r, t, &src, &dst, flash::sprites, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    if (modR != 255 || modG != 255 || modB != 255) SDL_SetTextureColorMod(t, 255, 255, 255);
    if (alpha != 255) SDL_SetTextureAlphaMod(t, 255);
}

void SpriteBank::drawSilhouette(SDL_Renderer* r, bool western, int frame, int dx, int dy,
                                uint8_t cr, uint8_t cg, uint8_t cb, bool flipX) const {
    if (frame < 0 || frame >= (int)frames.size()) return;
    SDL_Texture* t = sil(western);
    if (!t) return;
    const SpriteRect& sr = frames[frame];
    SDL_Rect src{ sr.x, sr.y, sr.w, sr.h };
    SDL_Rect dst{ dx, dy, sr.w, sr.h };
    SDL_SetTextureColorMod(t, cr, cg, cb);
    SDL_RenderCopyEx(r, t, &src, &dst, 0.0, nullptr, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void SpriteBank::drawSilhouetteEx(SDL_Renderer* r, bool western, int frame, float centerX, float centerY,
                                  float scale, double angleDeg, bool flipX, uint8_t cr, uint8_t cg, uint8_t cb) const {
    if (frame < 0 || frame >= (int)frames.size()) return;
    SDL_Texture* t = sil(western);
    if (!t) return;
    const SpriteRect& sr = frames[frame];
    SDL_Rect src{ sr.x, sr.y, sr.w, sr.h };
    const float fw = std::max(1.0f, sr.w * scale) + 0.25f, fh = std::max(1.0f, sr.h * scale) + 0.25f;
    const SDL_FRect fd{ centerX - fw * 0.5f, centerY - fh * 0.5f, fw, fh };
    SDL_SetTextureColorMod(t, cr, cg, cb);
    SDL_RenderCopyExF(r, t, &src, &fd, angleDeg, nullptr, flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
}

void SpriteBank::drawEx(SDL_Renderer* r, bool western, int frame, float centerX, float centerY,
                        float scaleX, float scaleY, double angleDeg, bool flipX,
                        uint8_t modR, uint8_t modG, uint8_t modB, uint8_t alpha, bool additive) const {
    if (frame < 0 || frame >= (int)frames.size()) return;
    SDL_Texture* t = tex(western);
    if (!t) return;
    if (additive && uhr::on) {      // Ultra-HiRez keeps to its palettes: a faint copy that only adds light is left out, a full one is laid on plainly
        if (alpha < 150) return;
        additive = false;
        alpha = 255;
    }
    const SpriteRect& sr = frames[frame];
    int dw = std::max(1, (int)(sr.w * scaleX));
    int dh = std::max(1, (int)(sr.h * scaleY));
    SDL_Rect src{ sr.x, sr.y, sr.w, sr.h };
    SDL_Rect dst{ (int)(centerX - dw * 0.5f), (int)(centerY - dh * 0.5f), dw, dh };
    if (additive) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD);
    SDL_SetTextureColorMod(t, modR, modG, modB);
    SDL_SetTextureAlphaMod(t, alpha);
    const SDL_RendererFlip flip = flipX ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE;
    const bool turn = !additive && byCard(western, alpha);
    if (turn) platform::traits().turnColours(r, true);
    if (scaleX == 1.0f && scaleY == 1.0f && angleDeg == 0.0) {
        SDL_RenderCopyEx(r, t, &src, &dst, 0.0, nullptr, flip);
        if (!additive) flash::copy(r, t, &src, &dst, flash::sprites, flip);
    } else {   // whole numbers would open a gap of one pixel between the parts of a boss that turns or breathes as one body
        const float fw = std::max(1.0f, sr.w * scaleX) + 0.25f, fh = std::max(1.0f, sr.h * scaleY) + 0.25f;
        const SDL_FRect fd{ centerX - fw * 0.5f, centerY - fh * 0.5f, fw, fh };
        SDL_RenderCopyExF(r, t, &src, &fd, angleDeg, nullptr, flip);
        if (!additive) flash::copy(r, t, &src, fd, flash::sprites, angleDeg, flip);
    }
    if (turn) platform::traits().turnColours(r, false);
    if (additive) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    if (modR != 255 || modG != 255 || modB != 255) SDL_SetTextureColorMod(t, 255, 255, 255);
    if (alpha != 255) SDL_SetTextureAlphaMod(t, 255);
}

// Rotation with bilinear filtering and a sub-pixel centre: a pixel-art sprite turned far with nearest sampling breaks
// up (the West pendulum blade); the filter is restored afterwards.
void SpriteBank::drawRotSmooth(SDL_Renderer* r, bool western, int frame, float centerX, float centerY, double angleDeg, float scaleY) const {
    if (frame < 0 || frame >= (int)frames.size()) return;
    SDL_Texture* t = tex(western);
    if (!t) return;
    const SpriteRect& sr = frames[frame];
    SDL_ScaleMode old = SDL_ScaleModeNearest;
    SDL_GetTextureScaleMode(t, &old);
    SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    SDL_Rect src{ sr.x, sr.y, sr.w, sr.h };
    SDL_FRect dst{ centerX - sr.w * 0.5f, centerY - sr.h * scaleY * 0.5f, (float)sr.w, sr.h * scaleY };
    SDL_RenderCopyExF(r, t, &src, &dst, angleDeg, nullptr, SDL_FLIP_NONE);
    SDL_SetTextureScaleMode(t, old);
}

uint8_t StageMap::tileAt(int tx, int ty) const {
    if (tx < 0 || ty < 0 || tx >= width || ty >= height) return 0;
    return tiles[ty * width + tx];
}

uint8_t StageMap::flagAt(int tx, int ty) const {
    if (tx < 0 || ty < 0 || tx >= width || ty >= height) return 0;
    return flags[ty * width + tx];
}

bool StageMap::isPixelSolid(float wx, float wy) const {
    if (wy < 0.0f) return false;
    int ix = (int)std::floor(wx);
    int iy = (int)std::floor(wy);
    int tx = ix >> 5;  // / 32
    int ty = iy >> 4;  // / 16
    if (tx < 0 || tx >= width || ty < 0 || ty >= height) return false;

    uint8_t l2 = flags[ty * width + tx];
    uint8_t low = l2 & 0x0F;
    if (low == 0) return false;      // 0x00, 0x10, 0x20, 0x40, 0x50, 0x80, 0x90, 0xC0 -> NON-SOLID!
    if (low == 0x0F) return true;    // 0x0F, 0x4F, 0x8F -> full 32x16 solid

    int rightHalf  = (ix >> 4) & 1;  // 0 = lx 0..15, 1 = lx 16..31
    int bottomHalf = (iy >> 3) & 1;  // 0 = ly 0..7,  1 = ly 8..15
    uint8_t mask = bottomHalf ? (rightHalf ? 0x01 : 0x02)
                              : (rightHalf ? 0x04 : 0x08);
    return (low & mask) != 0;
}

bool StageMap::isSolid(int tx, int ty) const {
    if (ty >= height) return true;
    if (ty < 0 || tx < 0 || tx >= width) return false;
    return (flagAt(tx, ty) & 0x0F) == 0x0F;
}

bool StageMap::isPlatformTrack(int tx, int ty) const {
    return (flagAt(tx, ty) & 0x10) != 0;
}

bool StageMap::isLadder(int tx, int ty) const {
    return (flagAt(tx, ty) & 0x20) != 0;
}

bool StageMap::isForeground(int tx, int ty) const {
    return (flagAt(tx, ty) & 0x40) != 0;
}

bool StageMap::isHazard(int tx, int ty) const {
    return (flagAt(tx, ty) & 0x80) != 0;
}

std::vector<uint32_t> BitmapFont::decodeUtf8(const std::string& s) {
    std::vector<uint32_t> out;
    size_t i = 0;
    while (i < s.size()) {
        uint8_t c = static_cast<uint8_t>(s[i]);
        if (c < 0x80) {
            out.push_back(c);
            i += 1;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < s.size()) {
            uint32_t cp = ((c & 0x1F) << 6) | (static_cast<uint8_t>(s[i + 1]) & 0x3F);
            out.push_back(cp);
            i += 2;
        } else if ((c & 0xF0) == 0xE0 && i + 2 < s.size()) {
            uint32_t cp = ((c & 0x0F) << 12) | ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 2]) & 0x3F);
            out.push_back(cp);
            i += 3;
        } else if ((c & 0xF8) == 0xF0 && i + 3 < s.size()) {
            uint32_t cp = ((c & 0x07) << 18) | ((static_cast<uint8_t>(s[i + 1]) & 0x3F) << 12) |
                          ((static_cast<uint8_t>(s[i + 2]) & 0x3F) << 6) |
                          (static_cast<uint8_t>(s[i + 3]) & 0x3F);
            out.push_back(cp);
            i += 4;
        } else {
            out.push_back('?');
            i += 1;
        }
    }
    return out;
}

bool BitmapFont::load(SDL_Renderer* r, const std::string& rgbaPath, const std::string& charsPath) {
    std::ifstream cf(gamedir::at(charsPath), std::ios::binary);
    if (!cf) return false;
    std::string content((std::istreambuf_iterator<char>(cf)), std::istreambuf_iterator<char>());
    auto cps = decodeUtf8(content);
    glyphMap_.clear();
    for (int i = 0; i < (int)cps.size(); ++i) {
        glyphMap_[cps[i]] = i;
    }

    ImageFile im;
    if (!loadImage(rgbaPath, im)) return false;
    const uint32_t w = im.w, h = im.h;
    std::vector<uint8_t>& pixels = im.px;
    tex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)w, (int)h);
    if (!tex_) return false;
    SDL_SetTextureBlendMode(tex_, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(tex_, nullptr, pixels.data(), (int)w * 4);
    if (!signTex_) {      // buttons drawn as little pictures, for a machine that has them (U+E000 and on, 14 x 14)
        std::vector<uint32_t> px;
        if (const int n = platform::buttonSheet(px); n > 0) {
            signTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 14 * n, 14);
            if (signTex_) { SDL_SetTextureBlendMode(signTex_, SDL_BLENDMODE_BLEND); SDL_UpdateTexture(signTex_, nullptr, px.data(), 14 * n * 4); }
        }
    }
    return true;
}

bool BitmapFont::loadWest(SDL_Renderer* r, const std::string& rgbaPath) {
    ImageFile im;
    if (!loadImage(rgbaPath, im)) return false;
    const uint32_t w = im.w, h = im.h;
    std::vector<uint8_t>& px = im.px;
    westTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)w, (int)h);
    if (!westTex_) return false;
    SDL_SetTextureBlendMode(westTex_, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(westTex_, nullptr, px.data(), (int)w * 4);
    westSheetH_ = (int)h / 4;
    return true;
}

// The three tones of a letter, 15-bit like a console's palette: light on top, the text's own colour, a deeper and shifted
// one at the foot (warm colours go to orange, the others to blue).
static void fontRamp(SDL_Color c, SDL_Color out[3]) {
    const int hi = std::max({c.r, c.g, c.b}), lo = std::min({c.r, c.g, c.b});
    auto q = [&](int r, int g, int b) { return SDL_Color{ (Uint8)(std::clamp(r, 0, 255) & 0xF8), (Uint8)(std::clamp(g, 0, 255) & 0xF8), (Uint8)(std::clamp(b, 0, 255) & 0xF8), c.a }; };
    out[0] = q(c.r + (hi - c.r) / 2 + (255 - hi) / 2, c.g + (hi - c.g) / 2 + (255 - hi) / 2, c.b + (hi - c.b) / 2 + (255 - hi) / 2);
    if (hi - lo < 40) {   // white and grey: silver blue
        out[1] = q(hi * 200 / 255, hi * 212 / 255, hi * 248 / 255);
        out[2] = q(hi * 128 / 255, hi * 144 / 255, hi * 216 / 255);
    } else {
        out[1] = q(c.r, c.g, c.b);
        out[2] = c.r > c.b ? q(c.r * 82 / 100, c.g * 56 / 100, c.b * 50 / 100) : q(c.r * 52 / 100, c.g * 60 / 100, c.b * 84 / 100);
    }
}

bool BitmapFont::loadJapanese(SDL_Renderer* r, const std::string& rgbaPath, const std::string& charsPath) {
    std::ifstream cf(gamedir::at(charsPath), std::ios::binary);
    const std::string content((std::istreambuf_iterator<char>(cf)), std::istreambuf_iterator<char>());
    ImageFile im;
    if (content.empty() || !loadImage(rgbaPath, im)) return false;
    jaMap_.clear();
    int n = 0;
    for (uint32_t cp : decodeUtf8(content)) jaMap_[cp] = n++;
    jaTex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)im.w, (int)im.h);
    if (!jaTex_) return false;
    SDL_SetTextureBlendMode(jaTex_, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(jaTex_, nullptr, im.px.data(), (int)im.w * 4);
    jaSheetH_ = (int)im.h / 2;
    return true;
}

// Two sheets one over the other, 36 letters in a row: the shadow, the ink. The three bands of tone are cut out of the ink here.
bool BitmapFont::jaCell(uint32_t cp, int sheet, SDL_Rect& src) const {
    static const int from[5] = { 0, 0, 5, 9, 14 };
    const auto j = jaMap_.find(cp);
    if (!jaTex_ || j == jaMap_.end()) return false;
    src = { j->second % 36 * 14, (sheet ? jaSheetH_ : 0) + j->second / 36 * 14, 14, 14 };
    if (sheet) { src.y += from[sheet]; src.h = from[sheet + 1] - from[sheet]; }
    return true;
}

void BitmapFont::drawPlain(SDL_Renderer* r, const std::string& utf8, int x, int y, SDL_Color flat, int scale) const {
    const auto cps = decodeUtf8(utf8);
    for (SDL_Texture* t : { westTex_, jaTex_ }) if (t) { SDL_SetTextureColorMod(t, flat.r, flat.g, flat.b); SDL_SetTextureAlphaMod(t, 255); }
    for (uint32_t cp : cps) {
        for (int s = 1; s < 4; ++s) {
            SDL_Rect src;
            if (const auto it = glyphMap_.find(cp); it != glyphMap_.end()) {
                if (cp == ' ' || !westTex_) break;
                src = { it->second % cols_ * cellW_, s * westSheetH_ + it->second / cols_ * cellH_, cellW_, cellH_ };
                const SDL_Rect dst{ x, y, src.w * scale, src.h * scale };
                SDL_RenderCopy(r, westTex_, &src, &dst);
            } else if (jaCell(cp, s, src)) {
                const SDL_Rect dst{ x, y + src.y % 14 * scale, src.w * scale, src.h * scale };
                SDL_RenderCopy(r, jaTex_, &src, &dst);
            } else break;
        }
        x += stepOf(cp, scale);
    }
}

void BitmapFont::destroy() {
    if (jaTex_) { SDL_DestroyTexture(jaTex_); jaTex_ = nullptr; }
    if (signTex_) { SDL_DestroyTexture(signTex_); signTex_ = nullptr; }
    if (westTex_) { SDL_DestroyTexture(westTex_); westTex_ = nullptr; }
    if (tex_) { SDL_DestroyTexture(tex_); tex_ = nullptr; }
}

static bool isSign(uint32_t cp) { return cp >= 0xE000 && cp < 0xE040; }    // a button drawn as a picture

int BitmapFont::measureWidth(const std::string& utf8, int scale) const {
    int w = 0;
    for (uint32_t cp : decodeUtf8(ja::say(utf8))) w += stepOf(cp, scale);
    return w;
}
int BitmapFont::stepOf(uint32_t cp, int scale) const { return (isSign(cp) ? 15 : ja::wide(cp) ? 12 : 8) * scale; }

bool CardFont::load(SDL_Renderer* r, const std::string& rgbaPath, const std::string& metaPath) {
    std::ifstream mf(gamedir::at(metaPath));
    if (!mf) return false;
    std::string tag;
    while (mf >> tag) {
        if (tag == "H") mf >> ascent_ >> lineH_;
        else if (tag == "G") {
            uint32_t cp = 0; Glyph g;
            mf >> cp >> g.x >> g.y >> g.w >> g.h >> g.xoff >> g.yoff >> g.adv;
            glyphs_[cp] = g;
        } else if (tag == "K") {
            uint32_t a = 0, b = 0; int k = 0;
            mf >> a >> b >> k;
            kern_[((uint64_t)a << 32) | b] = k;
        } else break;
    }
    ImageFile im;
    if (!loadImage(rgbaPath, im)) return false;
    const uint32_t w = im.w, h = im.h;
    std::vector<uint8_t>& pixels = im.px;
    tex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)w, (int)h);
    if (!tex_) return false;
    SDL_SetTextureBlendMode(tex_, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(tex_, nullptr, pixels.data(), (int)w * 4);
    if (platform::traits().shrinksPictures) setScaleMode(SDL_ScaleModeLinear);      // thin strokes must not fall between the lines of the screen
    return true;
}

// The words and the letters come only when somebody asks for Japanese: two megabytes a small console needs elsewhere.
void Assets::speakJapanese(SDL_Renderer* r, const std::string& baseDir, bool on) {
    ja::on = on;
    if (!on || CardFont::japanese) return;
    CardFont::japanese = &font;                                  // one try, whatever comes of it
    if (!ja::load(baseDir + "/scripts/ja.tsv")) return;
    font.loadJapanese(r, baseDir + "/font_ja.rgba", baseDir + "/meta/font_ja.txt");
    cardsJa.load(r, baseDir + "/cards_ja.rgba", baseDir + "/meta/cards_ja.txt");
    bookJa.load(r, baseDir + "/book_ja.rgba", baseDir + "/meta/book_ja.txt");
}

void CardFont::destroy() {
    if (tex_) SDL_DestroyTexture(tex_);
    tex_ = nullptr;
}

bool CardFont::has(const std::string& utf8) const { return glyphs_.count(BitmapFont::decodeUtf8Public(utf8)[0]) != 0; }

int CardFont::measureWidth(const std::string& en) const {
    const std::string& utf8 = ja::say(en);
    if (brush && ja::written(utf8)) return brush->measureWidth(utf8);
    if (japanese && ja::written(utf8) && !has(utf8)) return japanese->measureWidth(utf8);
    auto cps = BitmapFont::decodeUtf8Public(utf8);
    int w = 0;
    for (size_t i = 0; i < cps.size(); ++i) {
        auto it = glyphs_.find(cps[i]);
        if (it != glyphs_.end()) w += it->second.adv;
        if (i + 1 < cps.size()) {
            auto k = kern_.find(((uint64_t)cps[i] << 32) | cps[i + 1]);
            if (k != kern_.end()) w += k->second;
        }
    }
    return w;
}

void CardFont::inkSpan(const std::string& en, int& left, int& right) const {
    const std::string& utf8 = ja::say(en);
    if (japanese && ja::written(utf8) && !has(utf8)) { left = 0; right = japanese->measureWidth(utf8); return; }
    auto cps = BitmapFont::decodeUtf8Public(utf8);
    int pen = 0;
    left = 1 << 20; right = -(1 << 20);
    for (size_t i = 0; i < cps.size(); ++i) {
        auto it = glyphs_.find(cps[i]);
        if (it != glyphs_.end()) {
            const Glyph& g = it->second;
            if (g.w > 0) { left = std::min(left, pen + g.xoff); right = std::max(right, pen + g.xoff + g.w); }
            pen += g.adv;
        }
        if (i + 1 < cps.size()) {
            auto k = kern_.find(((uint64_t)cps[i] << 32) | cps[i + 1]);
            if (k != kern_.end()) pen += k->second;
        }
    }
    if (right < left) left = right = 0;
}

void CardFont::drawText(SDL_Renderer* r, const std::string& en, int x, int baseline, SDL_Color color, Align align, int track) const {
    const std::string& utf8 = ja::say(en);
    if (brush && ja::written(utf8)) { brush->drawText(r, utf8, x, baseline, color, align, track); return; }
    if (japanese && ja::written(utf8) && !has(utf8)) {
        const int step = inkStep((float)color.a / 255.0f), w = align == LEFT ? 0 : japanese->measureWidth(utf8);
        if (step) japanese->drawPlain(r, utf8, x - (align == CENTER ? w / 2 : w), baseline - 11, step < INK ? inkFade(color, step, hiColorOn()) : color);
        return;
    }
    const int step = inkStep((float)color.a / 255.0f);
    if (!tex_ || step == 0) return;
    if (step < INK) color = inkFade(color, step, hiColorOn());
    color.a = 255;
    auto cps = BitmapFont::decodeUtf8Public(utf8);
    int pen = x;
    if (align != LEFT) { int w = measureWidth(utf8); pen -= (align == CENTER) ? w / 2 : w; }
    SDL_SetTextureColorMod(tex_, color.r, color.g, color.b);
    SDL_SetTextureAlphaMod(tex_, color.a);
    for (size_t i = 0; i < cps.size(); ++i) {
        auto it = glyphs_.find(cps[i]);
        if (it == glyphs_.end()) continue;
        const Glyph& g = it->second;
        if (g.w > 0) {
            SDL_Rect src{ g.x, g.y, g.w, g.h }, dst{ pen + g.xoff, baseline + g.yoff, g.w, g.h };
            SDL_RenderCopy(r, tex_, &src, &dst);
        }
        pen += g.adv + (cps[i] < 0xE000 ? track : 0);
        if (i + 1 < cps.size()) {
            auto k = kern_.find(((uint64_t)cps[i] << 32) | cps[i + 1]);
            if (k != kern_.end()) pen += k->second;
        }
    }
    SDL_SetTextureColorMod(tex_, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex_, 255);
}

void BitmapFont::drawText(SDL_Renderer* r, const std::string& en, int x, int y,
                          SDL_Color color, int scale, bool centered) const {
    if (!tex_) return;
    const std::string utf8 = ja::say(en);
    static const char* const lw = std::getenv("RUSTY_LOG_WIDE");      // test: words that leave the picture (2: every line)
    const auto tell = [&](int left, int w, int room) {
        static std::set<std::string> told;
        if ((*lw == '2' || left < 0 || left + w > room) && told.insert(utf8).second) { std::printf("[wide] %d..%d of %d: %s\n", left, left + w, room, utf8.c_str()); std::fflush(stdout); }
    };
    if (const TrueDots dots{ r, *this }) {      // a line of a shrunk page: whole letters round the middle of its place, kept on the screen
        const int k = std::max(1, (int)std::lround(0.6f * (float)scale)), w = measureWidth(utf8, k), half = centered ? w / 2 : 0;
        const int left = std::clamp(TrueDots::SIDE + (int)std::lround(0.6f * (float)x) - half, 2, std::max(2, TrueDots::W - 2 - w));
        if (lw) tell(left, w, TrueDots::W);
        drawText(r, utf8, left, (int)std::lround(0.6f * ((float)y + 7.0f * (float)scale)) - 7 * k, color, k, false);
        return;
    }
    if (lw) { SDL_Rect v; SDL_RenderGetViewport(r, &v); const int w = measureWidth(utf8, scale); tell(centered ? x - w / 2 : x, w, v.w); }
    // alpha of a letter is a step of its palette, never glass: the tones are made from the whole colour, then each goes down by its share
    const int step = glass ? INK : inkStep((float)color.a / 255.0f);
    if (step == 0) return;
    if (!glass) color.a = 255;
    auto low = [&](SDL_Color c) { if (step == INK) return c; return inkFade(c, step, west); };
    auto cps = decodeUtf8(utf8);
    int advance = 8 * scale;
    int totalW = 0;
    for (uint32_t cp : cps) totalW += stepOf(cp, scale);
    int startX = centered ? x - totalW / 2 : x;
    auto drawSigns = [&]() {
        if (!signTex_) return;
        SDL_SetTextureAlphaMod(signTex_, color.a);
        int pen = startX;
        for (uint32_t cp : cps) {
            if (isSign(cp)) {
                int ic = (int)(cp - 0xE000);
                SDL_Rect src{ ic * 14, 0, 14, 14 };
                const SDL_Rect sh{ pen + scale, y + scale, 14 * scale, 14 * scale }, dst{ pen, y, 14 * scale, 14 * scale };
                SDL_SetTextureColorMod(signTex_, 12, 8, 20);
                SDL_RenderCopy(r, signTex_, &src, &sh);
                inkLevel(signTex_, step, west);
                SDL_RenderCopy(r, signTex_, &src, &dst);
                SDL_SetTextureColorMod(signTex_, 255, 255, 255);
                pen += 15 * scale;
            } else {
                pen += stepOf(cp, scale);
            }
        }
        SDL_SetTextureAlphaMod(signTex_, 255);
    };
    if (westTex_) {
        SDL_Color tone[4] = { {12, 8, 20, color.a} };   // the old font's shadow
        if (west) fontRamp(color, tone + 1);
        else tone[1] = tone[2] = tone[3] = color;   // PC-98: one flat colour
        for (SDL_Color& c : tone) c = low(c);
        SDL_SetTextureAlphaMod(westTex_, color.a);
        if (jaTex_) SDL_SetTextureAlphaMod(jaTex_, color.a);
        for (int s = 0; s < 4; ++s) {
            SDL_SetTextureColorMod(westTex_, tone[s].r, tone[s].g, tone[s].b);
            if (jaTex_) SDL_SetTextureColorMod(jaTex_, tone[s].r, tone[s].g, tone[s].b);
            int pen = startX;
            for (size_t i = 0; i < cps.size(); ++i) {
                if (isSign(cps[i])) { pen += 15 * scale; continue; }
                auto it = glyphMap_.find(cps[i]);
                if (it != glyphMap_.end() && cps[i] != ' ') {
                    SDL_Rect src{ (it->second % cols_) * cellW_, s * westSheetH_ + (it->second / cols_) * cellH_, cellW_, cellH_ };
                    const SDL_Rect dst{ pen, y, cellW_ * scale, cellH_ * scale };
                    SDL_RenderCopy(r, westTex_, &src, &dst);
                } else if (SDL_Rect src; it == glyphMap_.end() && jaCell(cps[i], s, src)) {
                    const SDL_Rect dst{ pen, y + src.y % 14 * scale, 14 * scale, src.h * scale };
                    SDL_RenderCopy(r, jaTex_, &src, &dst);
                }
                pen += stepOf(cps[i], scale);
            }
        }
        drawSigns();
        return;
    }
    const SDL_Color flat = low(color);
    SDL_SetTextureColorMod(tex_, flat.r, flat.g, flat.b);
    SDL_SetTextureAlphaMod(tex_, color.a);
    int pen = startX;
    for (size_t i = 0; i < cps.size(); ++i) {
        if (isSign(cps[i])) { pen += 15 * scale; continue; }
        auto it = glyphMap_.find(cps[i]);
        if (it == glyphMap_.end()) it = glyphMap_.find(' ');
        if (it != glyphMap_.end()) {
            int idx = it->second;
            SDL_Rect src{ (idx % cols_) * cellW_, (idx / cols_) * cellH_, cellW_, cellH_ };
            const SDL_Rect dst{ pen, y, cellW_ * scale, cellH_ * scale };
            SDL_RenderCopy(r, tex_, &src, &dst);
        }
        pen += advance;
    }
    SDL_SetTextureColorMod(tex_, 255, 255, 255);
    SDL_SetTextureAlphaMod(tex_, 255);
    drawSigns();
}

int BitmapFont::utf8Length(const std::string& s) {
    int n = 0;
    for (unsigned char c : s) if ((c & 0xC0) != 0x80) ++n;
    return n;
}

// The lines of a text no wider than this. drawWrapped lays out the whole of it first, so that a typewriter never moves a word.
std::vector<std::string> BitmapFont::wrap(const std::string& en, int maxWidth, int scale) const {
    const std::string utf8 = ja::say(en);
    if (ja::written(utf8)) {                    // Japanese has no blanks between words: a line ends anywhere, only marks keep to their letter
        std::vector<std::string> out(1);
        const std::vector<uint32_t> cps = decodeUtf8(utf8);
        std::vector<std::string> one;
        for (size_t i = 0; i < utf8.size();) { size_t j = i + 1; while (j < utf8.size() && ((unsigned char)utf8[j] & 0xC0) == 0x80) ++j; one.push_back(utf8.substr(i, j - i)); i = j; }
        size_t from = 0; int w = 0;
        for (size_t i = 0; i < cps.size() && i < one.size(); ++i) {
            const int step = stepOf(cps[i], scale);
            if (w + step > maxWidth && i > from) {
                size_t cut = i;
                const auto latin = [&](size_t k) { return cps[k] > ' ' && cps[k] < 0x250; };
                while (cut > from + 1 && (ja::notFirst(cps[cut]) || ja::notLast(cps[cut - 1]) || (latin(cut) && latin(cut - 1)))) --cut;
                if (cut <= from + 1) cut = i;
                std::string line; for (size_t k = from; k < cut; ++k) line += one[k];
                out.back() = line; out.emplace_back();
                from = cut; w = 0;
                while (from < i && (cps[from] == ' ' || cps[from] == 0x3000)) ++from;
                for (size_t k = from; k < i; ++k) w += stepOf(cps[k], scale);
                if (from == i && (cps[i] == ' ' || cps[i] == 0x3000)) { from = i + 1; continue; }
            }
            w += step;
        }
        for (size_t k = from; k < one.size(); ++k) out.back() += one[k];
        if (out.back().empty() && out.size() > 1) out.pop_back();
        return out;
    }
    std::istringstream iss(utf8);
    std::string word, line;
    std::vector<std::string> lines;
    while (iss >> word) {
        const std::string trial = line.empty() ? word : (line + " " + word);
        if (measureWidth(trial, scale) > maxWidth && !line.empty()) { lines.push_back(line); line = word; }
        else line = trial;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

int BitmapFont::wrapLineCount(const std::string& utf8, int maxWidth, int scale) const { return (int)wrap(utf8, maxWidth, scale).size(); }

void BitmapFont::drawWrapped(SDL_Renderer* r, const std::string& utf8, int x, int y, int maxWidth,
                             SDL_Color color, int scale, int lineSpacing, int revealChars) const {
    const std::vector<std::string> lines = wrap(utf8, maxWidth, scale);
    // Truncated to revealChars code points when requested.
    int budget = revealChars;
    if (const std::string& other = ja::say(utf8); revealChars >= 0 && &other != &utf8) {      // the typewriter counts English letters
        const int len = utf8Length(utf8), its = utf8Length(other) + (int)lines.size();
        budget = revealChars >= len ? its : revealChars * its / std::max(1, len);
    }
    int curY = y;
    for (const auto& ln : lines) {
        if (revealChars >= 0 && budget <= 0) break;
        std::string out = ln;
        if (revealChars >= 0) {
            int len = utf8Length(ln);
            if (budget < len) {
                size_t pos = 0; int cnt = 0;
                while (pos < ln.size() && cnt < budget) {
                    ++pos;
                    while (pos < ln.size() && ((unsigned char)ln[pos] & 0xC0) == 0x80) ++pos;
                    ++cnt;
                }
                out = ln.substr(0, pos);
            }
            budget -= len + 1; // +1 for the line-break space
        }
        drawText(r, out, x, curY, color, scale, false);
        curY += lineSpacing * scale;
    }
}

static bool readWhole(const std::string& path, std::vector<char>& all) {
    std::FILE* f = std::fopen(gamedir::at(path).c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    all.resize((size_t)std::max(0l, std::ftell(f)));
    std::fseek(f, 0, SEEK_SET);
    const bool ok = std::fread(all.data(), 1, all.size(), f) == all.size();
    std::fclose(f);
    return ok && !all.empty();
}

// the layered backdrops of tools/build_west_backdrops.py: a palette, then run-length coded layers
bool Assets::BackdropInk::dropLit() {
    bool any = false;
    for (auto& steps : lit) for (SDL_Texture*& t : steps) if (t) { SDL_DestroyTexture(t); t = nullptr; any = true; }
    noLit = noLit || any;
    return any;
}

void Assets::BackdropInk::clear() {
    w = h = 0; sky = 0; noLit = false;
    for (int l = 0; l < PLANES; ++l) {
        px[l].clear();
        for (int s = 0; s <= STEPS; ++s) {
            ramp[l][s].clear();
            if (lit[l][s]) SDL_DestroyTexture(lit[l][s]);
            lit[l][s] = nullptr;
        }
    }
}

SDL_Texture* Assets::BackdropInk::plane(SDL_Renderer* r, int l, int s) {
    if (l < 0 || l >= PLANES || s < 1 || s > STEPS || px[l].empty() || (noLit && !lit[l][s])) return nullptr;
    if (!lit[l][s]) {
        lit[l][s] = platform::layerPicture(r, w, h, px[l].data(), ramp[l][s].data());
        if (!lit[l][s]) { noLit = lean::on; return nullptr; }
        SDL_SetTextureBlendMode(lit[l][s], SDL_BLENDMODE_BLEND);
    }
    return lit[l][s];
}

void Assets::loadWestBackdrop(SDL_Renderer* r, const std::string& path, std::vector<SDL_Texture*>& out, BackdropInk& ink, int map) {
    for (SDL_Texture* t : out) SDL_DestroyTexture(t);
    out.clear();
    ink.clear();
    BackdropNight& nite = &out == &westBackdropTall ? westNightTall : westNight;
    nite.clear();
    std::vector<char> raw;
    if (prefetchMtx_) SDL_LockMutex(prefetchMtx_);
    if (const auto it = prefetchedRaw_.find(path); it != prefetchedRaw_.end()) { raw = std::move(it->second); prefetchedRaw_.erase(it); }
    if (prefetchMtx_) SDL_UnlockMutex(prefetchMtx_);
    if (raw.empty() && !readWhole(path, raw)) return;
    struct { const char* p; size_t left; bool read(char* to, size_t n) { if (n > left) return false; std::memcpy(to, p, n); p += n; left -= n; return true; } } f{ raw.data(), raw.size() };
    char magic[4];
    uint16_t hd[4];                                              // width, height, layers, colours
    if (!f.read(magic, 4) || std::memcmp(magic, "RBD1", 4) != 0 || !f.read(reinterpret_cast<char*>(hd), 8)) return;
    if (!hd[0] || !hd[1] || hd[3] > 256) return;
    uint32_t pal[256] = {};
    f.read(reinterpret_cast<char*>(pal), hd[3] * 4);
    hiColor(reinterpret_cast<uint8_t*>(pal), 256);               // as every picture of West
    const size_t n = (size_t)hd[0] * hd[1];
    std::vector<uint8_t> q(n), runs;
    if (const size_t more = (size_t)hd[2] * hd[3] * 4; f.left > more + 4 && std::memcmp(f.p + f.left - more - 4, "NITE", 4) == 0) {
        nite.w = hd[0]; nite.h = hd[1];
        nite.day.assign(pal, pal + 256);
        nite.night.assign(hd[2], std::vector<uint32_t>(256));
        for (int l = 0; l < hd[2]; ++l) std::memcpy(nite.night[l].data(), f.p + f.left - more + (size_t)l * hd[3] * 4, hd[3] * 4);
        nite.runs.resize(hd[2]);
        nite.step.assign(hd[2], BackdropNight::STEPS);
    }
    for (int l = 0; l < hd[2]; ++l) {
        uint32_t size = 0;
        if (!f.read(reinterpret_cast<char*>(&size), 4) || size > n * 2) break;
        runs.resize(size);
        if (!f.read(reinterpret_cast<char*>(runs.data()), size)) break;
        // with little memory only the planes a strike or the sheet lightning asks for keep their numbers
        const bool keep = l < BackdropInk::PLANES && (!lean::on || (map == 3 && (l <= 3 || l == 6)) || (map == 1 && l == 3) || ((map == 5 || map == 20) && l == 4));
        bool used[256] = {};
        size_t o = 0;
        for (size_t i = 0; i + 1 < size; i += 2) {
            const size_t cnt = std::min<size_t>(runs[i], n - o);
            used[runs[i + 1]] = true;
            std::memset(q.data() + o, runs[i + 1], cnt);
            o += cnt;
        }
        if (o < n) std::memset(q.data() + o, 0, n - o);              // the rest is empty: colour 0
        if (keep) {
            ink.w = hd[0]; ink.h = hd[1];
            ink.px[l] = q;
            const auto lum = [&](int c) { const uint8_t* v = reinterpret_cast<const uint8_t*>(&pal[c]); return v[0] * 3 + v[1] * 6 + v[2]; };
            std::vector<int> order;                              // the plane's own colours from dark to light
            for (int c = 0; c < 256; ++c) if (used[c] && reinterpret_cast<const uint8_t*>(&pal[c])[3] == 255) order.push_back(c);
            std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return lum(a) < lum(b); });
            for (int s = 0; s <= BackdropInk::STEPS; ++s) {
                ink.ramp[l][s].assign(pal, pal + 256);
                for (size_t i = 0; i < order.size(); ++i) ink.ramp[l][s][(size_t)order[i]] = pal[order[std::min(order.size() - 1, i + (size_t)s)]];
            }
        }
        if (!nite.runs.empty()) nite.runs[l] = runs;
        if (l == 0 && pal[q[0]] >> 24 == 255) {
            std::map<uint32_t, int> count;
            for (int x = 0; x < hd[0]; ++x) ++count[pal[q[(size_t)x]]];
            ink.sky = std::max_element(count.begin(), count.end(), [](const auto& a, const auto& b) { return a.second < b.second; })->first;
            nite.skyAt = (int)(std::find(pal, pal + 256, ink.sky) - pal);
        }
        SDL_Texture* t = platform::layerPicture(r, hd[0], hd[1], q.data(), pal);
        if (!t && makeRoom()) t = platform::layerPicture(r, hd[0], hd[1], q.data(), pal);
        if (!t) { westGaps_ = true; break; }
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        out.push_back(t);
    }
}

bool Assets::tintBackdrop(SDL_Renderer* r, bool tall, int layer, int step) {
    BackdropNight& n = tall ? westNightTall : westNight;
    std::vector<SDL_Texture*>& set = tall ? westBackdropTall : westBackdrop;
    if (layer < 0 || layer >= (int)n.runs.size() || layer >= (int)set.size() || n.step[layer] == step) return false;
    auto colours = [&](int at, uint32_t* pal) {
        for (int c = 0; c < 256; ++c) {
            const uint32_t a = n.night[layer][c], b = n.day[c];
            pal[c] = b & 0xFF000000u;
            for (int s = 0; s < 24; s += 8) { const int from = (int)(a >> s & 255), to = (int)(b >> s & 255); pal[c] |= (uint32_t)(from + (to - from) * at / BackdropNight::STEPS) << s; }
        }
        if (at < BackdropNight::STEPS) hiColor(reinterpret_cast<uint8_t*>(pal), 256);
    };
    uint32_t pal[256], was[256];
    colours(step, pal); colours(n.step[layer], was);
    auto sky = [&]() { if (layer == 0 && n.skyAt >= 0 && n.skyAt < 256) (tall ? westInkTall : westInk).sky = pal[n.skyAt]; };
    if (platform::repaintLayer(set[layer], n.runs[layer].data(), n.runs[layer].size(), was, pal)) { n.step[layer] = step; sky(); return true; }
    static std::vector<uint8_t> dots;
    dots.assign((size_t)n.w * n.h, 0);
    size_t o = 0;
    const std::vector<uint8_t>& run = n.runs[layer];
    for (size_t i = 0; i + 1 < run.size(); i += 2) { const size_t c = std::min<size_t>(run[i], dots.size() - o); std::memset(dots.data() + o, run[i + 1], c); o += c; }
    n.step[layer] = step;                                                // without the memory for it the plane stays as it is
    SDL_Texture* t = platform::layerPicture(r, n.w, n.h, dots.data(), pal);
    if (!t) return true;
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    SDL_DestroyTexture(set[layer]);
    set[layer] = t;
    sky();
    return true;
}

bool Assets::loadStageImage(const std::string& path, ImageFile& im) {
    if (prefetchMtx_) {
        SDL_LockMutex(prefetchMtx_);
        const auto it = prefetched_.find(path);
        const bool here = it != prefetched_.end();
        if (here) { im = std::move(it->second); prefetched_.erase(it); }
        SDL_UnlockMutex(prefetchMtx_);
        if (here) { if (loadTick) loadTick(); tones::fix(path, im); return !im.empty(); }
    }
    if (!loadImage(path, im)) return false;
    tones::fix(path, im);
    return true;
}

// The option was switched in the middle of a map: the sheets of its tiles are painted again where they are.
void Assets::setTones(SDL_Renderer* r, const std::string& baseDir, bool on) {
    if (tones::on == on) return;
    tones::on = on;
    for (SDL_Texture* t : { bg1Tiles.texWest, bg1TilesSky.texWest, bg1SkyVar, tileAnim.texWest, uhrCells })
        for (SDL_Texture* q : { t, t ? static_cast<SDL_Texture*>(SDL_GetTextureUserData(t)) : nullptr }) {
            std::vector<uint32_t> px; int w = 0, h = 0;
            if (!q || SDL_QueryTexture(q, nullptr, nullptr, &w, &h) != 0 || !flash::sheetOf(q, px) || px.size() != (size_t)w * h) continue;
            SDL_UpdateTexture(q, nullptr, px.data(), w * 4);
            flash::stale(q);
        }
    if (loadedStageNum_ >= 1 && !loadedEnemyBase_.empty()) buildAnimCells(r, baseDir, loadedStageNum_, loadedEnemyBase_ + "M");
}

static int backdropOf(int map) { return map > 20 ? 0 : map == 17 ? 16 : map == 18 || map == 19 ? 14 : map == 7 ? 6 : map == 10 ? 9 : map; }   // the garden of 9-2 and 9-3; the valley of 8-3 and round 10

int SDLCALL Assets::prefetchWorker(void* user) {
    auto* self = static_cast<Assets*>(user);
    platform::ownThread(platform::Work::BACKGROUND);
    const size_t kMaxBudgetBytes = platform::traits().aheadMb * 1024u * 1024u;   // decoded pictures waiting for the map
    size_t usedBytes = 0;
    for (const Ahead& a : self->prefetchList_) {
        const std::string& path = a.file;
        if (self->prefetchCancel_.load(std::memory_order_relaxed)) break;
        if (usedBytes >= kMaxBudgetBytes) break;
        if (path.size() > 4 && !path.compare(path.size() - 4, 4, ".bin")) {
            std::vector<char> raw;
            if (!readWhole(path, raw) || usedBytes + raw.size() > kMaxBudgetBytes) continue;
            usedBytes += raw.size();
            SDL_LockMutex(self->prefetchMtx_);
            self->prefetchedRaw_[path] = std::move(raw);
            SDL_UnlockMutex(self->prefetchMtx_);
            continue;
        }
        if (!a.dots && platform::keepFile(gamedir::at(path).c_str())) continue;
        ImageFile im;
        if (loadImageQuiet(path, im) && !im.empty()) {
            const size_t sz = im.px.size();
            if (usedBytes + sz <= kMaxBudgetBytes) {
                if (self->prefetchMtx_) SDL_LockMutex(self->prefetchMtx_);
                self->prefetched_.emplace(path, std::move(im));
                if (self->prefetchMtx_) SDL_UnlockMutex(self->prefetchMtx_);
                usedBytes += sz;
            }
        }
    }
    return 0;
}

void Assets::cancelPrefetch() {
    if (prefetchThread_) {
        prefetchCancel_.store(true, std::memory_order_relaxed);
        SDL_WaitThread(prefetchThread_, nullptr);
        prefetchThread_ = nullptr;
    }
    prefetchStage_ = 0;
    prefetchList_.clear();
    prefetched_.clear(); prefetchedRaw_.clear();
    platform::forgetFiles();
}

void Assets::readAhead(std::vector<Ahead> list) {
    if (!platform::traits().threads || list.empty()) return;
    cancelPrefetch();
    if (!prefetchMtx_) prefetchMtx_ = SDL_CreateMutex();
    prefetchCancel_.store(false, std::memory_order_relaxed);
    prefetchList_ = std::move(list);
    prefetchThread_ = SDL_CreateThread(&Assets::prefetchWorker, "RustyPrefetch", this);
}

void Assets::prefetchStageImages(const std::string& baseDir, int stageNum) {
    stageNum = gamedir::mapNumber(stageNum);
    if (!platform::traits().threads || stageNum == loadedStageNum_ || stageNum == prefetchStage_) return;
    cancelPrefetch();
    if (!prefetchMtx_) prefetchMtx_ = SDL_CreateMutex();

    prefetchStage_ = stageNum;
    prefetchDir_ = baseDir;
    prefetchUhr_ = uhrEnabled_;
    prefetchCancel_.store(false, std::memory_order_relaxed);
    prefetchList_.clear();

    const std::string bgTag = "BG" + gamedir::mapFile(stageNum);
    auto addDual = [&](const std::string& fn) {
        if (!lean::on || edition_ != 0) prefetchList_.push_back({ baseDir + "/west/" + fn });
        if (uhrEnabled_) prefetchList_.push_back({ baseDir + "/west_uhr/" + fn });
        if (!lean::on || edition_ == 0) prefetchList_.push_back({ baseDir + "/orig/" + fn });
    };
    auto addBank = [&](const std::string& nm) {
        if (nm.empty()) return;
        addDual(nm + ".rgba");
    };

    // Prioritize the heaviest stage images first (tiles, UHR cells, enemy & boss banks)
    if (uhrEnabled_) {
        prefetchList_.push_back({ baseDir + "/west_uhr/" + bgTag + "_cells.rgba" });
        prefetchList_.push_back({ baseDir + "/west_uhr/" + bgTag + "_light.rgba" });
    }
    addDual(bgTag + "_tiles.rgba");
    addDual(bgTag + "_tiles_sky.rgba");
    if (!lean::on || edition_ != 0) {
        prefetchList_.push_back({ baseDir + "/west/" + bgTag + "_skyvar.rgba" });
        if (uhrEnabled_) prefetchList_.push_back({ baseDir + "/west_uhr/" + bgTag + "_skyvar.rgba" });
        prefetchList_.push_back({ baseDir + "/west/" + bgTag + "_light.rgba" });
        if (const int bd = backdropOf(stageNum); bd != loadedBackdropId_) {
            if (!lean::on) prefetchList_.push_back({ baseDir + "/west/BD" + std::to_string(bd) + ".bin" });
            prefetchList_.push_back({ baseDir + "/west/BD" + std::to_string(bd) + "t.bin" });
        }
    }

    static const int ACT_OF_MAP[21] = {
        0, 1, 2, 2, 3, 4, 5, 5, 5, 6, 6, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10
    };
    int act = stageNum > 20 ? 1 : ACT_OF_MAP[stageNum];
    int enemySet = std::min(act, 9);
    std::string eBase = "PAGE3_" + std::to_string(enemySet);
    if (eBase != loadedEnemyBase_) {
        addBank(eBase + "L"); addBank(eBase + "R"); addBank(eBase + "M");
    }
    if (stageNum == 7) addBank("BG5_2SPR");
    if (stageNum == 8) addBank("BG5_3SPR");

    const char* bL = "BOSS1"; const char* bR = ""; const char* bM = "";
    switch (act) {
        case 1: bL = "BOSS1"; break;
        case 2: bL = "BOSS2_L"; bR = "BOSS2_R"; bM = "BOSS2_M"; break;
        case 3: bL = "BOSS3_L"; bR = "BOSS3_R"; bM = "BOSS3_M"; break;
        case 4: bL = "BOSS4_L"; bR = "BOSS4_R"; bM = "BOSS4_M"; break;
        case 5: bL = "BG5_3SPR"; break;
        case 6: bL = "BOSS6_L"; bR = "BOSS6_R"; bM = "BOSS6_M"; break;
        case 7: bL = "BOSS7"; break;
        case 8: bL = "BOSS8_L"; bR = "BOSS8_R"; bM = "BOSS8_M"; break;
        case 9: bL = "BOSS4_L"; bR = "BOSS4_R"; bM = "BOSS4_M"; break;
        case 10:
            if (stageNum == 18)      { bL = "BOSS10_L"; bR = "BOSS10_R"; bM = "BOSS10_M"; }
            else if (stageNum == 19) { bL = "BOSS11_L"; bR = "BOSS11_R"; bM = "BOSS11_M"; }
            else                     { bL = "LASTBOSS"; bR = "BOSS11_R"; }   // and the Marquis as he was, for the eclipse
            break;
        default: break;
    }
    if (loadedBossL_ != bL) addBank(bL);
    if (loadedBossR_ != bR) addBank(bR);
    if (loadedBossM_ != bM) addBank(bM);

    static const char* CLEAR_N[11] = { "", "CLEAR1", "CLEAR2", "CLEAR3", "", "CLEAR5", "CLEAR6", "CLEAR7", "CLEAR8", "", "CLEAR10" };
    if (loadedClear_ != CLEAR_N[act]) addBank(CLEAR_N[act]);
    static const char* GIRL_N[11] = { "", "GIRL1A.rgba", "GIRL2A.rgba", "GIRL3A.rgba", "GATOO.rgba", "GIRL5A.rgba", "GIRL6A.rgba", "GIRL7A.rgba", "GIRL8A.rgba", "MARRY.rgba", "RYOKO.rgba" };
    if (loadedGirl_ != GIRL_N[act]) addDual(GIRL_N[act]);

    prefetchThread_ = SDL_CreateThread(&Assets::prefetchWorker, "RustyPrefetch", this);
}

SDL_Texture* Assets::loadRgbaTexture(SDL_Renderer* r, const std::string& path, int* outW, int* outH, bool silhouette) {
    SDL_Texture* ready = platform::packedPicture(r, gamedir::at(path).c_str(), silhouette, outW, outH);
    if (!ready && lean::on && imageExists(path) && makeRoom()) ready = platform::packedPicture(r, gamedir::at(path).c_str(), silhouette, outW, outH);
    if (ready) { if (loadTick) loadTick(); flash::registerSource(ready, path, silhouette); return ready; }
    ImageFile im;
    if (!loadStageImage(path, im)) {
        std::fprintf(stderr, "ERROR: Failed to open %s\n", path.c_str());
        return nullptr;
    }
    const uint32_t w = im.w, h = im.h;
    std::vector<uint8_t>& pixels = im.px;
    if (silhouette)
        for (size_t i = 0; i < pixels.size(); i += 4) pixels[i] = pixels[i + 1] = pixels[i + 2] = 255;
    SDL_Texture* tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)w, (int)h);
    if (!tex) return nullptr;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    SDL_UpdateTexture(tex, nullptr, pixels.data(), (int)w * 4);
    flash::registerSource(tex, path, silhouette);
    if (outW) *outW = (int)w;
    if (outH) *outH = (int)h;
    // Ultra-HiRez: the same picture on twice the lines, if there is one (only while that mode is wanted)
    if (uhrEnabled_) {
        if (const size_t at = path.find("/west/"); at != std::string::npos) {
            std::string hiPath = path.substr(0, at) + "/west_uhr/" + path.substr(at + 6);
            if (const size_t b = hiPath.rfind("_bare."); b != std::string::npos) hiPath.erase(b, 5);
            ImageFile hi;
            const bool hf = loadStageImage(hiPath, hi);
            if (std::getenv("RUSTY_LOG_ART")) std::fprintf(stderr, "ART %s %s\n", hf ? "400" : "200", path.substr(at + 6).c_str());   // which sheets still wait for the 400-line mode
            const uint32_t hw = hi.w, hh = hi.h;
            if (hf && hw == w && hh == h * 2) {
                std::vector<uint8_t>& hp = hi.px;
                if (silhouette)
                    for (size_t i = 0; i < hp.size(); i += 4) hp[i] = hp[i + 1] = hp[i + 2] = 255;
                if (SDL_Texture* ht = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)hw, (int)hh)) {
                    SDL_UpdateTexture(ht, nullptr, hp.data(), (int)hw * 4);
                    SDL_SetTextureUserData(tex, ht);
                    flash::registerSource(ht, hiPath, silhouette);
                }
            }
        }
    }
    return tex;
}

void Assets::loadRgbaTexturePair(SDL_Renderer* r, const std::string& path, SDL_Texture*& outTex, SDL_Texture*& outSil) {
    outTex = nullptr;
    outSil = nullptr;
    ImageFile im;
    if (!loadStageImage(path, im)) {
        std::fprintf(stderr, "ERROR: Failed to open %s\n", path.c_str());
        return;
    }
    const uint32_t w = im.w, h = im.h;
    auto makeTex = [&](const std::vector<uint8_t>& px, uint32_t tw, uint32_t th, const std::string& srcPath, bool sil) -> SDL_Texture* {
        SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)tw, (int)th);
        if (!t) return nullptr;
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_UpdateTexture(t, nullptr, px.data(), (int)tw * 4);
        flash::registerSource(t, srcPath, sil);
        return t;
    };
    outTex = makeTex(im.px, w, h, path, false);
    if (!outTex) return;
    for (size_t i = 0; i < im.px.size(); i += 4) im.px[i] = im.px[i + 1] = im.px[i + 2] = 255;
    outSil = makeTex(im.px, w, h, path, true);

    if (uhrEnabled_) {
        if (const size_t at = path.find("/west/"); at != std::string::npos) {
            std::string hiPath = path.substr(0, at) + "/west_uhr/" + path.substr(at + 6);
            if (const size_t b = hiPath.rfind("_bare."); b != std::string::npos) hiPath.erase(b, 5);
            ImageFile hi;
            if (loadStageImage(hiPath, hi) && hi.w == w && hi.h == h * 2) {
                if (SDL_Texture* ht = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)hi.w, (int)hi.h)) {
                    SDL_UpdateTexture(ht, nullptr, hi.px.data(), (int)hi.w * 4);
                    SDL_SetTextureUserData(outTex, ht);
                    flash::registerSource(ht, hiPath, false);
                }
                if (outSil) {
                    for (size_t i = 0; i < hi.px.size(); i += 4) hi.px[i] = hi.px[i + 1] = hi.px[i + 2] = 255;
                    if (SDL_Texture* hs = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)hi.w, (int)hi.h)) {
                        SDL_UpdateTexture(hs, nullptr, hi.px.data(), (int)hi.w * 4);
                        SDL_SetTextureUserData(outSil, hs);
                        flash::registerSource(hs, hiPath, true);
                    }
                }
            }
        }
    }
}

void Assets::attachTwin(SDL_Renderer* r, SDL_Texture* tex, const std::string& westPath, bool silhouette) {
    if (!tex || uhr::twin(tex)) return;
    const size_t at = westPath.find("/west/");
    if (at == std::string::npos) return;
    int bw = 0, bh = 0;
    if (SDL_QueryTexture(tex, nullptr, nullptr, &bw, &bh) != 0) return;
    const std::string hiPath = westPath.substr(0, at) + "/west_uhr/" + westPath.substr(at + 6);
    ImageFile hi;
    if (!loadImage(hiPath, hi) || (int)hi.w != bw || (int)hi.h != bh * 2) return;
    tones::fix(hiPath, hi);
    if (silhouette)
        for (size_t i = 0; i < hi.px.size(); i += 4) hi.px[i] = hi.px[i + 1] = hi.px[i + 2] = 255;
    if (SDL_Texture* ht = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)hi.w, (int)hi.h)) {
        SDL_UpdateTexture(ht, nullptr, hi.px.data(), (int)hi.w * 4);
        SDL_SetTextureUserData(tex, ht);
        flash::registerSource(ht, hiPath, silhouette);
    }
}

void Assets::attachBankTwins(SDL_Renderer* r, SpriteBank& b, const std::string& baseDir, const std::string& name) {
    if (!b.texWest || name.empty()) return;
    if (uhr::twin(b.texWest) && (!b.silWest || uhr::twin(b.silWest))) return;
    const std::string hiPath = baseDir + "/west_uhr/" + name + ".rgba";
    int bw = 0, bh = 0;
    if (SDL_QueryTexture(b.texWest, nullptr, nullptr, &bw, &bh) != 0) return;
    ImageFile hi;
    if (!loadImage(hiPath, hi) || (int)hi.w != bw || (int)hi.h != bh * 2) return;
    tones::fix(hiPath, hi);
    if (!uhr::twin(b.texWest)) {
        if (SDL_Texture* ht = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)hi.w, (int)hi.h)) {
            SDL_UpdateTexture(ht, nullptr, hi.px.data(), (int)hi.w * 4);
            SDL_SetTextureUserData(b.texWest, ht);
            flash::registerSource(ht, hiPath, false);
        }
    }
    if (b.silWest && !uhr::twin(b.silWest)) {
        for (size_t i = 0; i < hi.px.size(); i += 4) hi.px[i] = hi.px[i + 1] = hi.px[i + 2] = 255;
        if (SDL_Texture* hs = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)hi.w, (int)hi.h)) {
            SDL_UpdateTexture(hs, nullptr, hi.px.data(), (int)hi.w * 4);
            SDL_SetTextureUserData(b.silWest, hs);
            flash::registerSource(hs, hiPath, true);
        }
    }
}

void Assets::detachBankTwins(SpriteBank& b) {
    uhr::detachTwin(b.texWest);
    uhr::detachTwin(b.silWest);
}

void Assets::loadGlobalUhr(SDL_Renderer* r, const std::string& baseDir) {
    if (!page0Idle) {
        if (const std::string ip = baseDir + "/west_uhr/PAGE0_idle.rgba"; imageExists(ip))
            page0Idle = loadRgbaTexture(r, ip);
    }
    if (!whipUhr || !page0Slant) {
        if (std::ifstream wm(gamedir::at(baseDir + "/west_uhr/WHIP.meta")); wm) {
            int n = 0; wm >> n;
            whipPics.assign((size_t)std::clamp(n, 0, 1000), {});
            for (auto& q : whipPics) wm >> q.x >> q.y >> q.w >> q.h >> q.ox >> q.oy;
            whipHands.assign(18, {});
            for (auto& q : whipHands) wm >> q.left >> q.right >> q.y;
            if (wm && n == 171) {
                if (!whipUhr) whipUhr = loadRgbaTexture(r, baseDir + "/west_uhr/WHIP.rgba", nullptr, &whipSheetH);
                if (!page0Slant) page0Slant = loadRgbaTexture(r, baseDir + "/west_uhr/PAGE0_slant.rgba");
            }
        }
    }
    if (!westKeysHi) {
        westKeysHi = loadRgbaTexture(r, baseDir + "/west_uhr/KEYS.rgba");
        if (westKeysHi) SDL_SetTextureBlendMode(westKeysHi, SDL_BLENDMODE_BLEND);
    }
    if (!doorLeaf[2]) {
        doorLeaf[2] = loadRgbaTexture(r, baseDir + "/west_uhr/DOOR.rgba");
        if (doorLeaf[2]) SDL_SetTextureBlendMode(doorLeaf[2], SDL_BLENDMODE_BLEND);
    }
}

void Assets::unloadGlobalUhr() {
    if (page0Idle)  { SDL_DestroyTexture(page0Idle);  page0Idle = nullptr; }
    if (whipUhr)    { SDL_DestroyTexture(whipUhr);    whipUhr = nullptr; }
    if (page0Slant) { SDL_DestroyTexture(page0Slant); page0Slant = nullptr; }
    if (westKeysHi) { SDL_DestroyTexture(westKeysHi); westKeysHi = nullptr; }
    if (doorLeaf[2]){ SDL_DestroyTexture(doorLeaf[2]);doorLeaf[2] = nullptr; }
    whipPics.clear();
    whipHands.clear();
    detachBankTwins(page0);
    detachBankTwins(slant);
    detachBankTwins(page1);
    detachBankTwins(page2);
    detachBankTwins(kime);
    uhr::detachTwin(objectsSheet.texWest);
    uhr::detachTwin(saveStone);
    uhr::detachTwin(throwArt);
    uhr::detachTwin(subItems);
    uhr::detachTwin(fire);
}

void Assets::loadStageUhr(SDL_Renderer* r, const std::string& baseDir, int stageNum) {
    if (stageNum < 1) return;
    const std::string bgTag = "BG" + gamedir::mapFile(stageNum);
    unloadStageUhr();
    std::ifstream cf(gamedir::at(baseDir + "/west_uhr/" + bgTag + "_cells.idx"), std::ios::binary);
    if (cf) {
        uhrCellOf.resize((size_t)bg1Map.width * bg1Map.height);
        cf.read(reinterpret_cast<char*>(uhrCellOf.data()), (std::streamsize)(uhrCellOf.size() * 2));
        if (stageNum == 11 && bg1Map.width == 480)   // the grove of boss 7, as growGrove in loadStageAssets
            for (size_t row = 0; row < 12; ++row) for (size_t col = 457; col < 460; ++col) uhrCellOf[row * 480 + col] = uhrCellOf[row * 480 + col + 18];
        uhrCells = cf ? loadRgbaTexture(r, baseDir + "/west_uhr/" + bgTag + "_cells.rgba") : nullptr;
        if (uhrCells && stageNum == 20 && !lean::on) uhrCellsNeg = negativeOf(r, baseDir + "/west_uhr/" + bgTag + "_cells.rgba");
        uhrLight = uhrCells ? loadRgbaTexture(r, baseDir + "/west_uhr/" + bgTag + "_light.rgba") : nullptr;
        if (uhrLight) SDL_SetTextureBlendMode(uhrLight, SDL_BLENDMODE_BLEND);
    }
    std::ifstream tf(gamedir::at(baseDir + "/west_uhr/" + bgTag + "_turns.idx"), std::ios::binary);
    uint32_t th[3] = { 0, 0, 0 };
    if (uhrCells && tf.read(reinterpret_cast<char*>(th), 12) && th[0] && th[0] <= 4096 && th[1] && th[1] <= 256 && th[2] && th[2] <= uhrCellOf.size()) {
        std::vector<uint32_t> at(th[2]);
        uhrTurnPhase.resize(th[0]);
        uhrTurnOf.resize((size_t)th[1] * th[2]);
        tf.read(reinterpret_cast<char*>(uhrTurnPhase.data()), (std::streamsize)th[0] * 4);
        tf.read(reinterpret_cast<char*>(at.data()), (std::streamsize)th[2] * 4);
        tf.read(reinterpret_cast<char*>(uhrTurnOf.data()), (std::streamsize)(uhrTurnOf.size() * 2));
        bool good = (bool)tf;
        for (uint32_t p : uhrTurnPhase) good = good && p < th[1];
        for (uint32_t c : at) good = good && c < uhrCellOf.size();
        if (good) {
            uhrTurnCells = (int)th[2];
            uhrTurnSlot.assign(uhrCellOf.size(), -1);
            for (size_t k = 0; k < at.size(); ++k) uhrTurnSlot[at[k]] = (int)k;
        }
    }
}

void Assets::unloadStageUhr() {
    if (uhrCells) { SDL_DestroyTexture(uhrCells); uhrCells = nullptr; } if (uhrCellsNeg) { SDL_DestroyTexture(uhrCellsNeg); uhrCellsNeg = nullptr; }
    if (uhrLight) { SDL_DestroyTexture(uhrLight); uhrLight = nullptr; }
    uhrCellOf.clear();
    uhrTurnPhase.clear(); uhrTurnSlot.clear(); uhrTurnOf.clear(); uhrTurnCells = 0;
}

void Assets::setUhrEnabled(SDL_Renderer* r, const std::string& baseDir, bool on) {
    if (uhrEnabled_ == on) return;
    cancelPrefetch();
    uhrEnabled_ = on;
    if (!on) {
        unloadGlobalUhr();
        unloadStageUhr();
        uhr::detachTwin(bg1Tiles.texWest);
        uhr::detachTwin(bg1TilesSky.texWest);
        uhr::detachTwin(bg1SkyVar);
        uhr::detachTwin(bg1Glass);
        uhr::detachTwin(bones); uhr::detachTwin(marquisFall); uhr::detachTwin(hallRuin);
        uhr::detachTwin(tileAnim.texWest);
        uhr::detachTwin(animCells);
        detachBankTwins(page3_1L); detachBankTwins(page3_1R); detachBankTwins(page3_1M);
        detachBankTwins(boss1); detachBankTwins(boss1R); detachBankTwins(boss1M);
        detachBankTwins(bg5_2Spr); detachBankTwins(bg5_3Spr); detachBankTwins(clearBank);
        return;
    }
    loadGlobalUhr(r, baseDir);
    attachBankTwins(r, page0, baseDir, "PAGE0");
    attachBankTwins(r, slant, baseDir, "SLANT");
    attachBankTwins(r, page1, baseDir, "PAGE1");
    attachBankTwins(r, page2, baseDir, "PAGE2");
    attachBankTwins(r, kime, baseDir, "KIME");
    attachTwin(r, objectsSheet.texWest, baseDir + "/west/OBJECTS.rgba");
    attachTwin(r, saveStone, baseDir + "/west/SAVE.rgba");
    attachTwin(r, throwArt, baseDir + "/west/THROW.rgba");
    attachTwin(r, subItems, baseDir + "/west/SUBITEMS.rgba");
    attachTwin(r, fire, baseDir + "/west/FIRE.rgba");

    if (loadedStageNum_ >= 1) {
        const std::string bgTag = "BG" + gamedir::mapFile(loadedStageNum_);
        attachTwin(r, bg1Tiles.texWest, baseDir + "/west/" + bgTag + "_tiles.rgba");
        attachTwin(r, bg1TilesSky.texWest, baseDir + "/west/" + bgTag + "_tiles_sky.rgba");
        attachTwin(r, bg1SkyVar, baseDir + "/west/" + bgTag + "_skyvar.rgba");
        attachTwin(r, bg1Glass, baseDir + "/west/" + bgTag + "_glass.rgba");
        attachTwin(r, bones, baseDir + "/west/BOSS8_BONES.rgba"); attachTwin(r, marquisFall, baseDir + "/west/MARQUIS_FALL.rgba"); attachTwin(r, hallRuin, baseDir + "/west/HALL_RUIN.rgba");
        attachTwin(r, tileAnim.texWest, baseDir + "/west/" + bgTag + "_anim.rgba");
        loadStageUhr(r, baseDir, loadedStageNum_);
        if (!loadedEnemyBase_.empty()) {
            attachBankTwins(r, page3_1L, baseDir, loadedEnemyBase_ + "L");
            attachBankTwins(r, page3_1R, baseDir, loadedEnemyBase_ + "R");
            attachBankTwins(r, page3_1M, baseDir, loadedEnemyBase_ + "M");
        }
        attachBankTwins(r, boss1, baseDir, loadedBossL_);
        attachBankTwins(r, boss1R, baseDir, loadedBossR_);
        attachBankTwins(r, boss1M, baseDir, loadedBossM_);
        if (loadedStageNum_ == 7) attachBankTwins(r, bg5_2Spr, baseDir, "BG5_2SPR");
        if (loadedStageNum_ == 8) attachBankTwins(r, bg5_3Spr, baseDir, "BG5_3SPR");
        attachBankTwins(r, clearBank, baseDir, loadedClear_);
        if (!tileAnims.empty() && !loadedEnemyBase_.empty()) {
            buildAnimCells(r, baseDir, loadedStageNum_, loadedEnemyBase_ + "M");
        }
    }
}

// ---- little memory --------------------------------------------------------------------------------------------------
static Assets* leanOwner = nullptr; static SDL_Renderer* leanRen = nullptr;
SDL_Texture* lean::fetch(std::string& file, bool silhouette, int* w, int* h) {
    static std::unordered_map<std::string, uint32_t> later;           // there, but no memory for it: asked for again after a while
    if (const auto it = later.find(file); it != later.end() && now < it->second) return nullptr;
    SDL_Texture* t = leanOwner ? leanOwner->loadPicture(leanRen, file, silhouette, w, h) : nullptr;
    if (t) later.erase(file);
    else if (leanOwner && imageExists(file)) later[file] = now + 30;
    else file.clear();
    return t;
}
static void letGo(SDL_Texture*& t) { if (t) { SDL_DestroyTexture(t); t = nullptr; } }

std::vector<SpriteBank*> Assets::banks() {
    return { &page0, &slant, &page1, &page2, &page3_1L, &page3_1R, &page3_1M, &boss1, &boss1R, &boss1M, &bg5_2Spr, &bg5_3Spr, &kime, &clearBank };
}

void Assets::dropStage() {
    cancelPrefetch();
    dropWestStage();
    unloadStageUhr();
    for (SpriteBank* b : { &page3_1L, &page3_1R, &page3_1M, &boss1, &boss1R, &boss1M, &bg5_2Spr, &bg5_3Spr, &clearBank }) {
        letGo(b->texWest); letGo(b->texOrig); letGo(b->silWest); letGo(b->silOrig);
        b->from[0].clear(); b->from[1].clear(); b->frames.clear();
    }
    for (DualTexture* d : { &bg1Tiles, &bg1TilesSky, &tileAnim }) { letGo(d->texWest); letGo(d->texOrig); d->from[0].clear(); d->from[1].clear(); }
    loadedStageNum_ = 0;
    loadedEnemyBase_.clear(); loadedCast_.clear(); loadedBossL_.clear(); loadedBossR_.clear(); loadedBossM_.clear(); loadedClear_.clear();
}

std::vector<DualTexture*> Assets::wholePictures() {
    std::vector<DualTexture*> all{ &title, &vs1, &vs2Bg, &vs2Vamp, &vs2Rusty, &girl1, &mapcas, &worldMap, &clabLogo, &ucLogo, &bezel43 };
    for (auto& d : vs1Portraits) all.push_back(&d);
    for (auto& d : openingScenes) all.push_back(&d);
    for (auto& kv : cutsceneCache) all.push_back(&kv.second);
    return all;
}

bool Assets::makeRoom() {
    if (!lean::on) return false;
    bool any = false;
    for (DualTexture* d : wholePictures()) if (d->seen != lean::now && (d->texWest || d->texOrig)) { letGo(d->texWest); letGo(d->texOrig); any = true; }
    // never the one that was read a moment ago: the state of the game follows only when it is whole
    if (loadedStageNum_ && stageAt_ != lean::now && stageIdle && stageIdle()) { dropStage(); any = true; }
    if (!any) any = westInk.dropLit() | westInkTall.dropLit();
    return any;
}

bool Assets::mendStage(SDL_Renderer* r, const std::string& baseDir, int map) {
    if (!lean::on || lean::now < mendAt_) return false;
    const bool gone = loadedStageNum_ != map;
    if (!gone && !(westGaps_ && edition_ == 1)) return false;
    mendAt_ = lean::now + 240;
    if (gone) {                                                // what play has changed on the map stays
        const StageMap tiles = bg1Map; const std::vector<uint16_t> sky = bg1SkyMask;
        std::printf("[Assets] map %d was let go of: read again\n", map);
        loadStageAssets(r, baseDir, map);
        if (tiles.width == bg1Map.width && tiles.height == bg1Map.height) { bg1Map = tiles; bg1SkyMask = sky; }
    } else if (makeRoom()) {
        loadedBackdropId_ = -1;
        loadWestStage(r, baseDir, map);
    } else return false;
    return true;
}

void Assets::sweep(bool western) {
    if (!lean::on) return;
    if (++lean::now % 16) return;
    auto old = [&](DualTexture& d) {
        if (lean::now - d.seen > 120) { letGo(d.texWest); letGo(d.texOrig); }
        else letGo(western ? d.texOrig : d.texWest);
    };
    for (DualTexture* d : wholePictures()) old(*d);
}

bool Assets::ensureEdition(SDL_Renderer* r, const std::string& baseDir, bool western) {
    if (!lean::on || edition_ == (int)western) return false;
    edition_ = western;
    for (SpriteBank* b : banks()) {
        letGo(western ? b->texOrig : b->texWest); letGo(western ? b->silOrig : b->silWest);
        if (!b->frames.empty()) { b->tex(western); b->sil(western); }
    }
    for (DualTexture* d : { &bg1Tiles, &bg1TilesSky, &objectsSheet, &tileAnim }) { letGo(western ? d->texOrig : d->texWest); d->tex(western); }
    if (loadedStageNum_) { if (western) loadWestStage(r, baseDir, loadedStageNum_); else dropWestStage(); }
    return true;
}

void Assets::dropWestStage() {
    for (SDL_Texture*& g : giant) letGo(g);
    letGo(bg1SkyVar); letGo(bg1Glass); letGo(bones); letGo(marquisFall); letGo(hallRuin); letGo(westLight); letGo(animCells);
    for (SDL_Texture*& e : earth) letGo(e);
    earthTop.clear();
    animCellOf.clear();
    std::fill(std::begin(glassTile), std::end(glassTile), false);
    for (auto* set : { &westBackdrop, &westBackdropTall }) { for (SDL_Texture* t : *set) SDL_DestroyTexture(t); set->clear(); }
    westInk.clear(); westInkTall.clear(); westNight.clear(); westNightTall.clear();
    loadedBackdropId_ = -1;
}

void Assets::loadFarPlanes(SDL_Renderer* r, const std::string& baseDir, int stageNum) {
    for (FarPlane& p : farPlanes) SDL_DestroyTexture(p.art);
    farPlanes.clear();
    const std::string key = "back" + gamedir::mapFile(stageNum);
    int c[3];
    if (stageNum <= 100 || std::sscanf(gamedir::line(key).c_str(), "%d,%d,%d", c, c + 1, c + 2) != 3) return;
    farSky = { (Uint8)c[0], (Uint8)c[1], (Uint8)c[2], 255 };
    for (int k = 1; k < 9; ++k) {
        char name[64]; FarPlane p{};
        if (std::sscanf(gamedir::line(key + "_" + std::to_string(k)).c_str(), "%63[^,],%f,%f,%d", name, &p.share, &p.drift, &p.line) != 4) break;
        if (!(p.art = loadRgbaTexture(r, baseDir + "/orig/" + name + ".rgba", &p.w, &p.h))) break;
        SDL_SetTextureBlendMode(p.art, SDL_BLENDMODE_BLEND);
        farPlanes.push_back(p);
    }
}

void Assets::loadWestStage(SDL_Renderer* r, const std::string& baseDir, int stageNum) {
    const std::string bgTag = "BG" + gamedir::mapFile(stageNum);
    const int bd = backdropOf(stageNum);
    westGaps_ = westGaps_ && bd == loadedBackdropId_;
    if (bd != loadedBackdropId_) {
        const std::string base = baseDir + "/west/BD" + std::to_string(bd);
        if (lean::on) {      // one of the two sets: the one for half as many lines
            for (auto* set : { &westBackdrop, &westBackdropTall }) { for (SDL_Texture* t : *set) SDL_DestroyTexture(t); set->clear(); }
            loadWestBackdrop(r, base + "t.bin", westBackdropTall, westInkTall, bd);
            if (westBackdropTall.empty()) loadWestBackdrop(r, base + ".bin", westBackdrop, westInk, bd);
            if (bd == 3) for (int l : { 0, 1, 2, 3, 6 }) for (int k = 1; k <= BackdropInk::STEPS; ++k) westInkTall.plane(r, l, k);    // before the first strike, and in the dark
        } else {
            loadWestBackdrop(r, base + ".bin", westBackdrop, westInk);
            loadWestBackdrop(r, base + "t.bin", westBackdropTall, westInkTall);
        }
        loadedBackdropId_ = bd;
    }
    for (int k = 0; k < 4; ++k) {
        static const char* const kGiant[4] = { "/west/GIANT_ARM.rgba", "/west/GIANT_WING.rgba", "/west/GIANT_FX.rgba", "/west/MOON20.rgba" };
        letGo(giant[k]);
        if (bgTag == "BG20") giant[k] = loadRgbaTexture(r, baseDir + kGiant[k]);
    }
    letGo(bg1SkyVar);
    bg1SkyVar = loadRgbaTexture(r, baseDir + "/west/" + bgTag + "_skyvar.rgba");
    if (bg1SkyVar) SDL_SetTextureBlendMode(bg1SkyVar, SDL_BLENDMODE_BLEND);
    westGaps_ |= !bg1SkyVar && lean::on && imageExists(baseDir + "/west/" + bgTag + "_skyvar.rgba");
    letGo(bones);
    if (stageNum == 14 && imageExists(baseDir + "/west/BOSS8_BONES.rgba")) bones = loadRgbaTexture(r, baseDir + "/west/BOSS8_BONES.rgba");
    if (bones) SDL_SetTextureBlendMode(bones, SDL_BLENDMODE_BLEND);
    letGo(marquisFall); letGo(hallRuin);
    if (stageNum == 19 && imageExists(baseDir + "/west/MARQUIS_FALL.rgba")) marquisFall = loadRgbaTexture(r, baseDir + "/west/MARQUIS_FALL.rgba");
    if (stageNum == 20 && imageExists(baseDir + "/west/HALL_RUIN.rgba")) hallRuin = loadRgbaTexture(r, baseDir + "/west/HALL_RUIN.rgba");
    for (SDL_Texture* t : { marquisFall, hallRuin }) if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    letGo(westLight);
    westLight = loadRgbaTexture(r, baseDir + "/west/" + bgTag + "_light.rgba");
    for (SDL_Texture*& e : earth) if (e) { SDL_DestroyTexture(e); e = nullptr; }
    earthTop.clear();
    if (std::ifstream ef(gamedir::at(baseDir + "/west/" + bgTag + "_earth.top"), std::ios::binary); ef) {
        earthTop.resize((size_t)bg1Map.width * 2);
        ef.read(reinterpret_cast<char*>(earthTop.data()), (std::streamsize)(earthTop.size() * 2));
        if (!ef) earthTop.clear();
        else for (int k = 0; k < (uhrEnabled_ || !lean::on ? 2 : 1); ++k) earth[k] = loadRgbaTexture(r, baseDir + (k ? "/west_uhr/" : "/west/") + bgTag + "_earth.rgba");
        if (!earth[0]) earthTop.clear();
    }
    if (westLight) SDL_SetTextureBlendMode(westLight, SDL_BLENDMODE_BLEND);
    letGo(bg1Glass);
    std::fill(std::begin(glassTile), std::end(glassTile), false);
    const std::string gp = baseDir + "/west/" + bgTag + "_glass.rgba";
    ImageFile gi;
    if (loadImage(gp, gi) && gi.w == 512 && gi.h == 256) {
        for (int t = 0; t < 256; ++t) {
            const int x0 = (t % 16) * 32, y0 = (t / 16) * 16;
            for (int y = 0; y < 16 && !glassTile[t]; ++y)
                for (int x = 0; x < 32; ++x)
                    if (gi.px[((size_t)(y0 + y) * gi.w + x0 + x) * 4 + 3] != 0) { glassTile[t] = true; break; }
        }
        bg1Glass = loadRgbaTexture(r, gp);
        if (bg1Glass) SDL_SetTextureBlendMode(bg1Glass, SDL_BLENDMODE_BLEND);
        else std::fill(std::begin(glassTile), std::end(glassTile), false);
    }
    if (!loadedEnemyBase_.empty()) buildAnimCells(r, baseDir, stageNum, loadedEnemyBase_ + "M");
}

bool Assets::loadDual(SDL_Renderer* r, DualTexture& dst, const std::string& baseDir, const std::string& file) {
    if (lean::on) {
        dst.from[1] = baseDir + "/west/" + file; dst.from[0] = baseDir + "/orig/" + file;
        return imageSize(dst.from[edition_ != 0], dst.w, dst.h) || imageSize(dst.from[edition_ == 0], dst.w, dst.h);
    }
    dst.texWest = loadRgbaTexture(r, baseDir + "/west/" + file, &dst.w, &dst.h);
    dst.texOrig = loadRgbaTexture(r, baseDir + "/orig/" + file);
    return dst.texWest && dst.texOrig;
}

SDL_Texture* Assets::negativeOf(SDL_Renderer* r, const std::string& path) {
    ImageFile im;
    if (!imageExists(path) || !loadStageImage(path, im)) return nullptr;
    if (path.find("/west_uhr/") != std::string::npos) tones::fix(path, im);
    for (size_t i = 0; i + 3 < im.px.size(); i += 4) for (int c = 0; c < 3; ++c) im.px[i + c] = (uint8_t)((255 - im.px[i + c]) & 0xF8);
    SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)im.w, (int)im.h);
    if (t) { SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_UpdateTexture(t, nullptr, im.px.data(), (int)im.w * 4); }
    return t;
}

bool Assets::loadHeroine(SDL_Renderer* r, const std::string& baseDir, const std::string& name) {
    if (heroineNow_ == name) return true;
    heroineNow_ = name;
    static const char* const kPart[3] = { "_body", "_arm", "_win" };
    bool ok = true;
    for (int i = 0; i < 3; ++i) {
        SpriteBank& b = heroine[i];
        for (SDL_Texture* t : { b.texWest, b.texOrig, b.silWest, b.silOrig }) if (t) SDL_DestroyTexture(t);
        b = SpriteBank{};
        ok &= loadBank(r, b, baseDir, name + kPart[i]);
    }
    return ok;
}

bool Assets::loadBank(SDL_Renderer* r, SpriteBank& dst, const std::string& baseDir, const std::string& name) {
    // Rusty without the cape that was painted into her sheet: it is a layer of its own (cape.h, tools/west_cape.py)
    std::string west = baseDir + "/west/" + name + "_bare.rgba";
    if ((name != "PAGE0" && name != "SLANT") || !imageExists(west) || !imageExists(baseDir + "/west/CAPE.rgba")) west = baseDir + "/west/" + name + ".rgba";
    const bool needSil = (name == "PAGE0" || name == "SLANT" || name == "PAGE2" ||
                          name.rfind("PAGE3_", 0) == 0 || name.rfind("BOSS", 0) == 0 ||
                          name.rfind("LASTBOSS", 0) == 0 || name.rfind("BG5_", 0) == 0 || name.rfind("ACTOR", 0) == 0);
    dst.wantsSil = needSil;
    if (lean::on) {
        dst.from[1] = west; dst.from[0] = baseDir + "/orig/" + name + ".rgba";
        if (!imageExists(dst.from[0]) && !imageExists(west)) return false;
        if (edition_ >= 0) { dst.tex(edition_ != 0); dst.sil(edition_ != 0); }
    } else if (needSil) {
        loadRgbaTexturePair(r, west, dst.texWest, dst.silWest);
        loadRgbaTexturePair(r, baseDir + "/orig/" + name + ".rgba", dst.texOrig, dst.silOrig);
    } else {
        dst.texWest = loadRgbaTexture(r, west);
        dst.texOrig = loadRgbaTexture(r, baseDir + "/orig/" + name + ".rgba");
    }
    if (!lean::on && (!dst.texWest || !dst.texOrig)) return false;
    if (!lean::on && (name.rfind("BOSS", 0) == 0 || name.rfind("LASTBOSS", 0) == 0) && (dst.negWest = negativeOf(r, west)) != nullptr) {
        SDL_Texture* hi = negativeOf(r, baseDir + "/west_uhr/" + name + ".rgba");
        int w = 0, h = 0, hw = 0, hh = 0;
        SDL_QueryTexture(dst.negWest, nullptr, nullptr, &w, &h); if (hi) SDL_QueryTexture(hi, nullptr, nullptr, &hw, &hh);
        if (hi && hw == w && hh == h * 2) SDL_SetTextureUserData(dst.negWest, hi); else if (hi) SDL_DestroyTexture(hi);
    }
    std::ifstream mf(gamedir::at(baseDir + "/meta/" + name + ".meta"));
    if (!mf) return false;
    int count = 0;
    mf >> count;
    dst.frames.resize(count);
    for (int i = 0; i < count; ++i) {
        mf >> dst.frames[i].x >> dst.frames[i].y >> dst.frames[i].w >> dst.frames[i].h >> dst.frames[i].ax;
    }
    // GRPEGC service 05 (JO 0x7A5) puts a sprite at column x - w/16, i.e. centred on whole 8 px columns. The .meta
    // anchor is a body-centre guess made for Rusty's own frames; multi-part boss and clear-scene sprites need the
    // original rule or their parts drift apart.
    // The enemy banks too (BG5_*: the 17 parts of the spider queen stood up to 14 px apart; raft ends, lift floor).
    if (name.rfind("BOSS", 0) == 0 || name.rfind("LASTBOSS", 0) == 0 || name.rfind("CLEAR", 0) == 0 ||
        name.rfind("BG5_", 0) == 0 || name.rfind("PAGE3_", 0) == 0 || name.rfind("ACTOR", 0) == 0 || name == "PAGE2") {
        for (auto& f : dst.frames) f.ax = (f.w / 16) * 8;
    }
    return true;
}

bool Assets::loadMap(StageMap& map, const std::string& path) {
    std::ifstream f(gamedir::at(path), std::ios::binary);
    if (!f) return false;
    uint16_t mw = 0, mh = 0;
    f.read(reinterpret_cast<char*>(&mw), 2);
    f.read(reinterpret_cast<char*>(&mh), 2);
    map.width = mw;
    map.height = mh;
    size_t sz = (size_t)mw * mh;
    map.tiles.resize(sz);
    map.flags.resize(sz);
    f.read(reinterpret_cast<char*>(map.tiles.data()), sz);
    f.read(reinterpret_cast<char*>(map.flags.data()), sz);
    return (bool)f;
}

bool Assets::loadAll(SDL_Renderer* r, const std::string& baseDir) {
    bool ok = true;
    lean::on = platform::traits().oneEdition; leanOwner = this; leanRen = r;
    for (DualTexture* d : { &bg1Tiles, &bg1TilesSky, &objectsSheet, &tileAnim }) d->dots = true;
    ok &= loadBank(r, page0, baseDir, "PAGE0");
    if (uhrEnabled_) loadGlobalUhr(r, baseDir);
    loadBank(r, slant, baseDir, "SLANT");
    if (const std::string dp = baseDir + "/west/DEATH.rgba"; imageExists(dp)) death = loadRgbaTexture(r, dp);
    ok &= loadBank(r, page1, baseDir, "PAGE1");
    ok &= loadBank(r, page2, baseDir, "PAGE2");
    loadBank(r, kime, baseDir, "KIME");
    ok &= loadStageAssets(r, baseDir, 1);

    ok &= loadDual(r, title, baseDir, "TITLE.rgba");
    ok &= loadDual(r, vs1, baseDir, "VS1_00.rgba");
    ok &= loadDual(r, vs1Portraits[0], baseDir, "VS1_01.rgba");
    ok &= loadDual(r, vs1Portraits[1], baseDir, "VS1_02.rgba");
    ok &= loadDual(r, vs1Portraits[2], baseDir, "VS1_03.rgba");
    ok &= loadDual(r, vs1Portraits[3], baseDir, "VS1_04.rgba");
    ok &= loadDual(r, vs2Bg, baseDir, "VS2_00.rgba");
    ok &= loadDual(r, vs2Vamp, baseDir, "VS2_01.rgba");
    ok &= loadDual(r, vs2Rusty, baseDir, "VS2_02.rgba");
    ok &= loadDual(r, objectsSheet, baseDir, "OBJECTS.rgba");
    if (platform::traits().keepsAllArt && !lean::on)
        for (int i = 0; i < 53; ++i) {
            char fn[32];
            std::snprintf(fn, sizeof(fn), "op_%02d.rgba", i);
            ok &= loadDual(r, openingScenes[i], baseDir, fn);
        }
    ok &= loadDual(r, mapcas, baseDir, "MAPCAS.rgba");
    ok &= loadDual(r, worldMap, baseDir, "WORLDMAP.rgba");
    ok &= loadDual(r, clabLogo, baseDir, "CLAB_LOGO.rgba");
    loadDual(r, ucLogo, baseDir, "UCLOGO.rgba");   // optional
    loadDual(r, bezel43, baseDir, "BEZEL_4_3.rgba");   // optional: a pack without a frame leaves it out

    ok &= font.load(r, baseDir + "/font_10x14.rgba", baseDir + "/meta/font_chars.txt");
    font.loadWest(r, baseDir + "/font_west.rgba");   // optional
    gothicFont.load(r, baseDir + "/gothic_font.rgba", baseDir + "/meta/gothic_font.txt");
    cardFont.load(r, baseDir + "/card_font.rgba", baseDir + "/meta/card_font.txt");   // optional
    creditsFont.load(r, baseDir + "/credits_font.rgba", baseDir + "/meta/credits_font.txt");
    clabMark = loadRgbaTexture(r, baseDir + "/CLAB_MARK.rgba");
    creditsBold.load(r, baseDir + "/credits_fontb.rgba", baseDir + "/meta/credits_fontb.txt");
    return ok;
}

bool Assets::loadStageAssets(SDL_Renderer* r, const std::string& baseDir, int stageNum) {
    stageNum = gamedir::mapNumber(stageNum);
    if (prefetchThread_) {
        // Stop background pre-decoder cleanly; keep already-decoded images if they match this stage!
        prefetchCancel_.store(true, std::memory_order_relaxed);
        SDL_WaitThread(prefetchThread_, nullptr);
        prefetchThread_ = nullptr;
        if (prefetchStage_ != stageNum || prefetchUhr_ != uhrEnabled_) { prefetched_.clear(); prefetchedRaw_.clear(); platform::forgetFiles(); }
        prefetchStage_ = 0;
        prefetchList_.clear();
    } else if (prefetchStage_ != stageNum) {
        prefetched_.clear(); prefetchedRaw_.clear(); platform::forgetFiles();
        prefetchStage_ = 0;
    }
    if (loadedStageNum_ == stageNum && (lean::on || bg1Tiles.texWest != nullptr)) {
        // Same map again (new game, continue): the textures stay, but play changes the tiles (opened gate, collapsed
        // house, broken walls), so the map itself always restarts from the file's contents.
        bg1Map = pristineMap_;
        bg1SkyMask = pristineSky_;
        return true;
    }
    loadedStageNum_ = 0;                                       // until it is whole
    if (lean::on && backdropOf(stageNum) != loadedBackdropId_) dropWestStage();        // the old one makes room before the new one comes

    auto killBank = [](SpriteBank& b) {
        if (b.texWest) SDL_DestroyTexture(b.texWest);
        if (b.texOrig) SDL_DestroyTexture(b.texOrig);
        if (b.silWest) SDL_DestroyTexture(b.silWest);
        if (b.silOrig) SDL_DestroyTexture(b.silOrig);
        if (b.negWest) { if (SDL_Texture* h = uhr::twin(b.negWest)) SDL_DestroyTexture(h); SDL_DestroyTexture(b.negWest); b.negWest = nullptr; }
        b.silWest = b.silOrig = nullptr;
        b.texWest = b.texOrig = nullptr;
        b.from[0].clear(); b.from[1].clear();
        b.frames.clear();
    };
    auto killDual = [](DualTexture& d) {
        if (d.texWest) SDL_DestroyTexture(d.texWest);
        if (d.texOrig) SDL_DestroyTexture(d.texOrig);
        d.texWest = d.texOrig = nullptr;
    };

    killDual(bg1Tiles); killDual(bg1TilesSky);
    if (stageNum != 7) killBank(bg5_2Spr);
    if (stageNum != 8) killBank(bg5_3Spr);
    if (!platform::traits().keepsAllArt) {
        clearOpeningCache();
        for (auto& kv : cutsceneCache) killDual(kv.second);
        cutsceneCache.clear();
    }

    bool ok = true;
    std::string bgTag = "BG" + gamedir::mapFile(stageNum);
    ok &= loadDual(r, bg1Tiles, baseDir, bgTag + "_tiles.rgba");
    ok &= loadDual(r, bg1TilesSky, baseDir, bgTag + "_tiles_sky.rgba");
    if (lean::on && edition_ >= 0) { bg1Tiles.tex(edition_ != 0); bg1TilesSky.tex(edition_ != 0); }      // the ground first: without it nothing can be played
    ok &= loadMap(bg1Map, baseDir + "/meta/" + bgTag + ".map");
    loadFarPlanes(r, baseDir, stageNum);
    {
        std::ifstream sf(gamedir::at(baseDir + "/meta/" + bgTag + "_sky.var"), std::ios::binary);
        uint16_t late[256] = {};   // tiles a STORY script lays down and the map does not hold (tools/cut_openings.py)
        bg1SkyMask.assign((size_t)bg1Map.width * bg1Map.height, 0);
        if (sf) sf.read(reinterpret_cast<char*>(bg1SkyMask.data()), bg1SkyMask.size() * 2);   // little-endian u16
        if (sf) sf.read(reinterpret_cast<char*>(late), sizeof(late));
        if (!imageExists(baseDir + "/west/" + bgTag + "_skyvar.rgba")) std::fill(bg1SkyMask.begin(), bg1SkyMask.end(), (uint16_t)0);
        // Map 11, the grove of boss 7 (columns 460..479 of the upper half): the original has nothing to the left of it, and 16:9
        // shows 72 px more. Trees and wall repeat every six columns; of the three repeats the last one has mountains that meet column 460.
        auto growGrove = [&](auto& cells) {
            for (size_t row = 0; row < 12; ++row) for (size_t col = 457; col < 460; ++col)
                if (row * bg1Map.width + col + 18 < cells.size()) cells[row * bg1Map.width + col] = cells[row * bg1Map.width + col + 18];
        };
        const bool grove = stageNum == 11 && bg1Map.width == 480;
        if (grove) { growGrove(bg1Map.tiles); growGrove(bg1SkyMask); }
        pristineMap_ = bg1Map;
        pristineSky_ = bg1SkyMask;
        // inner maps with a backdrop: the cut-out goes with the tile, wherever a STORY script puts it
        skyByTile.clear();
        if (stageNum == 2 || (stageNum >= 6 && stageNum <= 10) || stageNum == 12) {
            skyByTile.assign(256, 0);
            for (size_t i = 0; i < bg1SkyMask.size(); ++i) if (bg1SkyMask[i]) skyByTile[bg1Map.tiles[i]] = bg1SkyMask[i];
            for (int t = 0; t < 256; ++t) if (late[t]) skyByTile[t] = late[t];
        }
        if (uhrCells) { SDL_DestroyTexture(uhrCells); uhrCells = nullptr; } if (uhrCellsNeg) { SDL_DestroyTexture(uhrCellsNeg); uhrCellsNeg = nullptr; }
        if (uhrLight) { SDL_DestroyTexture(uhrLight); uhrLight = nullptr; }
        if (!saveStone) saveStone = loadRgbaTexture(r, baseDir + "/west/SAVE.rgba");   // checkpoint (tools/uhr_save.py)
        if (!throwArt) throwArt = loadRgbaTexture(r, baseDir + "/west/THROW.rgba");
        if (!westKeys) westKeys = loadRgbaTexture(r, baseDir + "/west/KEYS.rgba");
        if (!subItems) subItems = loadRgbaTexture(r, baseDir + "/west/SUBITEMS.rgba");
        if (uhrEnabled_ && !westKeysHi) westKeysHi = loadRgbaTexture(r, baseDir + "/west_uhr/KEYS.rgba");
        static const char* kLeaf[3] = { "/orig/DOOR.rgba", "/west/DOOR.rgba", "/west_uhr/DOOR.rgba" };
        for (int i = 0; i < (uhrEnabled_ ? 3 : 2); ++i)
            if (!doorLeaf[i] && (doorLeaf[i] = loadRgbaTexture(r, baseDir + kLeaf[i]))) SDL_SetTextureBlendMode(doorLeaf[i], SDL_BLENDMODE_BLEND);
        if (!hudIcons) hudIcons = loadRgbaTexture(r, baseDir + "/west/HUDICONS.rgba");
        if (saveStone) SDL_SetTextureBlendMode(saveStone, SDL_BLENDMODE_BLEND);
        for (SDL_Texture* t : { westKeys, westKeysHi, hudIcons, subItems }) if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        if (!fire) fire = loadRgbaTexture(r, baseDir + "/west/FIRE.rgba");
        if (uhrEnabled_) loadStageUhr(r, baseDir, stageNum);
        else unloadStageUhr();
    }
    {
        tileAnims.clear();
        std::fill(std::begin(tileAnimOf), std::end(tileAnimOf), (int16_t)-1);
        if (tileAnim.texWest) { SDL_DestroyTexture(tileAnim.texWest); tileAnim.texWest = nullptr; }
        if (tileAnim.texOrig) { SDL_DestroyTexture(tileAnim.texOrig); tileAnim.texOrig = nullptr; }
        tileAnim.from[0].clear(); tileAnim.from[1].clear();
        std::ifstream af(gamedir::at(baseDir + "/meta/" + bgTag + "_anim.txt"));
        int n = 0;
        if (af >> n) {
            for (int i = 0; i < n; ++i) {
                int tile = 0, src = 0, len = 0;
                if (!(af >> tile >> src >> len)) break;
                TileAnim ta; ta.src = src; ta.seq.resize(std::max(0, len));
                for (int& f : ta.seq) af >> f;
                if (tile >= 0 && tile < 256 && !ta.seq.empty()) { tileAnimOf[tile] = (int16_t)tileAnims.size(); tileAnims.push_back(ta); }
            }
            bool needAtlas = false;
            for (const auto& ta : tileAnims) needAtlas |= (ta.src == 0);
            if (needAtlas) loadDual(r, tileAnim, baseDir, bgTag + "_anim.rgba");
            if (tileAnim.texWest) SDL_SetTextureBlendMode(tileAnim.texWest, SDL_BLENDMODE_BLEND);
        }
    }
    {
        bg1Collapse = MapCollapse{};
        std::ifstream cf(gamedir::at(baseDir + "/meta/" + bgTag + "_collapse.bin"), std::ios::binary);
        uint16_t h[10] = {};
        if (cf && cf.read(reinterpret_cast<char*>(h), sizeof(h)) && h[0] == 0x3243) {
            MapCollapse c;
            c.frames = h[1]; c.w = h[2]; c.h = h[3]; c.dstCol = h[4]; c.dstRow = h[5];
            c.trigKind = h[6]; c.trigCol = h[7];
            c.seq.resize(h[8]);
            cf.read(reinterpret_cast<char*>(c.seq.data()), c.seq.size());
            for (int i = 0; i < h[9]; ++i) {
                int16_t q[2] = {};
                cf.read(reinterpret_cast<char*>(q), sizeof(q));
                c.quake.emplace_back(q[0], q[1]);
            }
            c.data.resize((size_t)c.frames * c.frameBytes());
            cf.read(reinterpret_cast<char*>(c.data.data()), c.data.size());
            bool ok = (bool)cf && c.dstCol + c.w <= bg1Map.width && c.dstRow + c.h <= bg1Map.height;
            for (uint8_t f : c.seq) ok = ok && f < c.frames;
            if (ok) bg1Collapse = std::move(c);
        }
    }

    // Map all 20 PC-98 areas (BG1..BG20) to their exact act's enemy banks (PAGE3_1..9 L/R/M), boss & maiden!
    // Keep unchanged banks across submaps of the same stage (e.g. 2->3, 6->7->8, 9->10, 12->13->14, 15->16->17).
    static const int ACT_OF_MAP[21] = {
        0, 1, 2, 2, 3, 4, 5, 5, 5, 6, 6, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10
    };
    int act = stageNum > 20 ? 1 : ACT_OF_MAP[stageNum];
    int enemySet = std::min(act, 9);
    std::string eBase = "PAGE3_" + std::to_string(enemySet);
    if (eBase != loadedEnemyBase_) {
        killBank(page3_1L); killBank(page3_1R); killBank(page3_1M);
        if (!loadBank(r, page3_1L, baseDir, eBase + "L")) loadBank(r, page3_1L, baseDir, "PAGE3_1L");
        if (!loadBank(r, page3_1R, baseDir, eBase + "R")) loadBank(r, page3_1R, baseDir, "PAGE3_1R");
        if (!loadBank(r, page3_1M, baseDir, eBase + "M")) loadBank(r, page3_1M, baseDir, "PAGE3_1M");
        loadedEnemyBase_ = eBase;
    }

    // another game: its enemies draw from four sheets of their own, one set a stage (game.cfg: map1=stage,..)
    std::string cast = stageNum > 20 ? gamedir::line("cast" + gamedir::mapFile(stageNum)) : "";     // the room of a boss has its own
    if (cast.empty() && stageNum > 20) cast = std::to_string(std::atoi(gamedir::line("map" + gamedir::mapFile(stageNum)).c_str()));
    if (cast != loadedCast_) {
        for (int i = 2; i <= 5; ++i) {
            killBank(actors[i]);
            if (!cast.empty()) ok &= loadBank(r, actors[i], baseDir, "ACTOR" + cast + "_" + std::to_string(i));
        }
        loadedCast_ = cast;
    }
    if (stageNum == 7 && !bg5_2Spr.texWest) loadBank(r, bg5_2Spr, baseDir, "BG5_2SPR");
    if (stageNum == 8 && !bg5_3Spr.texWest) loadBank(r, bg5_3Spr, baseDir, "BG5_3SPR");
    if (!lean::on || edition_ == 1) loadWestStage(r, baseDir, stageNum); else dropWestStage();

    // Exact per-map Boss banks verified from Ghidra STORY1..10.COM!
    const char* bL = "BOSS1";
    const char* bR = "";
    const char* bM = "";
    switch (act) {
        case 1:  bL = "BOSS1"; break;
        case 2:  bL = "BOSS2_L"; bR = "BOSS2_R"; bM = "BOSS2_M"; break;
        case 3:  bL = "BOSS3_L"; bR = "BOSS3_R"; bM = "BOSS3_M"; break;
        case 4:  bL = "BOSS4_L"; bR = "BOSS4_R"; bM = "BOSS4_M"; break;
        case 5:  bL = "BG5_3SPR"; break;
        case 6:  bL = "BOSS6_L"; bR = "BOSS6_R"; bM = "BOSS6_M"; break;
        case 7:  bL = "BOSS7"; break;
        case 8:  bL = "BOSS8_L"; bR = "BOSS8_R"; bM = "BOSS8_M"; break;
        case 9:  bL = "BOSS4_L"; bR = "BOSS4_R"; bM = "BOSS4_M"; break; // round 9 Mary: ENEMY9 0x2F uses the BOSS4 banks
        case 10:
            if (stageNum == 18)      { bL = "BOSS10_L"; bR = "BOSS10_R"; bM = "BOSS10_M"; }
            else if (stageNum == 19) { bL = "BOSS11_L"; bR = "BOSS11_R"; bM = "BOSS11_M"; }
            else                     { bL = "LASTBOSS"; bR = "BOSS11_R"; }   // and the Marquis as he was, for the eclipse
            break;
        default: break;
    }
    if (loadedBossL_ != bL) {
        killBank(boss1);
        if (!loadBank(r, boss1, baseDir, bL)) loadBank(r, boss1, baseDir, "BOSS1");
        loadedBossL_ = bL;
    }
    if (loadedBossR_ != bR) {
        killBank(boss1R);
        if (bR[0] != '\0') loadBank(r, boss1R, baseDir, bR);
        loadedBossR_ = bR;
    }
    if (loadedBossM_ != bM) {
        killBank(boss1M);
        if (bM[0] != '\0') loadBank(r, boss1M, baseDir, bM);
        loadedBossM_ = bM;
    }

    static const char* CLEAR_N[11] = { "", "CLEAR1", "CLEAR2", "CLEAR3", "", "CLEAR5", "CLEAR6", "CLEAR7", "CLEAR8", "", "CLEAR10" };
    if (loadedClear_ != CLEAR_N[act]) {
        killBank(clearBank);
        if (CLEAR_N[act][0] != '\0') loadBank(r, clearBank, baseDir, CLEAR_N[act]);
        loadedClear_ = CLEAR_N[act];
    }

    // JO.EXE 0x62BF: round-clear picture = table@0x110BE[round-1] (rounds 4/9: villain, 10: Ryoko).
    static const char* GIRL_N[11] = { "", "GIRL1A.rgba", "GIRL2A.rgba", "GIRL3A.rgba", "GATOO.rgba", "GIRL5A.rgba", "GIRL6A.rgba", "GIRL7A.rgba", "GIRL8A.rgba", "MARRY.rgba", "RYOKO.rgba" };
    if (loadedGirl_ != GIRL_N[act]) {
        killDual(girl1);
        if (!loadDual(r, girl1, baseDir, GIRL_N[act])) loadDual(r, girl1, baseDir, "GIRL1A.rgba");
        loadedGirl_ = GIRL_N[act];
    }

    if (lean::on && edition_ >= 0) for (DualTexture* d : { &bg1Tiles, &bg1TilesSky, &objectsSheet, &tileAnim }) d->tex(edition_ != 0);
    loadedStageNum_ = stageNum; stageAt_ = lean::now;
    prefetched_.clear(); prefetchedRaw_.clear(); platform::forgetFiles();
    std::printf("[Assets] Loaded Map %d/20 (%s: %dx%d, act=%d, boss=%s/%s, enemies=%sL/R/M)\n",
                stageNum, bgTag.c_str(), bg1Map.width, bg1Map.height, act, bL, bM, eBase.c_str());
    return ok;
}

// Western edition: the static picture of an animated tile is only a placeholder (red arrows on the clock tower's gears
// and belts, which the STORY script overwrites every tick). Two cases drew it wrong: a cell with a sky cut-out showed
// the placeholder's cut-out instead of the animation, and frames taken from a sprite bank keep a black background on
// the western navy tiles. Both are composed here per (tile, sky slot) and frame.
void Assets::buildAnimCells(SDL_Renderer* r, const std::string& baseDir, int stageNum, const std::string& bankM) {
    animCellOf.clear();
    if (animCells) { SDL_DestroyTexture(animCells); animCells = nullptr; }
    if (tileAnims.empty()) return;
    struct Px { uint32_t w = 0, h = 0; std::vector<uint8_t> d; };
    auto load = [&](const std::string& name) {
        Px p; ImageFile im;
        if (loadImage(baseDir + name, im)) { tones::fix(baseDir + name, im); p.w = im.w; p.h = im.h; p.d = std::move(im.px); }
        return p;
    };
    const std::string tag = "BG" + gamedir::mapFile(stageNum);
    const Px skyv = load("/west/" + tag + "_skyvar.rgba"), atlas = load("/west/" + tag + "_anim.rgba");
    const Px bank1 = load("/west/" + bankM + ".rgba"), bank2 = stageNum == 8 ? load("/west/BG5_3SPR.rgba") : Px{};
    static const uint8_t kNavy[3] = { 10, 12, 34 };   // PC-98 black in westernize_stage_palette
    std::vector<uint8_t> out, outHi;                   // 32 x 16 RGBA cells one after another; the same on 400 lines
    // Ultra-HiRez: the twin of the sheet, cell for cell, from the redrawn sources (tools/uhr_tiles.py, uhr_beasts.py)
    const std::string hiBank = stageNum == 8 ? "/west_uhr/BG5_3SPR.rgba" : "/west_uhr/" + bankM + ".rgba";
    const Px hTiles = uhrEnabled_ ? load("/west_uhr/" + tag + "_tiles.rgba") : Px{};
    const Px hSky   = uhrEnabled_ ? load("/west_uhr/" + tag + "_skyvar.rgba") : Px{};
    const Px hAtlas = uhrEnabled_ ? load("/west_uhr/" + tag + "_anim.rgba") : Px{};
    const Px hBank  = uhrEnabled_ ? load(hiBank) : Px{};
    bool hi = uhrEnabled_ && !hTiles.d.empty();
    uint8_t hiBlack[3] = { 10, 12, 34 };
    if (hi) {   // the black of the redrawn map: its most frequent dark colour
        std::unordered_map<uint32_t, int> seen;
        int most = 0;
        for (size_t q = 0; q + 3 < hTiles.d.size(); q += 4 * 7) {
            const uint8_t* s = &hTiles.d[q];
            if (s[3] < 128 || s[0] + s[1] + s[2] > 90) continue;
            const int n = ++seen[(uint32_t)s[0] << 16 | (uint32_t)s[1] << 8 | s[2]];
            if (n > most) { most = n; for (int c = 0; c < 3; ++c) hiBlack[c] = s[c]; }
        }
    }
    int cells = 0;
    for (size_t i = 0; i < bg1Map.tiles.size() && i < bg1SkyMask.size(); ++i) {
        const uint8_t tid = bg1Map.tiles[i];
        const int ai = tileAnimOf[tid];
        if (ai < 0) continue;
        const TileAnim& ta = tileAnims[(size_t)ai];
        const uint16_t sky = bg1SkyMask[i];
        if (sky == 1 || (sky == 0 && ta.src == 0)) continue;   // open sky draws nothing; STORY frames already match
        const uint32_t key = ((uint32_t)tid << 16) | sky;
        if (animCellOf.count(key)) continue;
        AnimCell ac;
        ac.first = cells;
        const Px& src = ta.src == 0 ? atlas : (ta.src == 1 ? bank1 : bank2);
        bool good = !src.d.empty();
        for (int f : ta.seq) {
            if (!good) break;
            if (std::find(ac.frames.begin(), ac.frames.end(), f) != ac.frames.end()) continue;
            int fx = (f % 16) * 32, fy = (f / 16) * 16;
            if (ta.src != 0) {
                const SpriteBank& bk = ta.src == 1 ? page3_1M : bg5_3Spr;
                if (f < 0 || f >= (int)bk.frames.size() || bk.frames[(size_t)f].w != 32 || bk.frames[(size_t)f].h != 16) { good = false; break; }
                fx = bk.frames[(size_t)f].x;
                fy = bk.frames[(size_t)f].y;
            }
            if (fx + 32 > (int)src.w || fy + 16 > (int)src.h) { good = false; break; }
            const int sx = sky ? ((sky - 1) % 32) * 32 : 0, sy = sky ? ((sky - 1) / 32) * 16 : 0;
            const bool cut = sky > 1 && !skyv.d.empty() && sx + 32 <= (int)skyv.w && sy + 16 <= (int)skyv.h;
            for (int y = 0; y < 16; ++y)
                for (int x = 0; x < 32; ++x) {
                    const uint8_t* s = &src.d[((size_t)(fy + y) * src.w + fx + x) * 4];
                    const bool back = s[3] < 128 || (s[0] <= 12 && s[1] <= 12 && s[2] <= 34);
                    uint8_t a = 255;
                    if (back && cut) {
                        const uint8_t* v = &skyv.d[((size_t)(sy + y) * skyv.w + sx + x) * 4];
                        if (v[3] < 128 || (v[0] > 140 && v[1] < 70 && v[2] < 80)) a = 0;   // sky, or the arrow drawn over it
                    }
                    for (int c = 0; c < 3; ++c) out.push_back(back ? kNavy[c] : s[c]);
                    out.push_back(a);
                }
            const Px& hs = ta.src == 0 ? hAtlas : hBank;
            if (hi && (hs.d.empty() || hs.w != src.w || hs.h != src.h * 2 || (cut && (hSky.w != skyv.w || hSky.h != skyv.h * 2)))) hi = false;
            for (int y = 0; hi && y < 32; ++y)
                for (int x = 0; x < 32; ++x) {
                    const uint8_t* s = &hs.d[((size_t)(fy * 2 + y) * hs.w + fx + x) * 4];
                    const bool back = s[3] < 128 || s[0] + s[1] + s[2] <= hiBlack[0] + hiBlack[1] + hiBlack[2];
                    uint8_t a = 255;
                    if (back && cut) {
                        const uint8_t* v = &skyv.d[((size_t)(sy + y / 2) * skyv.w + sx + x) * 4];
                        const uint8_t* w = &hSky.d[((size_t)(sy * 2 + y) * hSky.w + sx + x) * 4];
                        if (w[3] < 128 || (v[0] > 140 && v[1] < 70 && v[2] < 80)) a = 0;
                    }
                    for (int c = 0; c < 3; ++c) outHi.push_back(back ? hiBlack[c] : s[c]);
                    outHi.push_back(a);
                }
            ac.frames.push_back(f);
            ++cells;
        }
        if (good) animCellOf[key] = ac;
    }
    if (animCellOf.empty()) return;
    const int rows = (cells + 15) / 16;
    auto sheet = [&](const std::vector<uint8_t>& px, int h) -> SDL_Texture* {
        std::vector<uint8_t> img((size_t)512 * rows * h * 4, 0);
        for (int k = 0; k < cells; ++k)
            for (int y = 0; y < h; ++y)
                std::memcpy(&img[(((size_t)(k / 16) * h + y) * 512 + (size_t)(k % 16) * 32) * 4], &px[((size_t)k * h + y) * 128], 128);
        SDL_Texture* tx = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, 512, rows * h);
        if (!tx) return nullptr;
        SDL_SetTextureBlendMode(tx, SDL_BLENDMODE_BLEND);
        SDL_UpdateTexture(tx, nullptr, img.data(), 512 * 4);
        return tx;
    };
    animCells = sheet(out, 16);
    if (!animCells) { animCellOf.clear(); return; }
    if (hi && outHi.size() == out.size() * 2) if (SDL_Texture* tw = sheet(outHi, 32)) SDL_SetTextureUserData(animCells, tw);
}

DualTexture* Assets::getCutsceneTex(SDL_Renderer* r, const std::string& baseDir, const std::string& name) {
    if (name.empty()) return nullptr;
    auto it = cutsceneCache.find(name);
    if (it != cutsceneCache.end()) return &it->second;
    DualTexture dt{};
    if (!loadDual(r, dt, baseDir, name + ".rgba")) return nullptr;
    auto res = cutsceneCache.emplace(name, dt);
    return &res.first->second;
}

void Assets::clearOpeningCache() {
    for (auto& s : openingLru_) {
        if (s.dt.texWest) SDL_DestroyTexture(s.dt.texWest);
        if (s.dt.texOrig) SDL_DestroyTexture(s.dt.texOrig);
    }
    openingLru_.clear();
}

SDL_Texture* Assets::openingTex(SDL_Renderer* r, const std::string& baseDir, int idx, bool western) {
    idx = std::clamp(idx, 0, 52);
    if (lean::on) {      // read when shown, gone soon after (sweep)
        DualTexture& d = openingScenes[idx];
        if (d.from[western].empty()) { char fn[32]; std::snprintf(fn, sizeof(fn), "op_%02d.rgba", idx); loadDual(r, d, baseDir, fn); }
        return d.tex(western);
    }
    if (platform::traits().keepsAllArt) return openingScenes[idx].tex(western);
    ++openingUseTick_;
    for (auto& s : openingLru_) {
        if (s.idx == idx) { s.use = openingUseTick_; return s.dt.tex(western); }
    }
    constexpr size_t kMaxOpeningSlots = 6;
    if (openingLru_.size() >= kMaxOpeningSlots) {
        size_t victim = 0;
        for (size_t i = 1; i < openingLru_.size(); ++i)
            if (openingLru_[i].use < openingLru_[victim].use) victim = i;
        if (openingLru_[victim].dt.texWest) SDL_DestroyTexture(openingLru_[victim].dt.texWest);
        if (openingLru_[victim].dt.texOrig) SDL_DestroyTexture(openingLru_[victim].dt.texOrig);
        openingLru_.erase(openingLru_.begin() + (std::ptrdiff_t)victim);
    }
    char fn[32];
    std::snprintf(fn, sizeof(fn), "op_%02d.rgba", idx);
    OpeningSlot slot;
    slot.idx = idx;
    slot.use = openingUseTick_;
    loadDual(r, slot.dt, baseDir, fn);
    SDL_Texture* out = slot.dt.tex(western);
    openingLru_.push_back(slot);
    return out;
}

void Assets::destroy() {
    cancelPrefetch();
    if (prefetchMtx_) { SDL_DestroyMutex(prefetchMtx_); prefetchMtx_ = nullptr; }
    auto killBank = [](SpriteBank& b) {
        if (b.texWest) SDL_DestroyTexture(b.texWest);
        if (b.texOrig) SDL_DestroyTexture(b.texOrig);
        if (b.silWest) SDL_DestroyTexture(b.silWest);
        if (b.silOrig) SDL_DestroyTexture(b.silOrig);
        if (b.negWest) { if (SDL_Texture* h = uhr::twin(b.negWest)) SDL_DestroyTexture(h); SDL_DestroyTexture(b.negWest); b.negWest = nullptr; }
        b.silWest = b.silOrig = nullptr;
        b.texWest = b.texOrig = nullptr;
    };
    auto killDual = [](DualTexture& d) {
        if (d.texWest) SDL_DestroyTexture(d.texWest);
        if (d.texOrig) SDL_DestroyTexture(d.texOrig);
        d.texWest = d.texOrig = nullptr;
    };
    killBank(page0); killBank(slant); killBank(page1); killBank(page2);
    killBank(page3_1L); killBank(page3_1R); killBank(page3_1M);
    killBank(boss1); killBank(boss1R); killBank(boss1M);
    killBank(bg5_2Spr); killBank(bg5_3Spr); killBank(kime); killBank(clearBank);
    for (SDL_Texture*& g : giant) if (g) { SDL_DestroyTexture(g); g = nullptr; }
    for (FarPlane& p : farPlanes) SDL_DestroyTexture(p.art);
    farPlanes.clear();
    if (bg1SkyVar) { SDL_DestroyTexture(bg1SkyVar); bg1SkyVar = nullptr; }
    if (animCells) { SDL_DestroyTexture(animCells); animCells = nullptr; }
    if (saveStone) { SDL_DestroyTexture(saveStone); saveStone = nullptr; }
    for (SDL_Texture** t : { &throwArt, &subItems, &westKeys, &westKeysHi, &hudIcons, &doorLeaf[0], &doorLeaf[1], &doorLeaf[2] }) if (*t) { SDL_DestroyTexture(*t); *t = nullptr; }
    if (fire) { SDL_DestroyTexture(fire); fire = nullptr; }
    if (uhrCells) { SDL_DestroyTexture(uhrCells); uhrCells = nullptr; } if (uhrCellsNeg) { SDL_DestroyTexture(uhrCellsNeg); uhrCellsNeg = nullptr; }
    if (uhrLight) { SDL_DestroyTexture(uhrLight); uhrLight = nullptr; }
    if (bones) { SDL_DestroyTexture(bones); bones = nullptr; }
    letGo(marquisFall); letGo(hallRuin);
    if (westLight) { SDL_DestroyTexture(westLight); westLight = nullptr; }
    for (SDL_Texture*& e : earth) if (e) { SDL_DestroyTexture(e); e = nullptr; }
    for (auto* set : { &westBackdrop, &westBackdropTall }) {
        for (SDL_Texture* t : *set) SDL_DestroyTexture(t);
        set->clear();
    }
    killDual(bg1Tiles); killDual(bg1TilesSky); killDual(title); killDual(vs1); killDual(girl1);
    killDual(vs2Bg); killDual(vs2Vamp); killDual(vs2Rusty); killDual(objectsSheet);
    killDual(mapcas); killDual(worldMap); killDual(clabLogo); killDual(ucLogo); killDual(bezel43);
    for (int i = 0; i < 4; ++i) killDual(vs1Portraits[i]);
    for (int i = 0; i < 53; ++i) killDual(openingScenes[i]);
    clearOpeningCache();
    for (auto& kv : cutsceneCache) killDual(kv.second);
    cutsceneCache.clear();
    loadedStageNum_ = 0;
    loadedEnemyBase_.clear();
    loadedBossL_.clear(); loadedBossR_.clear(); loadedBossM_.clear();
    loadedClear_.clear(); loadedGirl_.clear();
    loadedBackdropId_ = -1;
    font.destroy();
    gothicFont.destroy();
    cardsJa.destroy();
    bookJa.destroy();
    cardFont.destroy();
    creditsFont.destroy();
    creditsBold.destroy();
    if (clabMark) { SDL_DestroyTexture(clabMark); clabMark = nullptr; }
    if (death) { SDL_DestroyTexture(death); death = nullptr; }
}
