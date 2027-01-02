#pragma once
// The loading screen: Rusty runs through the dark crypt, and as the data comes in the candles light up behind her. One file for every
// platform. All pictures are inside the program (loading_art.h, made by tools/build_loading_art.py), so it stands before the first file
// is read. Painted dot by dot into one picture of 448 x 200; light is a step of the palette, never a veil over the picture.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <fstream>
#include <string>
#include <vector>
#include "image_file.h"
#include "game_folder.h"
#include "loading_art.h"
#include "platform.h"

namespace loading {
constexpr int W = 448, H = 200, TOP = 8, FLOOR = TOP + loading_art::TALL - 7, LEVELS = 6;     // FLOOR: under her boots
inline SDL_Renderer* r = nullptr;
inline SDL_Texture* tex = nullptr;
inline int done = 0, total = 1;
inline Uint32 from = 0, drawn = 0, wait = 0, last = 0, gap = 0, still = 0, spent = 0;
inline float x = 0.0f, lit[16] = {};                      // where she is; since when each candle burns (seconds, 0: dark)
inline bool west = true, pl = true, hurry = false, there = false;
inline std::vector<uint8_t> pic[8];
inline std::vector<uint32_t> px;
inline uint32_t tone[LEVELS][256];

inline void look(bool western, bool polish) { west = western; pl = polish; }
// before the settings are read: the edition and the language of the last time; the very first time the language of the machine
inline bool lookFromSave(const std::string& save) {
    std::ifstream f(save);
    std::string magic;
    int w = 1, l = 1;
    if (f >> magic >> w >> l && magic == "RSTY1994") { look(w != 0, l == 1); return true; }
    look(true, platform::polishMachine());
    return false;
}

// Another game may bring a screen of its own, loading.dat in its folder (made by its build tool): the number of colours and the colours, then
// for each of the seven pictures its width, height and count of bytes (two bytes, two bytes, four) and the runs. Its runners stand one
// under another, CELS cels each; one of them is drawn by lot. A picture of no size is left out.
inline std::vector<uint8_t> own;
inline loading_art::Pic ownPic[7];
inline int runner = 0;
inline const loading_art::Pic* art() { return !own.empty() ? ownPic : west ? loading_art::kW : loading_art::kE; }
inline void readOwn() {
    own.clear(); runner = 0;
    if (gamedir::now.id.empty()) return;
    std::ifstream f(gamedir::root + "/games/" + gamedir::now.id + "/loading.dat", std::ios::binary);
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.empty()) return;
    size_t at = 1 + (size_t)d[0] * 3;
    for (loading_art::Pic& k : ownPic) {
        if (at + 8 > d.size()) return;
        k.w = d[at] | d[at + 1] << 8; k.h = d[at + 2] | d[at + 3] << 8;
        k.size = d[at + 4] | d[at + 5] << 8 | d[at + 6] << 16;
        at += 8;
        if (at + (size_t)k.size > d.size()) return;
        k.data = (const uint8_t*)at; at += (size_t)k.size;
    }
    own = std::move(d);
    for (loading_art::Pic& k : ownPic) k.data = own.data() + (size_t)k.data;
    runner = (int)((Uint32)std::time(nullptr) % (Uint32)std::max(1, ownPic[1].h / (loading_art::CH * loading_art::CELS)));
}

inline void unpack() {
    readOwn();
    using namespace loading_art;
    const Pic* k = art();
    for (int i = 0; i <= WORD_EN; ++i) {
        pic[i].clear(); pic[i].reserve((size_t)k[i].w * k[i].h);
        for (int b = 0; b + 1 < k[i].size; b += 2) pic[i].insert(pic[i].end(), k[i].data[b], k[i].data[b + 1]);
        pic[i].resize((size_t)k[i].w * k[i].h);
    }
    // night, cold, up to the light of a candle; the East has the 4096 colours of the PC-98, the West 32768
    static const float kLight[LEVELS][3] = { { .13f, .14f, .26f }, { .24f, .23f, .36f }, { .42f, .38f, .46f }, { .66f, .57f, .54f }, { .94f, .80f, .66f }, { 1.0f, 1.0f, 1.0f } };
    const int n = !own.empty() ? own[0] : west ? (int)(sizeof kPalW / 3) : (int)(sizeof kPalE / 3), bits = west ? 5 : 4, top = (1 << bits) - 1;
    for (int l = 0; l < LEVELS; ++l) for (int c = 0; c < 256; ++c) {
        uint32_t v = 0xFF;
        for (int q = 0; q < 3; ++q) v = v << 8 | (uint32_t)(c < n ? (int)std::lround((!own.empty() ? own[(size_t)(1 + c * 3 + q)] : (west ? kPalW : kPalE)[c][q]) * kLight[l][q] * top / 255.0f) * 255 / top : 0);
        tone[l][c] = v;
    }
}

// `level`: a step of light for the whole picture, or below 0 the light of the place (never less than `least`)
inline void put(int what, int at, int hgt, int dx, int dy, const std::vector<uint8_t>& light, int level, int least = 0) {
    const auto& k = art()[what];
    const int i0 = std::max(0, -dx), i1 = std::min<int>(k.w, W - dx);
    for (int y = std::max(0, -dy); y < std::min(hgt, H - dy); ++y) {
        const uint8_t* c = &pic[what][(size_t)(at + y) * k.w];
        const uint8_t* l = &light[(size_t)(dy + y) * W];
        uint32_t* o = &px[(size_t)(dy + y) * W];
        for (int i = i0; i < i1; ++i) if (c[i]) o[dx + i] = tone[level >= 0 ? level : std::max<int>(least, l[dx + i])][c[i]];
    }
}

inline void paint(int seen, float dt) {
    using namespace loading_art;
    static const uint8_t kBayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    const float now = SDL_GetTicks() / 1000.0f + 1.0f, left = (W - seen) / 2.0f - 20.0f, right = (W + seen) / 2.0f - 46.0f;
    const float goal = left + (right - left) * std::min(1.0f, (float)done / std::max(1, total));
    const float step = std::clamp(goal - x, 0.0f, std::max(hurry ? 420.0f : 170.0f, (goal - x) * 8.0f) * dt);
    x += step;
    there = x >= right - 1.0f;
    if (step > 0.4f) still = SDL_GetTicks();
    std::vector<uint8_t>& light = pic[7];
    light.assign((size_t)W * H, 0);
    // a candle on every column and one on a stand between two of them
    constexpr int LAMPS = 9;
    int lx[LAMPS], ly[LAMPS];
    for (int i = 0; i < LAMPS; ++i) { const bool stand = i % 2; lx[i] = i * BAY / 2 + 36; ly[i] = stand ? FLOOR - 58 : TOP + 62; if (!lit[i] && x > lx[i] - 6) lit[i] = now; }
    static uint8_t fall[256];                              // brightness in sixteenths of a step, by the square of the distance
    if (!fall[0]) for (int d = 0; d < 256; ++d) fall[d] = (uint8_t)((1.0f - std::sqrt(d / 256.0f)) * 1.5f * (LEVELS - 2) * 16.0f + .5f);
    const auto glow = [&](int cx, int cy, float rad) {
        const int R = (int)rad, from = std::max((W - seen) / 2, cx - R), to = std::min((W + seen) / 2, cx + R + 1);
        const int k = (int)(256.0f * 256.0f / (rad * rad));                              // whole numbers and a table: the 3DS paints this ten times a second beside its reading
        for (int y = std::max(TOP, cy - R); y < std::min(TOP + TALL, cy + R + 1); ++y) {
            const int dy = (y - cy) * (y - cy) * 74 / 64;
            uint8_t* row = &light[(size_t)y * W];
            const uint8_t* mesh = kBayer[y & 3];
            for (int i = from; i < to; ++i) {
                const int d = ((i - cx) * (i - cx) + dy) * k >> 8;
                if (d >= 256) continue;
                const int v = (fall[d] + mesh[i & 3]) >> 4;
                if (v > row[i]) row[i] = (uint8_t)std::min(v, LEVELS - 2);
            }
        }
    };
    const Uint32 beat = SDL_GetTicks() / 110;
    for (int i = 0; i < LAMPS; ++i) if (lit[i]) glow(lx[i], ly[i], (own.empty() ? 88.0f : 150.0f) * std::min(1.0f, (now - lit[i]) * 2.2f + 0.15f) + (float)((beat * 5 + i * 3) % 4) * 2.0f);
    glow((int)x + 14, FLOOR - 50, 34.0f);                  // a little light goes with her
    std::fill(px.begin(), px.end(), 0xFF000000u);
    for (int i = 0; i * art()[HALL].w < W; ++i) put(HALL, 0, TALL, i * art()[HALL].w, TOP, light, -1);
    for (int i = 0; i < LAMPS; ++i) {
        const bool stand = i % 2;
        const auto& k = art()[stand ? STAND : ARM];
        put(stand ? STAND : ARM, 0, k.h, lx[i] - k.w / 2, stand ? FLOOR - k.h - 2 : ly[i] + 7, light, -1, 1);
        if (lit[i] && art()[FLAME].h) put(FLAME, (int)((beat + i) % 3) * 12, 12, lx[i] - 4, stand ? FLOOR - k.h - 14 : ly[i] - 5, light, LEVELS - 1);
    }
    const bool stands = SDL_GetTicks() - still > 260;
    put(RUSTY, runner * CELS * CH + (stands ? CELS - 1 : (int)(x / 11.0f) % (CELS - 1)) * CH, CH, (int)x - CW / 2, FLOOR - CH + 2, light, -1, 3);
    const int word = pl ? WORD_PL : WORD_EN, ww = art()[word].w;
    put(word, 0, 14, (W - ww) / 2 - 8, H - 24, light, LEVELS - 1);
    for (int i = 0; i < (int)(beat / 3 % 4); ++i) for (int y = 0; y < 2; ++y) for (int q = 0; q < 2; ++q) px[(size_t)(H - 15 + y) * W + (W + ww) / 2 - 8 + i * 6 + q] = 0xFFFCE8ACu;
}

inline void draw() {
    int lw = 0, lh = 0, w = 320, h = 200;
    float sx = 1.0f, sy = 1.0f;
    SDL_RenderGetScale(r, &sx, &sy);
    SDL_RenderGetLogicalSize(r, &lw, &lh);                 // of the picture that waits: asked before the place to paint changes
    if (!platform::beginLoadingPicture(r)) return;
    if (lw) SDL_RenderSetLogicalSize(r, 0, 0);
    SDL_RenderSetScale(r, 1.0f, 1.0f);
    SDL_GetRendererOutputSize(r, &w, &h);
    const int k = std::max(1, std::min(w / 320, h / H)), seen = std::min(W, w / k);
    if (!tex) {
        tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, W, H);
        px.resize((size_t)W * H);
        unpack();
        x = (W - seen) / 2.0f - 20.0f;
        std::fill(std::begin(lit), std::end(lit), 0.0f);
        still = SDL_GetTicks();
        if (tex) SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest);
    }
    const Uint32 now = SDL_GetTicks();
    paint(seen, drawn ? std::min(0.25f, (now - drawn) / 1000.0f) : 0.05f);
    drawn = now;
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    if (tex) {
        SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
        SDL_UpdateTexture(tex, nullptr, px.data(), W * 4);
        const SDL_Rect a{ (W - seen) / 2, 0, seen, H }, b{ (w - seen * k) / 2, (h - H * k) / 2, seen * k, H * k };
        SDL_RenderCopy(r, tex, &a, &b);
    }
    SDL_RenderPresent(r);
    if (const char* shot = std::getenv("RUSTY_LOADSHOT")) {   // test: every picture into a file of raw dots
        static int n = 0;
        if (std::FILE* f = std::fopen((std::string(shot) + std::to_string(n++) + ".raw").c_str(), "wb")) { std::fwrite(px.data(), 4, px.size(), f); std::fclose(f); }
    }
    if (lw) SDL_RenderSetLogicalSize(r, lw, lh);
    platform::endLoadingPicture(r);
    SDL_RenderSetScale(r, sx, sy);
}
inline void tick() {
    ++done;
    const Uint32 now = SDL_GetTicks();
    gap = std::max(gap, now - last); last = now;
    if (!r || now - from < wait || (drawn && now - drawn < platform::traits().loadingEvery)) return;
    draw();
    spent += SDL_GetTicks() - now;
}
// `files`: about how many pictures and sounds will be read; `ms`: a load shorter than that shows nothing
inline void begin(SDL_Renderer* ren, int files, Uint32 ms) { r = ren; done = 0; total = files; wait = ms; from = last = SDL_GetTicks(); drawn = gap = spent = 0; loadTick = tick; if (r && ms == 0) draw(); }
inline void end() {
    // the count of files is only about right and a quick disc outruns her: the last steps to the end of the hall, half a second at most
    const int read = done, of = total;
    if (r && tex && drawn) {
        done = total = 1;
        const Uint32 t0 = SDL_GetTicks();
        for (hurry = true; !there && SDL_GetTicks() - t0 < 550;) { draw(); SDL_Delay(8); }
        hurry = false;
    }
    if (std::getenv("RUSTY_LOADLOG")) std::fprintf(stderr, "[load] %d files of %d, %u ms, longest gap %u ms, painting %u ms\n", read, of, (unsigned)(SDL_GetTicks() - from), (unsigned)gap, (unsigned)spent);
    if (tex) SDL_DestroyTexture(tex);
    tex = nullptr; loadTick = nullptr; r = nullptr;
    px = {};
    for (auto& p : pic) p = {};
}
}
