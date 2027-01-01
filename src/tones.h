#pragma once
// West, option: the tones of the tiles as one colour. The PC-98 had sixteen colours and made a tone between two of them out of
// dots; a console of 1994 mixes the colour itself. Only a real mesh is taken: every second dot, or one dot in four, of two colours
// not far apart, and only where it goes on: lines that cross look the same at one dot (the lattice of the wallpaper in 10-1). It becomes the colour between the two, in 15 bits. Joints, edges and rough stone are no mesh and stay as drawn.
#include "image_file.h"
#include <cstdint>
#include <cstdlib>
#include <string>

namespace tones {
inline bool on = false;

inline int cellRows(const std::string& path) {                            // 0: not a sheet of tiles of West
    const size_t s = path.rfind('/');
    if (s == std::string::npos || path.compare(s + 1, 2, "BG") != 0 || s + 3 >= path.size() || path[s + 3] < '0' || path[s + 3] > '9') return 0;
    const bool tall = path.find("/west_uhr/") != std::string::npos;
    if (!tall && path.find("/west/") == std::string::npos) return 0;
    for (const char* n : { "_tiles.", "_tiles_sky.", "_skyvar.", "_anim.", "_cells." })
        if (path.find(n, s) != std::string::npos) return tall ? 32 : 16;
    return 0;
}

inline void fix(const std::string& path, ImageFile& im) {
    const int ch = on ? cellRows(path) : 0;
    if (!ch || im.empty() || im.w % 32 || im.h % ch) return;
    constexpr int CW = 32, R = 4, M = CW + 2 * R;                         // a cell with a rim: it goes on as in a mirror, so a mesh keeps its step
    uint32_t v[M * M], out[CW * 32], other[M * M]; uint8_t level[M * M], kind[M * M];
    uint32_t* px = reinterpret_cast<uint32_t*>(im.px.data());
    auto light = [](uint32_t c) { return (int)((c & 255) * 77 + (c >> 8 & 255) * 150 + (c >> 16 & 255) * 29) >> 8; };
    auto mix = [](uint32_t a, uint32_t b, int t) {                        // t quarters of a
        uint32_t o = 0xFF000000u;
        for (int s = 0; s < 24; s += 8) { const uint32_t q = (((a >> s & 255) * t + (b >> s & 255) * (4 - t) + 2) / 4 * 31 + 127) / 255; o |= (q << 3 | q >> 2) << s; }
        return o;
    };
    static const int kStep[8] = { -1, 1, -M, M, -M - 1, -M + 1, M - 1, M + 1 };   // the sides, the corners
    for (uint32_t cy = 0; cy < im.h; cy += ch) for (uint32_t cx = 0; cx < im.w; cx += CW) {
        auto bend = [](int i, int n) { return i < 0 ? -i : i >= n ? 2 * n - 2 - i : i; };
        for (int y = -R; y < ch + R; ++y) for (int x = -R; x < CW + R; ++x)
            v[(y + R) * M + x + R] = px[(size_t)(cy + bend(y, ch)) * im.w + cx + bend(x, CW)];
        std::memset(level, 0, sizeof level);
        bool any = false;
        auto put = [&](int at, uint32_t a, uint32_t b, uint32_t c, int lv) {
            const int y = at / M - R, x = at % M - R;
            if (y < 0 || y >= ch || x < 0 || x >= CW || level[at] >= lv || (v[at] != a && v[at] != b)) return;
            level[at] = (uint8_t)lv; out[y * CW + x] = c; any = true;
        };
        std::memset(kind, 0, sizeof kind);
        for (int y = -2; y < ch + 2; ++y) for (int x = -2; x < CW + 2; ++x) {
            const int at = (y + R) * M + x + R; const uint32_t a = v[at];
            if (!(a >> 24)) continue;
            const uint32_t s[4] = { v[at - 1], v[at + 1], v[at - M], v[at + M] };
            uint32_t b = 0; int n = 0;                                     // the commonest other colour at its sides
            for (int i = 0; i < 2 && n < 3; ++i) { if (s[i] == a) continue; int k = 0; for (uint32_t q : s) k += q == s[i]; if (k > n) { n = k; b = s[i]; } }
            if (n < 3 || !(b >> 24) || std::abs(light(a) - light(b)) >= 70) continue;
            int own = 0, all = n;
            for (int i = 4; i < 8; ++i) { own += v[at + kStep[i]] == a; all += v[at + kStep[i]] == b; }
            other[at] = b;
            if (own >= 3) kind[at] = 2;                                    // every second dot
            else if (all >= 7 && (v[at - 2] == a) + (v[at + 2] == a) + (v[at - 2 * M] == a) + (v[at + 2 * M] == a) >= 3) kind[at] = 1;      // one in four
        }
        for (int y = 0; y < ch; ++y) for (int x = 0; x < CW; ++x) {
            const int at = (y + R) * M + x + R, k = kind[at];
            if (!k) continue;
            const uint32_t a = v[at], b = other[at], c = mix(a, b, k);
            int more = 0;                                                  // the dots of the same mesh in the 5 x 5 around it
            for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) {
                const int q = at + j * M + i;
                more += kind[q] == k && ((v[q] == a && other[q] == b) || (k == 2 && v[q] == b && other[q] == a));
            }
            if (more < (k == 2 ? (ch == 32 ? 4 : 12) : (ch == 32 ? 3 : 5))) continue;   // the meshes on 400 lines lie in smaller patches
            put(at, a, b, c, k);
            for (int i = 0; i < (k == 2 ? 4 : 8); ++i) {
                const int q = at + kStep[i]; const uint32_t o = v[q] == a ? b : a;
                if (k == 1 || (v[q - 1] == o) + (v[q + 1] == o) + (v[q - M] == o) + (v[q + M] == o) >= 2) put(q, a, b, c, k);   // not the plain colour beside the mesh
            }
        }
        if (any) for (int y = 0; y < ch; ++y) for (int x = 0; x < CW; ++x)
            if (level[(y + R) * M + x + R]) px[(size_t)(cy + y) * im.w + cx + x] = out[y * CW + x];
    }
}
}
