#pragma once
// The card of C-Lab as CLABLOGO.EXE plays it (read from its code): 99 steps of a wave that dies out over 100 lines (sine table of 256 at DS:3C6C,
// 2 x (99 - step) dots wide, one period every `step` lines), 15 bands of 7 lines, the palette over to a white ground with navy letters in 64
// frames, 150 frames of rest, 64 frames down to black. West plays the same story in its own 15 bits: orange chrome on black, then a copper dusk.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace clab {
constexpr float WAVE = 1.55f, HZ = 56.4f, WHITE = WAVE + 64 / HZ, REST = WHITE + 150 / HZ, END = REST + 64 / HZ;   // the wave ran as fast as the machine drew
struct Rgb { int r, g, b; };

inline Rgb mix(Rgb a, Rgb b, int k, int n) { return { (a.r * (n - k) + b.r * k) / n, (a.g * (n - k) + b.g * k) / n, (a.b * (n - k) + b.b * k) / n }; }

inline Rgb ramp(const Rgb* c, int n, float q) {
    const float p = std::clamp(q, 0.0f, 1.0f) * (float)(n - 1); const int i = std::min((int)p, n - 2);
    return mix(c[i], c[i + 1], (int)((p - (float)i) * 64), 64);
}

// mask: the letters alone, white, 195 x 98; they stand at 50,1 in the 320 x 100 picture of the program
inline void draw(SDL_Renderer* r, SDL_Texture* mask, bool west, float t, int W, int H) {
    static const Rgb EAST[16] = { {0,0,0}, {0,10,15}, {2,10,15}, {4,11,15}, {6,12,15}, {8,12,15}, {10,13,15}, {12,14,15}, {15,15,15}, {13,15,14}, {11,15,13}, {9,15,11}, {7,15,10}, {5,15,8}, {3,15,7}, {0,15,5} };
    static const Rgb CHROME[9] = { {120,14,26}, {190,34,30}, {236,84,34}, {252,146,56}, {255,240,206}, {252,176,72}, {226,108,30}, {158,44,22}, {84,12,22} };
    static const Rgb NIGHT[5] = { {28,4,16}, {62,8,24}, {96,18,28}, {52,8,20}, {18,2,12} };
    static const Rgb DUSK[7] = { {0,0,0}, {52,6,22}, {120,24,26}, {186,58,28}, {232,112,40}, {252,176,84}, {255,214,132} };
    const int n = west ? 32 : 64;
    const float in = std::clamp((t - WAVE) / (WHITE - WAVE), 0.0f, 1.0f), out = std::clamp((t - REST) / (END - REST), 0.0f, 1.0f);
    const int k = (int)(in * (float)n), d = (int)(out * (float)n);
    const Rgb black{ 0, 0, 0 };
    auto bits = [&](Rgb c) { if (west) { c.r = (c.r & ~7) | c.r >> 5; c.g = (c.g & ~7) | c.g >> 5; c.b = (c.b & ~7) | c.b >> 5; } else { c.r *= 17; c.g *= 17; c.b *= 17; } return c; };
    auto ground = [&](int y) {
        const float q = 1.0f - std::abs((float)(y - H / 2)) / (float)(H / 2);
        if (west) return ramp(DUSK, 7, (0.14f + 0.86f * q) * (float)(k * (n - d)) / (float)(n * n));    // it dawns through the reds and sets through them
        return mix(mix(black, Rgb{ 15, 15, 15 }, k, n), black, d, n);
    };
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    const int bar = west ? 4 : H;
    for (int y = 0; y < H; y += bar) {
        const Rgb c = bits(ground(y + (west ? bar / 2 : 0)));
        SDL_SetRenderDrawColor(r, (uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b, 255);
        const SDL_Rect b{ -16, y, W + 32, bar };      // past the edges: the 3DS has 8 dots more on each side 
        SDL_RenderFillRect(r, &b);
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    int w = 0, h = 0;
    if (!mask || d >= n || SDL_QueryTexture(mask, nullptr, nullptr, &w, &h) != 0) return;
    const int step = std::clamp((int)(t / WAVE * 99.0f) + 1, 1, 99), amp = (99 - step) * 2, x0 = W / 2 - 160 + 50, y0 = H / 2 - 50 + 1;
    auto off = [&](int row) { return (int)std::lround(127.5 * std::sin(((row * 255 / step) & 255) * 6.283185307 / 256)) * amp / 255; };
    auto line = [&](int i, int dx, int dy, Rgb c, int a = 0, int b = 9999) {      // one line of the letters, from column a to b
        a = std::max(a, 0); b = std::min(b, w); if (b <= a) return;
        SDL_SetTextureColorMod(mask, (uint8_t)c.r, (uint8_t)c.g, (uint8_t)c.b);
        const SDL_Rect s{ a, i, b - a, 1 }, o{ x0 + a + off(i + 1) + dx, y0 + i + dy, b - a, 1 };
        SDL_RenderCopy(r, mask, &s, &o);
    };
    auto face = [&](int i, int up) {                                              // up: lighter, for the edge that takes the light
        if (!west) return bits(mix(mix(EAST[(i + 1) / 7 + 1], Rgb{ 0, 0, std::min((i + 1) / 7, 14 - (i + 1) / 7) }, k, n), black, d, n));
        const float q = (float)i / (float)(h - 1);
        Rgb c = mix(ramp(CHROME, 9, q), ramp(NIGHT, 5, q), k, n);
        if (up) c = mix(c, Rgb{ 255, 226, 170 }, up, 16);
        return bits(mix(c, black, d, n));
    };
    if (west) {
        for (int i = 0; i < h; ++i) {                                             // a hard shadow, the light edge, the face
            const Rgb g = ground(y0 + i + 3), s = bits(mix(Rgb{ g.r / 2, g.g / 3, g.b / 2 }, Rgb{ 44, 6, 14 }, (n - k) * (n - d), n * n));
            line(i, 3, 3, s); line(i, 2, 2, s);
        }
        for (int i = 0; i < h; ++i) line(i, -1, -1, face(i, 9));
    }
    for (int i = 0; i < h; ++i) line(i, 0, 0, face(i, 0));
    if (west && t > 3.62f && t < 4.40f) {                                         // a glint runs over them with the voice
        const int x = (int)((t - 3.62f) / 0.78f * (float)(w + 90)) - 20;
        for (int i = 0; i < h; ++i) { const int a = x - i / 2; line(i, 0, 0, face(i, 5), a - 9, a + 13); line(i, 0, 0, face(i, 13), a, a + 6); }
    }
    SDL_SetTextureColorMod(mask, 255, 255, 255);
}
}   // namespace clab
