#pragma once
// Pictures behind the West staff roll, kept as indices and a palette. Their light changes only by new palette entries of 15 bits,
// set on the ticks of the game (14.1 Hz) and in few steps, as on the consoles of 1993: never by dimming the finished picture.
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "image_file.h"

class StaffPicture {
public:
    void destroy() { if (tex_) SDL_DestroyTexture(tex_); tex_ = nullptr; idx_ = {}; base.clear(); bolt.clear(); shown_.clear(); w_ = h_ = 0; tick_ = -2; }
    using Pal = std::vector<std::array<int, 3>>;
    // `lit`: the same picture with its lightning. Every pair of colours is one entry, so the bolt sleeps in the sky until it is lit.
    bool load(SDL_Renderer* r, const std::string& file, const std::string& lit = "") {
        ImageFile a, b;
        if (!loadImage(file, a) || (!lit.empty() && (!loadImage(lit, b) || b.w != a.w || b.h != a.h))) return false;
        if (tex_ && (w_ != (int)a.w || h_ != (int)a.h)) { SDL_DestroyTexture(tex_); tex_ = nullptr; }
        w_ = (int)a.w; h_ = (int)a.h;
        base.clear(); bolt.clear(); shown_.clear(); tick_ = -2;
        idx_.resize((size_t)w_ * h_);
        size_t last = 0;
        for (size_t i = 0; i < idx_.size(); ++i) {
            const uint8_t *p = &a.px[i * 4], *q = b.empty() ? p : &b.px[i * 4];
            const std::array<int, 3> c{ p[0], p[1], p[2] }, d{ q[0], q[1], q[2] };
            size_t k = last < base.size() && base[last] == c && bolt[last] == d ? last : 0;
            while (k < base.size() && (base[k] != c || bolt[k] != d)) ++k;
            if (k == base.size()) { if (k == 256) return false; base.push_back(c); bolt.push_back(d); }
            last = k;
            idx_[i] = (uint8_t)k;
        }
        if (!tex_) tex_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, w_, h_);
        return tex_ != nullptr;
    }
    // tick -1: as painted. A new palette is worked out once a tick, the texture is sent only when a colour really changed.
    SDL_Texture* show(int pic, int tick, float p) {
        if (tick == tick_) return tex_;
        tick_ = tick;
        const Pal pal = tick < 0 ? bolt : light(pic, tick, p);
        if (tex_ && pal != shown_) {
            shown_ = pal;
            std::vector<uint32_t> px(idx_.size());
            for (size_t i = 0; i < px.size(); ++i) { const auto& c = pal[idx_[i]]; px[i] = 0xFF000000u | (uint32_t)c[2] << 16 | (uint32_t)c[1] << 8 | (uint32_t)c[0]; }
            SDL_UpdateTexture(tex_, nullptr, px.data(), w_ * 4);
        }
        return tex_;
    }

    // Palette of picture `pic` (0..7) at `tick`; p: how much of the picture is gone, 0..1.
    Pal light(int pic, int tick, float p) const {
        switch (pic) {
            case 0: {   // storm: the bolt twice, then three palettes until the night is back
                static constexpr int kAt[4] = { 34, 128, 190, 300 };
                const int s0 = tick % 360;
                int s = 1000;
                for (int a : kAt) if (s0 >= a) s = s0 - a;
                if (s < 2 || (s >= 4 && s < 7)) return flash(bolt);
                if (s >= 7 && s < 16) return mix(night(0), flash(base), 3 - (s - 7) / 3, 5);
                return night(0);
            }
            case 1: case 2: {   // clouds before the moon: only the cold middle colours go down
                static constexpr int kCloud[16] = { 0, 1, 2, 3, 3, 3, 3, 3, 2, 1, 0, 0, 0, 1, 1, 0 };
                return mix(night(1), base, kCloud[tick / 9 % 16], 3);
            }
            case 3: {   // torch: the warm colours alone jump between three palettes
                static constexpr int kFlame[16] = { 2, 1, 2, 0, 1, 2, 2, 1, 0, 2, 1, 2, 2, 0, 2, 1 };
                return mix(night(2), base, kFlame[tick / 2 % 16], 2);
            }
            case 4: return mix(night(0), base, std::min(8, tick / 14), 8);           // the moon comes out
            case 5: return mix(night(3), base, std::clamp((tick - 20) / 16, 0, 10), 10);
            case 6: return mix(night(4), base, std::min(6, tick / 16), 6);
            default: return mix(night(5), base, std::clamp((int)(p / 0.6f * 12.0f), 0, 12), 12);   // sunrise
        }
    }
    Pal base, bolt;

private:
    int w_ = 0, h_ = 0, tick_ = -2;
    std::vector<uint8_t> idx_;
    Pal shown_;
    SDL_Texture* tex_ = nullptr;

    static int q15(float v) { return std::clamp((int)(v + 4.0f) / 8 * 8, 0, 248); }
    static int lum(const std::array<int, 3>& c) { return (c[0] * 3 + c[1] * 6 + c[2]) / 10; }
    static Pal mix(const Pal& a, const Pal& b, int step, int of) {
        if (step >= of) return b;
        Pal o = a;
        if (step > 0) for (size_t i = 0; i < o.size(); ++i) for (int k = 0; k < 3; ++k) o[i][k] = q15(a[i][k] + (b[i][k] - a[i][k]) * (float)step / of);
        return o;
    }
    // the darks stay as they are, so only the lit parts of a picture change
    Pal night(int kind) const {
        static constexpr float kMul[6][3] = { { .56f, .62f, .80f }, { .72f, .78f, .90f }, { .72f, .62f, .55f }, { .38f, .44f, .66f }, { .72f, .60f, .62f }, { .44f, .44f, .80f } };
        Pal o = base;
        for (auto& c : o) {
            const int l = lum(c);
            if (l < 30 && kind != 5) continue;
            if (kind == 1 && (l > 130 || c[0] > c[2] + 8)) continue;
            if (kind == 2 && (c[0] < c[2] + 16 || l > 190)) continue;
            for (int k = 0; k < 3; ++k) c[k] = q15(c[k] * kMul[kind][k]);
        }
        return o;
    }
    // lightning: the clouds go pale, the darks go black, nothing in between; the red of the cape stays red
    static Pal flash(const Pal& from) {
        Pal o = from;
        for (auto& c : o) {
            const int l = lum(c);
            if (l < 26) c = { 0, 0, 8 };
            else if (c[0] > c[2] + 24) { for (int& v : c) v = q15(v * 1.25f); }
            else if (l < 44) c = { 24, 32, 56 };
            else if (l < 60) c = { 72, 88, 128 };
            else if (l < 80) c = { 112, 136, 184 };
            else if (l < 130) c = { 168, 192, 232 };
            else c = { 240, 248, 248 };
        }
        return o;
    }
};
