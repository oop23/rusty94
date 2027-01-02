#pragma once
// What the screen shows before the game itself: the loading screen (loading_screen.h), and the animated logos of the invented firms of 1994
// (docs/WYDAWCA_1994.md). The game paints the logos itself (logo_scene.h); a machine too slow for that plays them from an Autodesk FLIC
// file instead (tools/build_logo_film.py), if the package has one.
#include <SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "image_file.h"
#include "loading_screen.h"
#include "logo_scene.h"

struct Flic {
    std::vector<uint8_t> file, dots;                       // file: only the frame being read
    std::FILE* in = nullptr;
    uint32_t pal[256] = {};
    int w = 0, h = 0, frames = 0, at = -1;
    SDL_Texture* tex = nullptr;

    void close() { if (tex) SDL_DestroyTexture(tex); tex = nullptr; file.clear(); file.shrink_to_fit(); dots.clear(); if (in) std::fclose(in); in = nullptr; frames = 0; at = -1; }
    bool open(const std::string& path) {
        close();
        in = std::fopen(gamedir::at(path).c_str(), "rb");
        if (!in) return false;
        std::setvbuf(in, nullptr, _IOFBF, 1 << 16);
        file.resize(128);
        if (std::fread(file.data(), 1, 128, in) != 128 || u16(4) != 0xAF12) { close(); return false; }
        frames = u16(6); w = u16(8); h = u16(10);
        if (w < 1 || h < 1 || w > 1024 || h > 1024 || w % 2) { close(); return false; }
        dots.assign((size_t)w * h, 0);
        return true;
    }
    int u16(size_t p) const { return p + 1 < file.size() ? file[p] | file[p + 1] << 8 : 0; }
    uint32_t u32(size_t p) const { return (uint32_t)u16(p) | (uint32_t)u16(p + 2) << 16; }
    void step() {                                          // the next frame over the last one
        ++at;
        file.resize(16);
        if (!in || std::fread(file.data(), 1, 16, in) != 16) { file.clear(); return; }
        const size_t end = std::clamp<size_t>(u32(0), 16, 1u << 21);
        file.resize(end);
        if (std::fread(file.data() + 16, 1, end - 16, in) != end - 16) { file.clear(); return; }
        size_t c = 16;
        for (int n = u16(6); n > 0 && c + 6 <= end; --n) {
            const size_t next = std::min(end, c + std::max<size_t>(6, u32(c)));
            const int type = u16(c + 4);
            size_t p = c + 6;
            if (type == 4) {
                int i = 0; p += 2;
                for (int k = u16(c + 6); k > 0 && p + 2 <= next; --k) {
                    i += file[p++]; int m = file[p++]; if (!m) m = 256;
                    for (; m > 0 && i < 256 && p + 3 <= next; --m, p += 3) pal[i++] = 0xFF000000u | (uint32_t)hiColor(file[p]) << 16 | (uint32_t)hiColor(file[p + 1]) << 8 | hiColor(file[p + 2]);
                }
            } else if (type == 15) {
                for (int y = 0; y < h && p < next; ++y) {
                    ++p;
                    for (int x = 0; x < w && p + 1 < next + 1;) {
                        int m = (int8_t)file[p++];
                        if (m > 0) { const uint8_t v = p < next ? file[p++] : 0; for (; m > 0 && x < w; --m) dots[(size_t)y * w + x++] = v; }
                        else { if (!m) break; for (; m < 0 && x < w && p < next; ++m) dots[(size_t)y * w + x++] = file[p++]; }
                    }
                }
            } else if (type == 7) {
                int y = 0; p += 2;
                for (int lines = u16(c + 6); lines > 0 && p + 2 <= next;) {
                    const int v = (int16_t)u16(p); p += 2;
                    if (v < 0) { if ((v & 0x4000) != 0) y -= v; continue; }
                    int x = 0;
                    for (int k = v; k > 0 && p + 2 <= next; --k) {
                        x += file[p++]; int m = (int8_t)file[p++];
                        const auto put = [&](uint8_t a, uint8_t b) { if (y >= 0 && y < h && x + 1 < w) { dots[(size_t)y * w + x] = a; dots[(size_t)y * w + x + 1] = b; } x += 2; };
                        if (m >= 0) for (; m > 0 && p + 2 <= next; --m, p += 2) put(file[p], file[p + 1]);
                        else if (p + 2 <= next) { for (; m < 0; ++m) put(file[p], file[p + 1]); p += 2; }
                    }
                    ++y; --lines;
                }
            }
            c = next;
        }
    }
    void draw(SDL_Renderer* r, int frame, const SDL_Rect& dst) {
        if (!frames) return;
        frame = std::clamp(frame, 0, frames - 1);
        const bool turn = at < frame || !tex;
        while (at < frame) step();
        if (!tex && (tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h)) != nullptr) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
        if (!tex) return;
        if (turn) {
            static std::vector<uint32_t> px;
            px.resize(dots.size());
            for (size_t i = 0; i < dots.size(); ++i) px[i] = pal[dots[i]];
            SDL_UpdateTexture(tex, nullptr, px.data(), w * 4);
        }
        SDL_RenderCopy(r, tex, nullptr, &dst);
    }
};

struct BootLogo {
    static constexpr float kTooSlow = 45.0f;               // ms for one picture
    LogoScene scene;
    Flic film;
    SDL_Texture* tex = nullptr;
    std::string filmPath;
    float secs = 0.0f, spent = 0.0f;
    int painted = 0;

    void close() { scene.close(); film.close(); if (tex) SDL_DestroyTexture(tex); tex = nullptr; secs = spent = 0.0f; painted = 0; }
    bool open(const std::string& dir, LogoScene::Kind k) {
        close();
        filmPath = dir + (k == LogoScene::NIGHTWICK ? "NIGHTWICK.flc" : k == LogoScene::ULTIMACHIP ? "ULTIMACHIP.flc" : "WESTGATE.flc");
        if (platform::traits().logoFilm && film.open(filmPath)) { secs = (float)film.frames / 60.0f; return true; }
        if (scene.open(dir + "LOGOS.bin", k)) { secs = scene.secs(); return true; }
        if (film.open(filmPath)) { secs = (float)film.frames / 60.0f; return true; }
        return false;
    }
    void draw(SDL_Renderer* r, float t, const SDL_Rect& dst) {
        if (film.frames) { film.draw(r, (int)(t * 60.0f), dst); return; }
        const Uint64 from = SDL_GetPerformanceCounter();
        const bool fresh = scene.draw(t);
        if (fresh && painted < 24) {
            spent += (float)((double)(SDL_GetPerformanceCounter() - from) * 1000.0 / (double)SDL_GetPerformanceFrequency());
            if (++painted == 24 && spent / 24.0f > kTooSlow && film.open(filmPath)) { scene.close(); film.draw(r, (int)(t * 60.0f), dst); return; }
        }
        if (!tex && (tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, LogoScene::W, LogoScene::H)) != nullptr) SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_NONE);
        else if (!fresh) { if (tex) SDL_RenderCopy(r, tex, nullptr, &dst); return; }
        if (!tex) return;
        SDL_UpdateTexture(tex, nullptr, scene.px.data(), LogoScene::W * 4);
        SDL_RenderCopy(r, tex, nullptr, &dst);
    }
};
