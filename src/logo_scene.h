#pragma once
// The logos of Nightwick Software, WestGate PC Works and UltimaChip R, moved, lit and painted by the game itself, dot by dot into a 640x400 picture. It needs
// no 3D card: models of corners and triangles, light at the corners run smoothly over the faces, textures without perspective correction, corners
// on whole dots, no depth buffer (faces are sorted and painted from the far end), 15-bit colour behind a 4x4 raster: the manners of 1994-95.
// What is drawn by hand (lettering, the gate, the town, textures) lies in assets/west/LOGOS.bin, made by tools/build_logo_scene.py. The pattern
// for every number here is tools/build_logo_animations.py + tools/ps1_engine.py; tools/check_logo_scene.py compares the two.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <map>
#include <string>
#include <vector>

namespace logo_colour {                                   // 15-bit colour, five bits a channel
constexpr int five(int v) { return (v * 31 + 127) / 255 * 255 / 31; }
constexpr uint32_t rgb(int r, int g, int b) { return 0xFF000000u | (uint32_t)r << 16 | (uint32_t)g << 8 | (uint32_t)b; }
constexpr uint32_t q(int r, int g, int b) { return rgb(five(r), five(g), five(b)); }
}

class LogoScene {
public:
    static constexpr int W = 640, H = 400;
    enum Kind { NONE, NIGHTWICK, WESTGATE, ULTIMACHIP };
    std::vector<uint32_t> px;                              // 0xAARRGGBB
    Kind kind = NONE;
    float secs() const { return kind == NIGHTWICK ? 15.5f : kind == ULTIMACHIP ? 16.0f : 15.2f; }      // both end with a moment of darkness and silence

    bool open(const std::string& pack, Kind k) {
        close();
        if (!load(pack)) { close(); return false; }
        kind = k;
        px.assign((size_t)W * H, NIGHT);
        for (int i = 0; i < 4096; ++i) sin_[i] = std::sin((float)i * (6.2831853f / 4096.0f));
        const bool ok = k == NIGHTWICK ? prepareNightwick() : k == ULTIMACHIP ? prepareUltimaChip() : prepareWestgate();
        if (!ok) close();
        return ok;
    }
    void close() { *this = LogoScene(); }
    // paints the picture of the time `t`; false: the same picture as last time
    bool draw(float t) {
        const int f = (int)std::floor(t * 60.0f + 0.001f);
        if (kind == NONE || f == last_) return false;
        const float T = (float)f / 60.0f;
        if (kind == WESTGATE && T < CITY_OUT) {              // the flight runs at 70 Hz of the VGA card / 4
            const int g = (int)std::floor(T * 17.5f + 1e-4f);
            if (last_ >= 0 && g == flight_) { last_ = f; return false; }
            flight_ = g;
        }
        last_ = f;
        if (kind == NIGHTWICK) nightwick(T); else if (kind == ULTIMACHIP) ultimachip(T); else westgate(T);
        return true;
    }

private:
    using u32 = uint32_t;
    struct V3 { float r = 0, g = 0, b = 0; };
    struct Part { int w = 0, h = 0, size = 1; std::vector<uint8_t> d; };
    struct Pic { int x = 0, y = 0, w = 0, h = 0; std::vector<uint8_t> ix; std::vector<u32> pal; u32 at(int i) const { return pal[ix[(size_t)i]]; } };
    struct Tex { int w = 0, h = 0; const uint8_t* d = nullptr; };
    struct P3 { float x = 0, h = 0, z = 0; };
    struct UV { float u = 0, v = 0; };
    struct Corner { float x, y, z, u, v, r, g, b; };
    struct Face { float key = 0, z = 0; int n = 0; const Tex* tex = nullptr; std::array<int, 40> s{}; std::array<Corner, 20> c{}; };
    struct Thing { float z, a[6]; int kind; };
    static constexpr float PI = 3.14159265f, FOV = 320.0f, FLIGHT = 5.2f, CITY_OUT = 4.5f, CITY_GONE = 6.1f, SH = 4.75f;
    static constexpr int HZ = 168, EYE = 46;
    static constexpr u32 NIGHT = logo_colour::q(6, 6, 16);

    std::map<std::string, Part> parts_;
    int last_ = -1, flight_ = -1;
    float sin_[4096] = {};
    std::vector<Tex> tex_;
    std::vector<std::string> texName_;
    std::vector<Face> faces_;
    std::vector<int> order_;
    float sway_ = 0, cam_ = 0;

    // ------------------------------------------------ small tools
    static float clamp(float v, float a = 0.0f, float b = 1.0f) { return v < a ? a : v > b ? b : v; }
    static float ease(float t) { const float x = clamp(t); return x * x * (3.0f - 2.0f * x); }
    float sn(float a) const { const float k = a * (4096.0f / 6.2831853f) + 0.5f; int i = (int)k; if (k < (float)i) --i; return sin_[i & 4095]; }
    static float bayer(int x, int y) { static const float b[4] = { 0.0f, 0.5f, 0.75f, 0.25f }; return b[(y & 1) * 2 + (x & 1)]; }
    static float raster(int x, int y) { static const float b[16] = { 0.5f, 8.5f, 2.5f, 10.5f, 12.5f, 4.5f, 14.5f, 6.5f, 3.5f, 11.5f, 1.5f, 9.5f, 15.5f, 7.5f, 13.5f, 5.5f }; return b[(y & 3) * 4 + (x & 3)] / 16.0f; }
    static int step(int n, float level, int x, int y) { const float f = clamp(level, 0.0f, 0.999f) * (float)n; const int i = (int)f; return f - (float)i > 0.80f + bayer(x, y) * 0.2f ? std::min(i + 1, n - 1) : i; }
    static float along(float t, std::initializer_list<std::array<float, 2>> pts) { const std::array<float, 2>* a = pts.begin(); if (t <= (*a)[0]) return (*a)[1]; for (const auto& b : pts) { if (t < b[0]) return (*a)[1] + (b[1] - (*a)[1]) * ease((t - (*a)[0]) / (b[0] - (*a)[0])); a = &b; } return (*a)[1]; }
    static int sum(u32 c) { return (int)(c >> 16 & 255) + (int)(c >> 8 & 255) + (int)(c & 255); }
    static u32 mix(u32 a, u32 b, float k) { const auto m = [&](int s) { const int x = (int)(a >> s & 255), y = (int)(b >> s & 255); return (u32)((float)x + (float)(y - x) * k) << s; }; return 0xFF000000u | m(16) | m(8) | m(0); }
    static u32 tone(u32 c, float k) { if (k >= 1) return c; const u32 m = mix(NIGHT, c, k); return logo_colour::q((int)(m >> 16 & 255), (int)(m >> 8 & 255), (int)(m & 255)); }      // a colour of the palette on its way out of or into the night
    u32& at(int x, int y) { return px[(size_t)y * W + x]; }
    void dot(int x, int y, u32 c) { if (x >= 0 && x < W && y >= 0 && y < H) at(x, y) = c; }

    // ------------------------------------------------ the pack
    bool load(const std::string& path) {
        std::FILE* f = std::fopen(gamedir::at(path).c_str(), "rb");
        if (!f) return false;
        std::vector<uint8_t> b;
        std::fseek(f, 0, SEEK_END); const long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
        b.resize((size_t)std::max(0l, n));
        const bool ok = std::fread(b.data(), 1, b.size(), f) == b.size();
        std::fclose(f);
        if (!ok || b.size() < 8 || std::memcmp(b.data(), "RLOG", 4) != 0) return false;
        const auto u16 = [&](size_t p) { return b[p] | b[p + 1] << 8; };
        size_t p = 8;
        for (int c = u16(4); c > 0; --c) {
            if (p + 24 > b.size()) return false;
            char name[13] = {}; std::memcpy(name, &b[p], 12);
            Part a; a.w = u16(p + 12); a.h = u16(p + 14); a.size = b[p + 16];
            const size_t len = (size_t)u16(p + 20) | (size_t)u16(p + 22) << 16, all = (size_t)a.w * a.h * a.size, end = p + 24 + len;
            if (end > b.size() || all > (1u << 22)) return false;
            a.d.reserve(all);
            for (p += 24; p < end && a.d.size() < all;) {
                const int k = b[p++];
                if (k < 128) { if (p >= end) return false; a.d.insert(a.d.end(), (size_t)k, b[p++]); }
                else { const size_t m = (size_t)(256 - k); if (p + m > end) return false; a.d.insert(a.d.end(), b.begin() + (long)p, b.begin() + (long)(p + m)); p += m; }
            }
            if (a.d.size() != all) return false;
            p = end;
            parts_[name] = std::move(a);
        }
        return true;
    }
    const Part& part(const std::string& n) { return parts_[n]; }
    std::vector<float> numbers(const std::string& n) { const Part& p = part(n); std::vector<float> v(p.d.size() / 4); if (p.size == 4 && !v.empty()) std::memcpy(v.data(), p.d.data(), v.size() * 4); return v; }
    std::vector<int16_t> shorts(const std::string& n) { const Part& p = part(n); std::vector<int16_t> v(p.d.size() / 2); if (p.size == 2 && !v.empty()) std::memcpy(v.data(), p.d.data(), v.size() * 2); return v; }
    std::vector<u32> palette(const std::string& n) { const Part& p = part(n); std::vector<u32> v; for (size_t i = 0; i + 2 < p.d.size(); i += 3) v.push_back(logo_colour::rgb(p.d[i], p.d[i + 1], p.d[i + 2])); return v; }
    Pic picture(const std::string& n) {
        Pic o; const Part& p = part(n); o.w = p.w; o.h = p.h; o.ix = p.d; o.pal = palette(n + ".p"); o.pal.resize(256, NIGHT);
        const std::vector<int16_t> b = shorts(n + ".b"); if (b.size() == 2) { o.x = b[0]; o.y = b[1]; }
        return o;
    }

    // ------------------------------------------------ the 3D engine
    static const V3& dusk() { static const V3 d{ 74.0f, 36.0f, 66.0f }; return d; }
    static float chan(u32 c, int s) { return (float)(c >> s & 255); }
    static u32 shade(float r, float g, float b, float fog, float up, int x, int y) {
        static const auto lut = [] { std::array<uint8_t, 16> t{}; for (int k = 0; k < 16; ++k) { const int c = k * 17; t[(size_t)k] = (uint8_t)(c / 8 * 8 + c / 32); } return t; }();
        const float d = raster(x, y);
        const auto one = [&](float v, float dk, int s) {
            v = v * (1.0f - fog) + dk * fog;
            const float n = chan(NIGHT, s);
            v = n + (clamp(v, 0.0f, 255.0f) - n) * up;
            return (u32)lut[(size_t)std::clamp((int)(v * (15.0f / 255.0f) + d), 0, 15)] << s;
        };
        return 0xFF000000u | one(r, dusk().r, 16) | one(g, dusk().g, 8) | one(b, dusk().b, 0);
    }
    void look(float sway, float cam) { sway_ = sway; cam_ = cam; faces_.clear(); }
    V3 light(const P3& p, const P3& n) const {
        const float d = std::max(0.1f, p.z / FOV - cam_), blue = std::exp(-std::max(p.h, 0.0f) / 34.0f) * (0.75f - 0.35f * n.h);
        const float red = std::max(0.0f, 0.62f * n.z + 0.55f * n.h + 0.26f * std::fabs(n.x)), lamp = std::max(0.0f, -n.z * 0.8f + 0.25f * std::fabs(n.x)) * std::min(1.0f, 0.55f / d);
        return { 0.30f + 0.10f * blue + 1.05f * red + 0.55f * lamp, 0.30f + 0.36f * blue + 0.55f * red + 0.56f * lamp, 0.46f + 0.86f * blue + 0.58f * red + 0.66f * lamp };
    }
    // cols: light given at the corners and the face seen only clockwise; without it the light of the street and the normals (one, or one a corner)
    void face(const P3* pts, const UV* uv, int n, const Tex* tex, const P3* ns, int nns, float order = 0.0f, const V3* cols = nullptr) {
        if (!cols) {
            P3 m, k;
            for (int i = 0; i < n; ++i) { m.x += pts[i].x / (float)n; m.h += pts[i].h / (float)n; m.z += pts[i].z / (float)n; }
            for (int i = 0; i < nns; ++i) { k.x += ns[i].x; k.h += ns[i].h; k.z += ns[i].z; }
            if (k.x * (sway_ - m.x) + k.h * ((float)EYE - m.h) + k.z * (cam_ * FOV - m.z) <= 0.0f) return;
        }
        constexpr float NEAR_ = 0.10f;
        Corner a[16];
        float far = -1e9f;
        n = std::min(n, 16);
        for (int i = 0; i < n; ++i) {
            const V3 c = cols ? cols[i] : light(pts[i], ns[nns > 1 ? i : 0]);
            a[i] = { pts[i].x - sway_, pts[i].h, pts[i].z / FOV - cam_, uv[i].u, uv[i].v, c.r, c.g, c.b };
            far = std::max(far, a[i].z);
        }
        if (far < NEAR_) return;
        Face f; f.tex = tex;
        for (int i = 0; i < n; ++i) {
            const Corner &p = a[i], &r = a[(i + 1) % n];
            if (p.z >= NEAR_) f.c[(size_t)f.n++] = p;
            if ((p.z < NEAR_) != (r.z < NEAR_)) {
                const float k = (NEAR_ - p.z) / (r.z - p.z);
                f.c[(size_t)f.n++] = { p.x + (r.x - p.x) * k, p.y + (r.y - p.y) * k, p.z + (r.z - p.z) * k, p.u + (r.u - p.u) * k, p.v + (r.v - p.v) * k, p.r + (r.r - p.r) * k, p.g + (r.g - p.g) * k, p.b + (r.b - p.b) * k };
            }
        }
        if (f.n < 3) return;
        long long area = 0;
        const auto place = [&](int i) { f.s[(size_t)i * 2] = (int)std::floor(W / 2 + f.c[(size_t)i].x / f.c[(size_t)i].z + 0.5f); f.s[(size_t)i * 2 + 1] = (int)std::floor(HZ + ((float)EYE - f.c[(size_t)i].y) / f.c[(size_t)i].z + 0.5f); };
        for (int i = 0; i < f.n; ++i) { place(i); f.z += f.c[(size_t)i].z / (float)f.n; }
        for (int i = 0; i < f.n; ++i) { const size_t j = (size_t)i * 2, k = (size_t)((i + 1) % f.n) * 2; area += (long long)f.s[j] * f.s[k + 1] - (long long)f.s[k] * f.s[j + 1]; }
        if (area < 0 && !cols) { std::reverse(f.c.begin(), f.c.begin() + f.n); for (int i = 0; i < f.n; ++i) place(i); area = -area; }
        if (area <= 0) return;
        f.key = -(f.z + order);
        faces_.push_back(f);
    }
    void quad(P3 a, P3 b, P3 c, P3 d, UV ua, UV ub, UV uc, UV ud, const Tex* t, P3 n, float order = 0.0f) { const P3 p[4] = { a, b, c, d }; const UV u[4] = { ua, ub, uc, ud }; face(p, u, 4, t, &n, 1, order); }
    static P3 mid(const P3& a, const P3& b, float t) { return { a.x + (b.x - a.x) * t, a.h + (b.h - a.h) * t, a.z + (b.z - a.z) * t }; }
    void strip(P3 a, P3 b, P3 c, P3 d, float u0, float v0, float u1, float v1, const Tex* t, P3 n, float order) {
        const float len = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.h - a.h) * (b.h - a.h) + (b.z - a.z) * (b.z - a.z));
        const int m = std::max(1, (int)std::ceil(len / 70.0f - 1e-4f));
        for (int i = 0; i < m; ++i) {
            const float s = (float)i / (float)m, e = (float)(i + 1) / (float)m, us = u0 + (u1 - u0) * s, ue = u0 + (u1 - u0) * e;
            quad(mid(a, b, s), mid(a, b, e), mid(d, c, e), mid(d, c, s), { us, v0 }, { ue, v0 }, { ue, v1 }, { us, v1 }, t, n, order);
        }
    }
    void box(float x0, float x1, float h0, float h1, float z0, float z1, const Tex* side, const Tex* front, const Tex* top, float rep = 0.0f, float k = 0.0f, float order = 0.0f) {
        const float X0 = x0 + k, X1 = x1 - k, Z0 = z0 + k, Z1 = z1 - k, l = k > 0.0f ? 0.35f : 0.0f;
        const float su = rep > 0 ? (z1 - z0) / rep : 1.0f, sv = rep > 0 ? (h1 - h0) / rep : 1.0f, fu = rep > 0 ? (x1 - x0) / rep : 1.0f;
        if (x0 - sway_ > 0) strip({ x0, h0, z1 }, { x0, h0, z0 }, { X0, h1, Z0 }, { X0, h1, Z1 }, 0, sv, su, 0, side, { -1, l, 0 }, order);
        if (x1 - sway_ < 0) strip({ x1, h0, z0 }, { x1, h0, z1 }, { X1, h1, Z1 }, { X1, h1, Z0 }, 0, sv, su, 0, side, { 1, l, 0 }, order);
        strip({ x0, h0, z0 }, { x1, h0, z0 }, { X1, h1, Z0 }, { X0, h1, Z0 }, 0, sv, fu, 0, front, { 0, l, -1 }, order);
        if (h1 >= (float)EYE) return;
        const int m = std::max(1, (int)std::ceil((Z1 - Z0) / 60.0f - 1e-4f));
        for (int i = 0; i < m; ++i) {
            const float a = (float)i / (float)m, b = (float)(i + 1) / (float)m, za = Z0 + (Z1 - Z0) * a, zb = Z0 + (Z1 - Z0) * b;
            quad({ X0, h1, zb }, { X1, h1, zb }, { X1, h1, za }, { X0, h1, za }, { 0, 1 - b }, { 1, 1 - b }, { 1, 1 - a }, { 0, 1 - a }, top, { 0, 1, 0 }, order - 0.02f);
        }
    }
    void paint(float up = 1.0f) {
        order_.resize(faces_.size());
        for (size_t i = 0; i < order_.size(); ++i) order_[i] = (int)i;
        std::stable_sort(order_.begin(), order_.end(), [&](int a, int b) { return faces_[(size_t)a].key < faces_[(size_t)b].key; });
        for (const int i : order_) { const Face& f = faces_[(size_t)i]; const float fog = clamp((f.z - 0.7f) / 7.0f, 0.0f, 0.82f); for (int k = 1; k + 1 < f.n; ++k) tri(f, 0, k, k + 1, fog, up); }
        faces_.clear();
    }
    void tri(const Face& f, int ia, int ib, int ic, float fog, float up) {
        const int ax = f.s[(size_t)ia * 2], ay = f.s[(size_t)ia * 2 + 1], bx = f.s[(size_t)ib * 2], by = f.s[(size_t)ib * 2 + 1], cx = f.s[(size_t)ic * 2], cy = f.s[(size_t)ic * 2 + 1];
        const int x0 = std::max(0, std::min({ ax, bx, cx })), x1 = std::min(W, std::max({ ax, bx, cx })), y0 = std::max(0, std::min({ ay, by, cy })), y1 = std::min(H, std::max({ ay, by, cy }));
        const long long area = (long long)(bx - ax) * (cy - ay) - (long long)(cx - ax) * (by - ay);
        if (x0 >= x1 || y0 >= y1 || area <= 0) return;
        const Corner &A = f.c[(size_t)ia], &B = f.c[(size_t)ib], &C = f.c[(size_t)ic];
        const Tex& t = *f.tex;
        const long long a2 = area * 2, s1 = 2ll * (cy - ay), s2 = -2ll * (by - ay);
        const float inv = 1.0f / (float)a2;
        const float v0[5] = { A.u * (float)t.w, A.v * (float)t.h, A.r, A.g, A.b };
        const float d1[5] = { (B.u - A.u) * (float)t.w, (B.v - A.v) * (float)t.h, B.r - A.r, B.g - A.g, B.b - A.b }, d2[5] = { (C.u - A.u) * (float)t.w, (C.v - A.v) * (float)t.h, C.r - A.r, C.g - A.g, C.b - A.b };
        float g[5]; for (int k = 0; k < 5; ++k) g[k] = ((float)s1 * d1[k] + (float)s2 * d2[k]) * inv;      // the change of each number from dot to dot
        for (int y = y0; y < y1; ++y) {
            long long w1 = (long long)(2 * x0 + 1 - 2 * ax) * (cy - ay) - (long long)(cx - ax) * (2 * y + 1 - 2 * ay), w2 = (long long)(bx - ax) * (2 * y + 1 - 2 * ay) - (long long)(2 * x0 + 1 - 2 * ax) * (by - ay);
            int x = x0;
            while (x < x1 && (w1 < 0 || w2 < 0 || w1 + w2 > a2)) { w1 += s1; w2 += s2; ++x; }
            if (x == x1) continue;
            const float u1 = (float)w1 * inv, u2 = (float)w2 * inv;
            float v[5]; for (int k = 0; k < 5; ++k) v[k] = v0[k] + d1[k] * u1 + d2[k] * u2;
            u32* o = &at(0, y);
            for (; x < x1 && w1 >= 0 && w2 >= 0 && w1 + w2 <= a2; ++x, w1 += s1, w2 += s2) {
                int tx = (int)(v[0] - 1e-3f) % t.w, ty = (int)(v[1] - 1e-3f) % t.h; if (tx < 0) tx += t.w; if (ty < 0) ty += t.h;
                const uint8_t* c = t.d + ((size_t)ty * t.w + tx) * 4;
                if (glass_) glow(o[x], { v[2] * 255, v[3] * 255, v[4] * 255 });
                else if (c[3]) o[x] = c[3] > 1 ? shade(c[0], c[1], c[2], fog, up, x, y) : shade(c[0] * v[2], c[1] * v[3], c[2] * v[4], fog, up, x, y);
                for (int k = 0; k < 5; ++k) v[k] += g[k];
            }
        }
    }
    // a flat picture standing across the road, drawn for depth 1, at another depth; get(x, y): its colour, 0 for nothing
    template <class Get> void plane(int bx0, int by0, int bx1, int by1, float depth, float up, bool fogged, Get get) {
        const float s = 1.0f / depth, fog = fogged ? clamp((depth - 1.3f) / 7.0f, 0.0f, 0.82f) : 0.0f;
        const int y0 = std::max(0, (int)std::floor(HZ + (float)(by0 - HZ) * s)), y1 = std::min(H, (int)std::ceil(HZ + (float)(by1 - HZ) * s));
        const int x0 = std::max(0, (int)std::floor(W / 2 + ((float)(bx0 - W / 2) - sway_) * s)), x1 = std::min(W, (int)std::ceil(W / 2 + ((float)(bx1 - W / 2) - sway_) * s));
        for (int y = y0; y < y1; ++y) {
            const int sy = std::clamp((int)std::floor(((float)y + 0.5f - HZ) * depth + HZ), 0, H - 1);
            for (int x = x0; x < x1; ++x) {
                const u32 c = get(std::clamp((int)std::floor(((float)x + 0.5f - W / 2) * depth + W / 2 + sway_), 0, W - 1), sy);
                if (c) at(x, y) = fog > 0.0f || up < 1.0f ? shade(chan(c, 16), chan(c, 8), chan(c, 0), fog, up, x, y) : c;
            }
        }
    }
    const Tex* tex(const char* n) const { for (size_t i = 0; i < texName_.size(); ++i) if (texName_[i] == n) return &tex_[i]; return &tex_[0]; }

    // ------------------------------------------------ the models of the road
    void model(const Thing& t) {
        const float x = t.a[0], z = t.a[1];
        const auto T = [&](float i) { return &tex_[(size_t)std::clamp((int)i, 0, (int)tex_.size() - 1)]; };
        if (t.kind == 0) {                                 // a chip on bent legs
            const float w = t.a[2], l = t.a[3], h = t.a[4], x0 = x - w / 2, x1 = x + w / 2, z0 = z;
            const Tex *body = tex("body"), *pin = tex("pin");
            box(x0, x1, 5, h, z0, z + l, body, body, T(t.a[5]), 0, 3);
            if (z / FOV - cam_ > 3.6f) return;
            const float sg = x > sway_ ? -1.0f : 1.0f, edge = sg < 0 ? x0 : x1;
            const int n = (int)(l / 17.0f);
            const auto p = [&](float d, float hh, float zz) { return P3{ edge + sg * d, hh, zz }; };
            for (int i = 0; i < n; ++i) {
                const float a = z0 + 8 + (float)i * (l - 16) / (float)n, b = a + 8;
                static const float leg[3][7] = { { 0, 13, 7, 12, 0.3f, 1, 0 }, { 7, 12, 10, 2, 1, 0.2f, 0 }, { 10, 2, 17, 1, 0.2f, 1, 0 } };
                for (const auto& g : leg) {
                    const P3 n1{ sg * g[4], g[5], 0 };
                    if (sg > 0) quad(p(g[2], g[3], a), p(g[2], g[3], b), p(g[0], g[1], b), p(g[0], g[1], a), { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 }, pin, n1, -0.06f);
                    else quad(p(g[0], g[1], a), p(g[0], g[1], b), p(g[2], g[3], b), p(g[2], g[3], a), { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 }, pin, n1, -0.06f);
                }
                if (sg < 0) quad(p(7, 12, a), p(10, 2, a), p(8.6f, 2, a), p(5.6f, 11, a), { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 }, pin, { 0, 0, -1 }, -0.06f);
                else quad(p(5.6f, 11, a), p(8.6f, 2, a), p(10, 2, a), p(7, 12, a), { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 }, pin, { 0, 0, -1 }, -0.06f);
            }
        } else if (t.kind == 1) {                          // a condenser
            const float r = t.a[2], h = t.a[3], zc = z + r;
            constexpr int n = 14;
            P3 lid[n]; UV lu[n];
            for (int i = 0; i < n; ++i) {
                const float a0 = 2 * PI * (float)i / n, a1 = 2 * PI * (float)(i + 1) / n, c0 = std::cos(a0), s0 = std::sin(a0), c1 = std::cos(a1), s1 = std::sin(a1), u0 = (float)i / n, u1 = (float)(i + 1) / n;
                for (int j = 0; j < 2; ++j) {
                    const float h0 = j ? h / 2 : 0, h1 = j ? h : h / 2, w0 = j ? 0.5f : 1.0f, w1 = j ? 0.0f : 0.5f;
                    const P3 p[4] = { { x + r * c0, h0, zc + r * s0 }, { x + r * c1, h0, zc + r * s1 }, { x + r * c1, h1, zc + r * s1 }, { x + r * c0, h1, zc + r * s0 } }, k[4] = { { c0, 0, s0 }, { c1, 0, s1 }, { c1, 0.3f, s1 }, { c0, 0.3f, s0 } };
                    const UV u[4] = { { u0, w0 }, { u1, w0 }, { u1, w1 }, { u0, w1 } };
                    face(p, u, 4, tex("cap"), k, 4);
                }
                lid[n - 1 - i] = { x + r * c0, h, zc + r * s0 }; lu[n - 1 - i] = { 0.5f + c0 / 2, 0.5f - s0 / 2 };
            }
            const P3 upw{ 0, 1, 0 };
            if (h < (float)EYE) face(lid, lu, n, tex("vent"), &upw, 1, -0.05f);
        } else if (t.kind == 2) {                          // a resistor lying on its wires
            const float r = 13, l = 92, hc = r + 7;
            constexpr int n = 10;
            P3 cap[n]; UV cu[n];
            for (int i = 0; i < n; ++i) {
                const float a0 = 2 * PI * (float)i / n, a1 = 2 * PI * (float)(i + 1) / n;
                const auto P = [&](float a, float zz) { return P3{ x + r * std::cos(a), hc + r * std::sin(a), zz }; };
                const P3 n0{ std::cos(a0), std::sin(a0), 0 }, n1{ std::cos(a1), std::sin(a1), 0 }, k[4] = { n0, n0, n1, n1 };
                for (int j = 0; j < 2; ++j) {
                    const float za = z + l * (float)j / 2, zb = z + l * (float)(j + 1) / 2, ua = (float)j / 2, ub = (float)(j + 1) / 2;
                    const P3 p[4] = { P(a0, zb), P(a0, za), P(a1, za), P(a1, zb) }; const UV u[4] = { { ub, 0 }, { ua, 0 }, { ua, 1 }, { ub, 1 } };
                    face(p, u, 4, tex("band"), k, 4);
                }
                cap[i] = P(-a0, z); cu[i] = { 0.05f, 0.5f };
            }
            const P3 back{ 0, 0, -1 };
            face(cap, cu, n, tex("band"), &back, 1, -0.03f);
            const Tex* pin = tex("pin");
            box(x - 2, x + 2, 2, hc, z - 16, z - 13, pin, pin, pin, 0, 0, -0.04f); box(x - 2, x + 2, hc - 2, hc + 2, z - 16, z, pin, pin, pin, 0, 0, -0.04f);
        } else if (t.kind == 3) {                          // a cooler with its fins
            const float w = 84, d = 96, h = 40;
            const Tex *alu = tex("alu"), *steel = tex("steel");
            box(x - w / 2, x + w / 2, 0, 9, z, z + d, alu, alu, alu, 0, 0, 0.05f);
            float fin[7]; for (int i = 0; i < 7; ++i) fin[i] = x - w / 2 + 4 + (float)i * (w - 12) / 6;
            std::stable_sort(fin, fin + 7, [&](float a, float b) { return std::fabs(a - sway_) > std::fabs(b - sway_); });
            for (const float f : fin) box(f, f + 4, 9, h, z + 3, z + d - 3, alu, steel, steel, 0, 0, -0.0004f * (900 - std::fabs(f - sway_)));
        } else {                                           // a tower with a smaller one on it and a mast
            const float w = t.a[2], d = t.a[3], h = t.a[4];
            const Tex *wall = T(t.a[5]), *roof = tex("roof"), *steel = tex("steel"), *body = tex("body");
            box(x - w / 2, x + w / 2, 0, h * 0.72f, z, z + d, wall, wall, roof, 44);
            box(x - w * 0.34f, x + w * 0.34f, h * 0.72f, h, z + d * 0.16f, z + d * 0.84f, wall, wall, roof, 44, 0, -0.05f);
            box(x - 2, x + 2, h, h + 26, z + d / 2 - 2, z + d / 2 + 2, steel, steel, steel, 0, 0, -0.06f);
            box(x - w / 2 - 4, x + w / 2 + 4, 0, 6, z - 4, z + d + 4, body, body, roof, 0, 0, 0.03f);
        }
    }

    // ------------------------------------------------ WESTGATE
    static constexpr int CX = 320, BASE = 214, SPRING = 116, HALF = 45, FLOOR = 512;
    static constexpr float DEEP = 34.0f;
    static constexpr u32 STEEL[7] = { logo_colour::q(16, 18, 34), logo_colour::q(38, 44, 66), logo_colour::q(70, 80, 104), logo_colour::q(112, 124, 146), logo_colour::q(164, 176, 192), logo_colour::q(216, 224, 230), logo_colour::q(250, 252, 255) };
    static constexpr u32 BOARD[7] = { logo_colour::q(8, 16, 46), logo_colour::q(12, 28, 76), logo_colour::q(20, 48, 112), logo_colour::q(40, 84, 156), logo_colour::q(84, 140, 204), logo_colour::q(160, 216, 248), logo_colour::q(236, 252, 255) };
    static constexpr u32 SKY[8] = { logo_colour::q(34, 18, 58), logo_colour::q(66, 26, 78), logo_colour::q(112, 36, 84), logo_colour::q(166, 52, 74), logo_colour::q(216, 84, 58), logo_colour::q(244, 132, 56), logo_colour::q(255, 184, 80), logo_colour::q(255, 224, 140) };
    static constexpr u32 SEA[6] = { logo_colour::q(16, 14, 48), logo_colour::q(34, 22, 72), logo_colour::q(80, 34, 86), logo_colour::q(150, 62, 78), logo_colour::q(232, 128, 72), logo_colour::q(255, 208, 120) };
    static constexpr u32 GLOW[5] = { logo_colour::q(6, 6, 16), logo_colour::q(22, 12, 24), logo_colour::q(40, 20, 30), logo_colour::q(66, 32, 34), logo_colour::q(98, 48, 38) };
    static constexpr u32 DUSK[6] = { logo_colour::q(6, 6, 16), logo_colour::q(14, 10, 30), logo_colour::q(24, 14, 40), logo_colour::q(40, 20, 48), logo_colour::q(62, 28, 54), logo_colour::q(92, 40, 56) };
    struct Letter { Pic pic; std::vector<uint8_t> metal; };
    struct Run { int at, order; };
    std::vector<Thing> things_;
    std::vector<uint8_t> floor_;
    std::vector<float> far_, sparks_;
    std::vector<uint8_t> mask_;                            // 1 gate, 2 door, 4 pads, 8 traces
    std::vector<u32> gate_, front_, view_, back_;                 // the gate as drawn, as lit at this moment, what is seen through the door
    std::vector<Run> runs_;
    Pic shut_, tiny_;
    std::vector<uint8_t> leaf_;
    Letter letters_[8];

    bool prepareWestgate() {
        static const char* const names[15] = { "alu", "band", "blue", "body", "cap", "chip1", "chip2", "cold", "gold", "pin", "roof", "steel", "stone", "vent", "warm" };
        for (const char* n : names) { const Part& p = part(std::string("t.") + n); if (p.d.empty() || p.w % 4) return false; tex_.push_back({ p.w / 4, p.h, p.d.data() }); texName_.push_back(n); }
        const std::vector<float> th = numbers("wg.things");
        for (size_t i = 0; i + 7 < th.size(); i += 8) { Thing t; t.z = th[i]; t.kind = (int)th[i + 1]; for (int k = 0; k < 6; ++k) t.a[k] = th[i + 2 + (size_t)k]; things_.push_back(t); }
        std::stable_sort(things_.begin(), things_.end(), [](const Thing& a, const Thing& b) { return a.z > b.z; });
        floor_ = part("wg.floor").d; mask_ = part("wg.mask").d; leaf_ = part("wg.leaf").d; sparks_ = numbers("wg.sparks");
        if (floor_.size() != (size_t)FLOOR * FLOOR || mask_.size() != px.size() || leaf_.size() != (size_t)HALF * (BASE - SPRING + HALF)) return false;
        far_.resize(floor_.size());                        // far away the floor blurs along the road
        for (int x = 0; x < FLOOR; ++x) for (int z = 0; z < FLOOR; ++z) { int s = 0; for (int k = -8; k <= 8; ++k) s += floor_[(size_t)((z + k) & (FLOOR - 1)) * FLOOR + x] & 127; far_[(size_t)z * FLOOR + x] = (float)s / 17.0f; }
        const Pic g = picture("wg.gate"); gate_.assign(px.size(), 0);
        for (int y = 0; y < g.h; ++y) for (int x = 0; x < g.w; ++x) if (g.ix[(size_t)y * g.w + x]) gate_[(size_t)(y + g.y) * W + x + g.x] = g.at(y * g.w + x);
        const std::vector<int16_t> o = shorts("wg.order"); size_t k = 0;
        for (size_t i = 0; i < mask_.size(); ++i) if (mask_[i] & 8 && k < o.size()) runs_.push_back({ (int)i, o[k++] });
        shut_ = picture("wg.shut"); tiny_ = picture("wg.tiny");
        for (int i = 0; i < 8; ++i) { const std::string n = "wg.l" + std::to_string(i); letters_[i].pic = picture(n); letters_[i].metal = part(n + ".m").d; if (letters_[i].metal.size() != letters_[i].pic.ix.size() || letters_[i].metal.empty()) return false; }
        view_.assign(px.size(), 0);
        return shut_.w == 2 * HALF && !tiny_.ix.empty();
    }
    // the gate as a body: the walls of the passage, the front, a rounded moulding round the arch, the keystone with its bevels, the arrow on it
    void solid(float up, float op, const std::vector<u32>& front, float lamp) {
        struct P2 { float x, y; };
        static constexpr float G = 9 * 320.0f;
        static const auto ring = [](float g) { std::vector<P2> v{ { CX - HALF - g, BASE }, { CX - HALF - g, 165 } }; for (int i = 0; i < 19; ++i) { const float a = PI * (float)i / 18; v.push_back({ CX - (HALF + g) * std::cos(a), SPRING - (HALF + g) * std::sin(a) }); } v.push_back({ CX + HALF + g, 165 }); v.push_back({ CX + HALF + g, BASE }); return v; };
        static const std::vector<P2> arch = ring(0), outer = ring(8);
        const auto mk = [](P2 p, float z) { return P3{ p.x - CX, BASE - p.y, G + z }; };
        const auto mul = [](V3 c, float k) { return V3{ c.r * k, c.g * k, c.b * k }; };
        const auto both = [&](const P3* p, const UV* u, const V3* c, int n, const Tex* t) {         // seen from either side
            P3 p2[4]; UV u2[4]; V3 c2[4]; for (int i = 0; i < n; ++i) { p2[i] = p[n - 1 - i]; u2[i] = u[n - 1 - i]; c2[i] = c[n - 1 - i]; }
            face(p, u, n, t, nullptr, 0, 0, c); face(p2, u2, n, t, nullptr, 0, 0, c2);
        };
        const V3 base{ 0.42f, 0.46f, 0.66f }, warm{ 1.9f * op, 1.0f * op, 0.55f * op };
        const Tex *stone = tex("stone"), *steel = tex("steel"), *blue = tex("blue");
        faces_.clear();
        for (size_t i = 0; i + 1 < arch.size(); ++i) {
            const P2 p = arch[i], r = arch[i + 1]; const float nx = r.y - p.y, ny = p.x - r.x, k = 0.75f + 0.35f * (std::fabs(nx) / (std::fabs(nx) + std::fabs(ny) + 1e-6f)), l = std::max(0.4f, std::hypot(nx, ny) / 32);
            const V3 a = mul(base, 0.75f * k), b{ (base.r * 0.5f + warm.r) * k, (base.g * 0.5f + warm.g) * k, (base.b * 0.5f + warm.b) * k };
            const P3 q4[4] = { mk(p, 0), mk(r, 0), mk(r, DEEP), mk(p, DEEP) }; const UV u[4] = { { 0, 0 }, { 0, l }, { 1, l }, { 1, 0 } }; const V3 c[4] = { a, a, b, b };
            both(q4, u, c, 4, stone);
        }
        paint(up);
        plane(214, 34, 426, BASE, G / 320 - cam_, up, true, [&](int x, int y) { return mask_[(size_t)y * W + x] & 1 ? front[(size_t)y * W + x] : 0u; });
        const auto bevel = [&](const std::vector<P2>& ro, const std::vector<P2>& ri, float z0, float z1, const Tex* t, float bright, bool closed) {
            const size_t n = ro.size();
            for (size_t i = 0; i < (closed ? n : n - 1); ++i) {
                const size_t j = (i + 1) % n; float nx = ro[j].y - ro[i].y, ny = ro[i].x - ro[j].x, ln = std::hypot(nx, ny); if (ln == 0) ln = 1; nx /= ln; ny /= ln;
                const V3 c = mul({ 0.95f, 0.98f, 1.12f }, std::max(0.14f, bright * (0.62f - 0.42f * ny - 0.30f * nx))), lo = mul(c, 0.85f), hi = mul(c, 1.1f);
                const P3 p[4] = { mk(ro[i], z0), mk(ro[j], z0), mk(ri[j], z1), mk(ri[i], z1) }; const UV u[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; const V3 cs[4] = { lo, lo, hi, hi };
                both(p, u, cs, 4, t);
            }
        };
        const auto cap = [&](const std::vector<P2>& poly, float z, const Tex* t, V3 col) {
            P2 m{ 0, 0 }; for (const P2& p : poly) { m.x += p.x / (float)poly.size(); m.y += p.y / (float)poly.size(); }
            const auto f = [&](P2 p) { return mul(col, 1.12f - 0.010f * (p.y - 26)); };
            for (size_t i = 0; i < poly.size(); ++i) { const P2 a = poly[i], b = poly[(i + 1) % poly.size()]; const P3 p[3] = { mk(m, z), mk(a, z), mk(b, z) }; const UV u[3]{}; const V3 c[3] = { f(m), f(a), f(b) }; both(p, u, c, 3, t); }
        };
        static const std::vector<P2> midr = [] { std::vector<P2> v; for (size_t i = 0; i < arch.size(); ++i) v.push_back({ (arch[i].x + outer[i].x) / 2, (arch[i].y + outer[i].y) / 2 }); return v; }(), archR(arch.rbegin(), arch.rend()), midR(midr.rbegin(), midr.rend());
        bevel(outer, midr, -1, -7, steel, 1.5f, false); bevel(archR, midR, -1, -7, steel, 1.35f, false); paint(up);
        static const std::vector<P2> K{ { CX - 25, 26 }, { CX + 25, 26 }, { CX + 17, 74 }, { CX - 17, 74 } }, K2{ { CX - 18, 33 }, { CX + 18, 33 }, { CX + 12, 67 }, { CX - 12, 67 } };
        bevel(K, K2, -16, -22, steel, 1.45f, true);
        { const V3 d = mul(base, 0.5f), c[4] = { d, d, d, d }; const P3 p[4] = { mk(K[3], 0), mk(K[2], 0), mk(K[2], -16), mk(K[3], -16) }; const UV u[4] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; both(p, u, c, 4, stone); }
        paint(up);
        cap(K2, -20, blue, { 0.42f + 0.25f * lamp, 0.42f + 0.25f * lamp, 0.62f + 0.3f * lamp }); paint(up);
        static const std::vector<P2> AR{ { CX, 39 }, { CX + 11, 51 }, { CX + 5, 51 }, { CX + 5, 60 }, { CX - 5, 60 }, { CX - 5, 51 }, { CX - 11, 51 } }, AI{ { CX, 42 }, { CX + 6.5f, 49 }, { CX + 3, 49 }, { CX + 3, 58 }, { CX - 3, 58 }, { CX - 3, 49 }, { CX - 6.5f, 49 } };    // straight on, through the gate
        static const std::vector<P2> T1{ AI[0], AI[1], AI[6] }, T2{ AI[2], AI[3], AI[4], AI[5] };
        const float g = 0.55f + 0.75f * lamp;
        bevel(AR, AI, -21, -27, blue, 1.6f * g, true); paint(up);
        const V3 on{ 1.5f * g + 1.2f * lamp, 1.35f * g + 0.5f * lamp, 1.15f * g };
        cap(T1, -27, blue, on); cap(T2, -27, blue, on); paint(up);
    }
    void road(float T, float dim, bool farGate) {
        const float city = 1 - ease((T - CITY_OUT) / (CITY_GONE - CITY_OUT));       // the town melts away while the eye comes to rest
        T = std::floor(T * 17.5f + 1e-4f) / 17.5f;
        const float u = clamp(T / FLIGHT), gd = 1 + 8 * std::pow(1 - u, 1.7f), cam = 9 - gd, up = ease(T / 0.7f), sway = 70 * std::sin(T * 1.15f + 0.3f) * std::pow(1 - u, 1.2f);
        for (int y = 0; y < HZ; ++y) {
            const float lv = std::pow(clamp(((float)y + 0.5f - 70) / (HZ - 70), 0, 0.99f), 1.7f) * up * (0.55f + 0.45f * dim);
            const u32 c[2] = { DUSK[step(6, lv, 0, y)], DUSK[step(6, lv, 1, y)] };
            for (int x = 0; x < W; ++x) at(x, y) = c[x & 1];
        }
        { const u32 c = DUSK[std::clamp((int)(5 * up * (0.5f + 0.5f * dim)), 0, 5)]; std::fill(&at(0, HZ), &at(0, HZ) + W, c); }
        float lev[W];
        for (int y = HZ + 1; y < H; ++y) {
            const float dep = (float)EYE / ((float)y + 0.5f - HZ), mix = clamp((dep - 1.1f) / 1.6f), fog = clamp(1.12f - (dep - 0.2f) * 0.13f, 0.12f, 1) * up * dim;
            const int wz = (int)((dep + cam) * 320.0f) & (FLOOR - 1);
            const uint8_t* near = &floor_[(size_t)wz * FLOOR]; const float* fr = &far_[(size_t)wz * FLOOR];
            const float wide = 12 + 10 * dep; const bool dashed = (int)std::fmod((dep + cam) * 320.0f, 96.0f) < 48, flat = dep > 2.6f, hotRow = dep < 2.2f;
            float X = (0.0f - 320.0f) * dep + sway, total = 0;
            for (int x = 0; x < W; ++x) {
                const float Xx = X + (float)x * dep; int ix = (int)Xx; if (Xx < (float)ix) --ix;
                const uint8_t a = near[ix & (FLOOR - 1)];
                float v = (float)(a & 127) * (1 - mix) + fr[ix & (FLOOR - 1)] * mix;
                total += v;
                if (hotRow && a & 128) { float m = std::fmod((float)wz - T * 420 + (float)(((ix >> 4) * 37)), 171.0f); if (m < 0) m += 171; if (m < wide) v = 5.6f; }
                lev[x] = v;
            }
            total *= 0.9f / W;
            for (int x = 0; x < W; ++x) {
                const float r = std::fabs(X + (float)x * dep); float v = flat ? total : lev[x];
                if (r < 49) v = r >= 45 ? 4.2f : r < 2 && dashed ? 5.2f : 0.6f;
                v *= fog;
                const int k = std::clamp((int)clamp(v + 0.25f * bayer(x, y) - 0.1f, 0, 6) + 1, 0, 7);
                at(x, y) = v < 0.35f ? NIGHT : k ? BOARD[std::min(k, 7) - 1] : NIGHT;
            }
        }
        if (farGate) {
            look(sway, cam);
            plane(275, 71, 365, 214, gd + DEEP / 320, up, true, [&](int x, int y) { const int i = x < 275 || x >= 365 || y < 71 || y >= 214 ? 0 : (y - 71) * 90 + x - 275; return shut_.ix[(size_t)i] ? shut_.at(i) : 0u; });
            solid(up, 0, gate_, 0);
        }
        if (city <= 0) return;
        if (city < 1) back_ = px;
        for (const Thing& t : things_) { const float d = t.z / 320 - cam; if (d < -0.6f || d > 8.2f) continue; look(sway, cam); model(t); paint(up); }
        if (city < 1) for (size_t i = 0; i < px.size(); ++i) if (px[i] != back_[i]) px[i] = mix(back_[i], px[i], city);
    }
    void westgate(float T) {
        const float t = T - SH;
        if (T < FLIGHT) { road(T, 1, true); return; }
        const float op = ease((t - 1.45f) / 0.85f) * (1 - ease((t - 7.05f) / 0.5f)), th = op * 86.0f * PI / 180.0f;
        road(T, 1 - 0.62f * ease((t - 1.9f) / 0.6f), false);
        if (op > 0) {                                      // the light that falls through the opening
            const float lim = t < 1.6f ? 1.0f : 0.6f, turn = 0.6f * std::sin(t * 0.8f);
            for (int y = 0; y < H; ++y) {
                const float yy = (float)y + 0.5f, dy = (yy - 140) * 1.1f, fk = clamp((yy - BASE + 6) / 12) * clamp(1.2f - (yy - BASE) / 175), half = HALF + (yy - BASE) * 1.05f, under = HALF + std::max(yy - BASE, 0.0f) * 1.05f;
                for (int x = 0; x < W; ++x) {
                    const float dx = (float)x + 0.5f - CX, r2 = dx * dx + dy * dy;
                    float g = r2 < 62500.0f ? (1 - std::sqrt(r2) / 250) * 0.62f : 0.0f;
                    if (fk > 0 && std::fabs(dx) < half) g = std::max(g, fk * (0.62f + (sn(dx / under * 9 + turn) > -0.25f ? 0.36f : 0.0f)));
                    if (g <= 0) continue;
                    const int k = step(5, op * g * 0.95f, x, y);
                    if (k > 0 && (y < HZ || k > 1) && (float)sum(GLOW[k]) > (float)sum(at(x, y)) * lim) at(x, y) = GLOW[k];
                }
            }
        }
        // the view: sky in bands, the sun with its bars, the sea and its glitter; then the leaves turned about their hinges
        const int top = SPRING - HALF; const float sy = 142 + 5 * clamp((t - 1.4f) / 6);
        for (int y = top; y < BASE; ++y) for (int x = CX - HALF; x < CX + HALF; ++x) {
            const size_t i = (size_t)y * W + x; if (!(mask_[i] & 2)) { view_[i] = 0; continue; }
            const float xx = (float)x + 0.5f, yy = (float)y + 0.5f; u32 c;
            if (y < HZ) {
                c = SKY[step(8, (yy - 66) / (HZ - 58), x, y)];
                if (std::hypot(xx - CX, yy - sy) < 27) { c = SKY[7 - std::clamp((int)((yy - sy + 27) / 18), 0, 2)]; for (int j = 0; j < 5; ++j) if (y == (int)(sy + 6 + (float)j * 5)) c = SKY[4]; }
            } else {
                const float gl = sn((float)y * 1.9f + t * 5) * 0.5f + sn((float)x * 0.55f + (float)y * 2.3f - t * 7) * 0.5f, near = clamp(1 - std::fabs(xx - CX) / (16 + (yy - HZ) * 0.55f));
                c = SEA[std::clamp((int)(0.6f + near * 3.2f + (gl > 0.25f ? near * 2.4f : 0) + (gl > 0.6f ? 0.8f : 0)), 0, 5)];
            }
            view_[i] = c;
        }
        const int dh = BASE - top;
        if (th < 85.0f * PI / 180.0f) for (int side = 0; side < 2; ++side) {
            int seen = -1;
            for (int j = 0; j < HALF * 4; ++j) {
                const float u = (float)j * 0.25f, z = 150 / (150 + u * std::sin(th)); const int col = (int)std::nearbyint(u * std::cos(th) * z - 0.5f);
                if (col <= seen || col >= HALF) continue;
                seen = col;
                const int X = side ? CX + HALF - 1 - col : CX - HALF + col;
                for (int y = 0; y < dh; ++y) {
                    const int src = (int)std::nearbyint((float)(y + top - 150) / z + (float)(150 - top));
                    if (src < 0 || src >= dh || !(leaf_[(size_t)src * HALF + (int)u] & 128) || !(leaf_[(size_t)y * HALF + col] & 128)) continue;
                    view_[(size_t)(y + top) * W + X] = STEEL[std::clamp((leaf_[(size_t)src * HALF + (int)u] & 127) - (int)(op * 2.2f), 0, 6)];
                }
            }
        }
        look(0, 8);
        plane(275, 71, 365, 214, 1 + DEEP / 320, 1, false, [&](int x, int y) { return mask_[(size_t)y * W + x] & 2 ? view_[(size_t)y * W + x] : 0u; });
        front_ = gate_;                                    // the current in the copper
        const float cur = (t - 0.55f) * 210;
        for (const Run& r : runs_) {
            const float o = (float)r.order; u32& c = front_[(size_t)r.at];
            if (t < 1.45f) { if (o < cur) c = BOARD[4]; if (std::fabs(o - cur) < 9) c = BOARD[6]; if (o < cur - 9 && o > cur - 34) c = BOARD[5]; }
            else { float w = std::fmod(o - t * 120, 60.0f); if (w < 0) w += 60; c = w < 3 ? BOARD[6] : w < 8 ? BOARD[5] : BOARD[4]; }
        }
        if (t > 1.25f) for (int y = 34; y < BASE; ++y) for (int x = 214; x < 426; ++x) if (mask_[(size_t)y * W + x] & 4) front_[(size_t)y * W + x] = BOARD[5];
        solid(1, op, front_, ease((t - 1.25f) / 0.12f) * (0.75f + 0.25f * std::sin(t * 6)));
        // the letters come from in front of the screen, each hits its place
        const auto land = [](int i) { return 2.05f + 0.075f * (float)i; };
        for (int i = 0; i < 8; ++i) {
            const float s = (t - (land(i) - 0.28f)) / 0.28f; const Pic& p = letters_[i].pic; const std::vector<uint8_t>& metal = letters_[i].metal;
            if (s <= 0) continue;
            if (s >= 0.9999f) {
                const float g0 = t < 5 ? 3.0f : 5.7f, gx = 40 + (t - g0) / 0.6f * 600; const bool glint = t > g0 && t < g0 + 0.7f, hit = t - land(i) < 0.07f;
                for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) {
                    const int k = y * p.w + x; if (!p.ix[(size_t)k]) continue;
                    u32 c = p.at(k);
                    if (metal[(size_t)k] && (hit || (glint && std::fabs((float)(x + p.x) + 0.5f + ((float)(y + p.y) + 0.5f - 246) * 0.5f - gx) < 7))) c = STEEL[6];
                    at(x + p.x, y + p.y) = c;
                }
                continue;
            }
            const float z = 1 + 5 * std::pow(1 - s, 1.5f), my = (float)(2 * p.y + p.h) / 2 - 60 * (1 - s), mx = (float)(2 * p.x + p.w) / 2 + (float)(2 * p.x + p.w - 2 * CX) * 0.6f * (1 - s);
            const int h = (int)((float)p.h * z), w = (int)((float)p.w * z), ty = (int)(my - (float)h / 2), tx = (int)(mx - (float)w / 2);
            for (int y = std::max(0, ty); y < std::min(H, ty + h); ++y) for (int x = std::max(0, tx); x < std::min(W, tx + w); ++x) {
                if (s < 0.45f && (x + y) & 1) continue;    // still a mesh while it is far too near
                const int k = std::min(p.h - 1, (int)((float)(y - ty) / z)) * p.w + std::min(p.w - 1, (int)((float)(x - tx) / z));
                if (p.ix[(size_t)k]) at(x, y) = p.at(k);
            }
        }
        for (size_t i = 0; i + 4 < sparks_.size(); i += 5) {
            const int n = (int)sparks_[i]; const float a = sparks_[i + 1], v = sparks_[i + 2], life = sparks_[i + 3], s = t - land(n);
            if (s <= 0 || s >= life) continue;
            const Pic& p = letters_[n].pic; const int x = (int)((float)p.x + (float)p.w * sparks_[i + 4] + std::cos(a) * v * s), y = (int)((float)(p.y + p.h - 4) - std::fabs(std::sin(a)) * v * s + 200 * s * s);
            const u32 c[4] = { STEEL[6], SKY[7], SKY[5], SKY[4] }; const u32 k = c[std::min(3, (int)(4 * s / life))]; dot(x, y, k); dot(x + 1, y, k);
        }
        const float lim = 200 + (float)(int)(clamp((t - 2.85f) / 0.45f) * (W + 1)) * 0.4f;
        for (int y = 0; y < tiny_.h; ++y) for (int x = 0; x < tiny_.w; ++x) if (tiny_.ix[(size_t)y * tiny_.w + x] && (float)(x + tiny_.x) < lim) at(x + tiny_.x, y + tiny_.y) = tiny_.at(y * tiny_.w + x);
        lower(1 - ease((t - 8.15f) / 1.05f));
    }
    void lower(float a) {                                  // the palette goes down
        if (a >= 1) return;
        uint8_t lut[3][256];
        for (int s = 0; s < 3; ++s) { const float b = (float)(((int)chan(NIGHT, s * 8) * 31 + 127) / 255); for (int v = 0; v < 256; ++v) lut[s][v] = (uint8_t)((int)std::nearbyint(b + ((float)((v * 31 + 127) / 255) - b) * a) * 255 / 31); }
        for (u32& c : px) c = logo_colour::rgb(lut[2][c >> 16 & 255], lut[1][c >> 8 & 255], lut[0][c & 255]);
    }

    // ------------------------------------------------ NIGHTWICK
    static constexpr u32 MOON[6] = { logo_colour::q(22, 26, 58), logo_colour::q(42, 50, 92), logo_colour::q(74, 86, 128), logo_colour::q(118, 132, 168), logo_colour::q(172, 184, 204), logo_colour::q(226, 232, 232) };
    static constexpr u32 FIRE[5] = { logo_colour::q(132, 26, 24), logo_colour::q(208, 66, 24), logo_colour::q(248, 138, 32), logo_colour::q(255, 206, 74), logo_colour::q(255, 246, 196) };
    static constexpr u32 GLOWN[5] = { logo_colour::q(6, 6, 16), logo_colour::q(14, 11, 22), logo_colour::q(26, 16, 24), logo_colour::q(42, 24, 26), logo_colour::q(66, 38, 30) };
    static constexpr u32 NSKY[6] = { logo_colour::q(6, 6, 16), logo_colour::q(9, 11, 28), logo_colour::q(13, 17, 40), logo_colour::q(20, 26, 56), logo_colour::q(30, 38, 76), logo_colour::q(44, 52, 96) };
    static constexpr u32 WATER[4] = { logo_colour::q(6, 8, 20), logo_colour::q(10, 13, 32), logo_colour::q(18, 24, 52), logo_colour::q(36, 46, 86) };
    static constexpr u32 INK = logo_colour::q(20, 10, 22), GOLD5 = logo_colour::q(255, 240, 190);
    std::vector<uint8_t> part8_, nmask_;                   // group << 4 | step; 1 moon, 2 ink
    std::vector<u32> npal_[5];
    std::vector<float> dist_, stars_, embers_, match_, bats_, bells_;
    std::vector<int16_t> wins_;
    std::vector<u32> high_;
    Pic slogan_, land_[3];
    float fx_ = 0, fy_ = 0, wick_ = 0;

    bool prepareNightwick() {
        part8_ = part("nw.part").d; nmask_ = part("nw.mask").d;
        for (int i = 0; i < 5; ++i) npal_[i] = palette("nw.pal" + std::to_string(i));
        const std::vector<float> a = numbers("nw.at"); if (a.size() != 3 || part8_.size() != px.size() || nmask_.size() != px.size()) return false;
        fx_ = a[0]; fy_ = a[1]; wick_ = a[2];
        stars_ = numbers("nw.stars"); embers_ = numbers("nw.embers"); match_ = numbers("nw.sparks"); bats_ = numbers("nw.bats"); bells_ = numbers("nw.bells"); wins_ = shorts("nw.wins");
        slogan_ = picture("nw.slogan"); land_[0] = picture("nw.far"); land_[1] = picture("nw.mid"); land_[2] = picture("nw.town");
        dist_.resize(px.size());
        for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) dist_[(size_t)y * W + x] = std::hypot((float)x + 0.5f - fx_, ((float)y + 0.5f - fy_) * 0.9f);
        high_.assign(px.size(), 0);
        return bells_.size() == 5 && !slogan_.ix.empty();
    }
    // the inside of a polygon given in dots: get(x, y) for each dot covered by at least `least`
    template <class Put> static void fill(const std::vector<std::array<float, 2>>& p, int sub, float least, Put put) {
        float y0 = 1e9f, y1 = -1e9f; for (const auto& a : p) { y0 = std::min(y0, a[1]); y1 = std::max(y1, a[1]); }
        std::vector<float> cover((size_t)W), xs;
        for (int y = std::max(0, (int)std::floor(y0)); y < std::min(H, (int)std::ceil(y1) + 1); ++y) {
            std::fill(cover.begin(), cover.end(), 0.0f); int lo = W, hi = 0;
            for (int s = 0; s < sub; ++s) {
                const float Y = (float)y + ((float)s + 0.5f) / (float)sub; xs.clear();
                for (size_t i = 0; i < p.size(); ++i) { const auto &a = p[i], &b = p[(i + 1) % p.size()]; if ((a[1] <= Y) != (b[1] <= Y)) xs.push_back(a[0] + (b[0] - a[0]) * (Y - a[1]) / (b[1] - a[1])); }
                std::sort(xs.begin(), xs.end());
                for (size_t i = 0; i + 1 < xs.size(); i += 2) {
                    const float a = clamp(xs[i], 0, W), b = clamp(xs[i + 1], 0, W); if (b <= a) continue;
                    const int xa = (int)a, xb = std::min(W - 1, (int)b); lo = std::min(lo, xa); hi = std::max(hi, xb + 1);
                    for (int x = xa; x <= xb; ++x) cover[(size_t)x] += (std::min(b, (float)x + 1) - std::max(a, (float)x)) / (float)sub;
                }
            }
            for (int x = lo; x < hi; ++x) if (cover[(size_t)x] >= least) put(x, y);
        }
    }
    void put(const Pic& p, int down, float up) {
        for (int y = 0; y < p.h && y + p.y + down < H; ++y) for (int x = 0; x < p.w; ++x) if (p.ix[(size_t)y * p.w + x]) { const u32 c = p.at(y * p.w + x); at(x + p.x, y + p.y + down) = up < 1 ? tone(c, up) : c; }
    }
    void harbour(float T, float cam) {
        constexpr int ground = 340, lx = 556;
        const float up = ease(T / 0.9f), stay = 1 - ease((T - 4.55f) / 0.95f), thin = 2.0f * ease((T - 3.9f) / 1.25f), see = up * stay;    // the clouds melt, then the town sinks into the night
        u32 sky[6]; for (int i = 0; i < 6; ++i) sky[i] = tone(NSKY[i], stay);
        for (int y = 0; y < H; ++y) {
            const float sy = (float)y + 0.5f - cam * 0.62f, lv = std::pow(clamp((sy - 60) / 230, 0, 0.96f), 1.4f) * up; const int k[2] = { step(6, lv, 0, y), step(6, lv, 1, y) };
            const bool cloudy = up >= 1 && sy > 90 && sy < 235;
            const float a = T * 0.10f + std::sin(sy * 0.05f) * 2, b = sy * 0.11f - T * 0.07f, c = sy * 0.21f;
            for (int x = 0; x < W; ++x) {
                int i = k[x & 1];
                if (cloudy) { const float xx = (float)x + 0.5f, cl = sn(xx * 0.011f + a) + sn(xx * 0.027f + b) * 0.6f + sn(c + xx * 0.004f) * 0.9f; i = std::min(5, i + (cl > 1.75f + thin ? 2 : cl > 1.25f + thin ? 1 : 0)); }
                if (i > 0 && sky[i] != NIGHT) at(x, y) = sky[i];
            }
        }
        const int shy = (int)std::nearbyint(cam), top = ground + 7 + shy;
        put(land_[0], (int)std::nearbyint(cam * 0.74f), see); put(land_[1], (int)std::nearbyint(cam * 0.86f), see); put(land_[2], shy, see);
        for (size_t i = 0; i + 4 < wins_.size(); i += 5) {
            const int a = wins_[i], b = wins_[i + 1] + shy, c = wins_[i + 2], e = wins_[i + 3];
            if (T >= bells_[(size_t)wins_[i + 4]] || b + e >= H) continue;
            for (int y = 0; y < e; ++y) for (int x = 0; x < c; ++x) at(a + x, b + y) = x == c / 2 ? logo_colour::rgb(60, 34, 24) : y < e / 2 ? logo_colour::q(255, 206, 110) : logo_colour::q(226, 150, 62);
        }
        if (top < H) {
            for (int y = top; y < H; ++y) {
                const float r = (float)(y - top) + 0.5f, a = r * 1.7f + T * 1.6f, b = r * 0.9f - T * 1.1f;
                for (int x = 0; x < W; ++x) {
                    const float xx = (float)x + 0.5f, wv = sn(xx * 0.09f + a) + sn(xx * 0.031f + b); const int k = wv > 1.75f && r > 14 ? 3 : wv > 1.35f ? 2 : wv > 0.5f ? 1 : 0;
                    at(x, y) = see >= 1 ? WATER[k] : tone(WATER[k], see);
                }
            }
            for (size_t i = 0; i + 4 < wins_.size(); i += 5) {
                if (T >= bells_[(size_t)wins_[i + 4]]) continue;
                const int a = wins_[i], y0 = top + (int)((float)(ground - wins_[i + 1]) * 0.45f);
                for (int j = 0; j < 16; j += 2) { const int o = (int)std::nearbyint(1.6f * std::sin((float)j * 1.3f + T * 5 + (float)a)); if (j < 8 || (j + (int)(T * 6)) % 4 == 0) for (int x = 0; x < wins_[i + 2]; ++x) dot(a + o + x, y0 + j, j < 8 ? logo_colour::rgb(124, 78, 48) : logo_colour::rgb(72, 46, 42)); }
            }
        }
        if (T < bells_[4] && up > 0.5f) {                  // the beam of the lighthouse goes round
            const int ly = 202 + shy; const float ang = T * 1.55f + 2.2f, dx = std::cos(ang), near = std::max(0.0f, std::sin(ang)), ax = std::fabs(dx), ln = 60 + 560 * ax, sg = dx > 0 ? 1.0f : -1.0f, root = std::sqrt(ax);
            for (int x = 0; x < W; ++x) {
                const float u = ((float)x + 0.5f - lx) * sg / ln; if (u <= 0 || u >= 1) continue;
                const float half = 3 + u * (12 + 26 * near + 10 * ax), g = (1 - u) * root; if (g <= 0.25f) continue;
                for (int y = std::max(0, (int)((float)ly - half) - 1); y < std::min(H, (int)((float)ly + half) + 2); ++y) if (std::fabs((float)y + 0.5f - (float)ly) < half && (((x + y) & 1) == 0 || g > 0.72f)) {
                    u32& c = at(x, y); const auto add = [&](int s, int v) { return (u32)(std::min(255, (int)(c >> s & 255) + v) / 8 * 8) << s; }; c = 0xFF000000u | add(16, 40) | add(8, 38) | add(0, 34);
                }
            }
            if (ly < H - 8) { const float rr = 3 + 5 * near * near * near; for (int y = std::max(0, ly - 12); y < std::min(H, ly + 12); ++y) for (int x = lx - 12; x < lx + 12; ++x) { const float d = std::hypot((float)x + 0.5f - lx, (float)y + 0.5f - (float)ly); if (d < rr + 3 && ((x + y) & 1) == 0) at(x, y) = logo_colour::rgb(255, 206, 110); else if (d < rr) at(x, y) = logo_colour::rgb(255, 247, 198); } }
        }
    }
    // one layer of the flame. The body is one: `whole` is the height of the outermost layer, and every layer bends and swells by where a dot of it
    // stands in that body, not by its own length, so the bright core never leaves the red around it
    std::vector<std::array<float, 2>> tongue(float k, float up, float lift, float t, float blow, float whole) const {
        const float b = wick_ - 6 - lift, h = 86 * up, w = 21 * k * (0.96f + 0.05f * std::sin(t * 13)); float px_[41], py[41], r[41];
        for (int i = 0; i < 41; ++i) {
            const float s = (float)i / 40, S = clamp((lift + h * s) / (86 * whole));
            px_[i] = fx_ + 7 * std::sin(S * 3.4f + std::sin(t * 2.3f) * 0.5f) * S + 5 * S * S * std::sin(t * 3.1f + 0.8f) + 2.2f * S * std::sin(t * 11 - S * 7) + blow * 44 * S;
            py[i] = b - h * s; r[i] = w * std::sin(PI * std::pow(s, 0.62f)) * (1 - 0.35f * s) * (1 + 0.10f * std::sin(t * 17 - S * 9) * S);
        }
        std::vector<std::array<float, 2>> o(82);
        for (int i = 0; i < 41; ++i) {
            const int a = std::max(0, i - 1), e = std::min(40, i + 1); float n = std::hypot(px_[e] - px_[a], py[e] - py[a]); if (n == 0) n = 1;
            const float nx = (py[e] - py[a]) / n, ny = -(px_[e] - px_[a]) / n; o[(size_t)i] = { px_[i] + nx * r[i], py[i] + ny * r[i] }; o[(size_t)(81 - i)] = { px_[i] - nx * r[i], py[i] - ny * r[i] };
        }
        return o;
    }
    void nightwick(float T) {
        constexpr float ON = 0.95f, OUT = 6.95f;
        const float t = T - SH, cam = 270 * ease((T - 3.7f) / 1.9f), dark = t - OUT;
        const int high = (int)std::nearbyint((270 - cam) * 0.62f);
        // two breaths: the flame cowers, comes back, fights for its life, goes out for good; the name sinks into the dark with it
        const float alive = along(dark, { { 0, 1 }, { 0.14f, 0.42f }, { 0.46f, 0.74f }, { 0.62f, 0.62f }, { 0.80f, 0.26f }, { 0.96f, 0.32f }, { 1.12f, 0.16f }, { 1.24f, 0.20f }, { 1.42f, 0 } });
        const float bend = along(dark, { { 0, 0 }, { 0.12f, 0.9f }, { 0.40f, 0.1f }, { 0.58f, 0 }, { 0.72f, 1.2f }, { 0.94f, 0.7f }, { 1.10f, 0.9f }, { 1.42f, 0.3f } });
        const float size = ease((t - ON) / 0.35f) * (1 + 0.35f * std::exp(-((t - ON - 0.25f) / 0.12f) * ((t - ON - 0.25f) / 0.12f))) * alive, flick = 0.035f * std::sin(t * 19) + 0.025f * std::sin(t * 7.3f);
        const float reach = 520 * ease((t - ON) / 1.35f) * (1 + flick * 0.5f) * std::pow(alive, 0.8f), amb = 0.34f * ease((T - 0.2f) / 1.2f) * (1 - ease((dark - 1.5f) / 0.9f));
        std::fill(px.begin(), px.end(), NIGHT);
        for (size_t i = 0; i + 3 < stars_.size(); i += 4) {
            const float b = stars_[i + 3] * ease(T / 0.9f) * (1 - ease((dark - 1.7f) / 0.9f)) * (0.75f + 0.25f * std::sin(t * 3 + stars_[i + 2])); const int k = (int)clamp(b + 0.3f, 0, 4);
            const u32 c[5] = { 0, MOON[0], MOON[1], MOON[2], MOON[4] }; if (k) dot((int)stars_[i], (int)stars_[i + 1] + 110 - (int)((270 - cam) * 0.4f), c[k]);
        }
        if (cam < 269) harbour(T, cam);
        // light is only a choice of a step in the ramp of each dot
        const float small = ease((t - 2.15f) / 0.5f), lit = ease((t - ON) / 0.5f) * alive, wave = (t - ON) / 0.75f, ring = 1 / (190 + 6 * std::sin(t * 7.3f) + 5 * std::sin(t * 19));
        const float g0 = t > 2.95f && t < 3.65f ? 2.95f : t > 5.95f && t < 6.65f ? 5.95f : -1.0f, gx = 20 + (t - g0) / 0.7f * 640;
        for (int y = 0; y < H; ++y) {
            const int Y = high ? y + high : y; if (Y >= H) break;          // the moon still above the frame: set in from below its place
            for (int x = 0; x < W; ++x) {
                const size_t i = (size_t)Y * W + x; const int p = part8_[i]; const uint8_t m = nmask_[i];
                if (high) { if (!(m & 1)) continue; }
                u32& o = at(x, y); const float d = dist_[i];
                if (p) {
                    const float l = clamp((reach - d) / 90); const int grp = (p >> 4) - 1, lv = p & 15; const std::vector<u32>& pal = npal_[grp];
                    const float g = grp == 0 ? clamp(amb + l * (1 - amb)) : grp == 1 ? clamp(amb * 0.4f + l * (1 + flick)) : grp == 3 ? l * small : l, f = (float)lv * g;
                    int k = (int)f; if (f - (float)k > 0.55f + bayer(x, Y) * 0.45f) ++k;
                    o = pal[(size_t)std::min({ k, lv, (int)pal.size() - 1 })];
                    if (grp == 2 && g0 > 0) { const float e = std::fabs((float)x + 0.5f + ((float)y + 0.5f - 236) * 0.5f - gx); if (e < 4) o = logo_colour::q(255, 255, 246); else if (e < 9) o = GOLD5; }
                }
                if (m & 2) o = INK;
                else if (lit > 0 && o == NIGHT) {          // the glow of the candle on the night: flat rings of dark tones, and the wave of the strike
                    const float g = clamp(1 - d * ring) * lit * 0.95f; if (g > 0.02f) o = GLOWN[step(5, g, x, y)];
                    if (wave > 0 && wave < 1 && ((x + y) & 1) == 0 && std::fabs(d - 30 - 560 * wave) < 9 * (1 - wave) + 2) o = wave < 0.5f ? GLOWN[3] : GLOWN[2];
                }
            }
        }
        if (size > 0.06f) {
            static const float tg[5][3] = { { 1, 1, 0 }, { 0.80f, 0.86f, 2 }, { 0.60f, 0.68f, 4 }, { 0.40f, 0.48f, 6 }, { 0.20f, 0.27f, 9 } };
            for (int i = 0; i < 5; ++i) fill(tongue(tg[i][0] * (0.55f + 0.45f * size), tg[i][1] * size, tg[i][2] * size, t, bend * 0.9f, size), 6, 0.5f, [&](int x, int y) { if (y >= 20 && y < 190 && x >= 190 && x < 450) at(x, y) = FIRE[i]; });
            for (int y = 0; (float)y + 0.5f < wick_ - 4; ++y) for (int x = 280; x < 360; ++x) if (nmask_[(size_t)y * W + x] & 2) at(x, y) = INK;
        }
        for (size_t i = 0; i + 2 < match_.size(); i += 3) {
            const float s = t - ON + 0.05f, life = match_[i + 2]; if (s <= 0 || s >= life) continue;
            const int x = (int)(fx_ + std::cos(match_[i]) * match_[i + 1] * s), y = (int)(wick_ - 16 + std::sin(match_[i]) * match_[i + 1] * s + 170 * s * s); const u32 c = FIRE[4 - (int)(4 * s / life)]; dot(x, y, c); dot(x + 1, y, c);
        }
        for (size_t i = 0; i + 4 < embers_.size(); i += 5) {
            const float s = t - embers_[i] - 0.4f, life = embers_[i + 4]; if (s <= 0 || s >= life || dark >= 0.7f) continue;
            const float y = wick_ - 60 - embers_[i + 2] * s * 1.6f; if (y > 2) dot((int)(fx_ + embers_[i + 1] + 5 * std::sin(s * 5 + embers_[i + 3])), (int)y, FIRE[3 - (int)(3 * s / life)]);
        }
        for (size_t i = 0; i + 3 < bats_.size(); i += 4) { // bats pass the light, small and far, then large and near
            const float side = bats_[i + 1], ph = bats_[i + 2], s = (t - bats_[i]) / 1.5f * bats_[i + 3]; if (s <= 0 || s >= 1) continue;
            const float k = 0.6f + 1.3f * s * s, x = fx_ + side * 40 + (side * 380 + 60 * std::sin(ph)) * s * s + 14 * std::sin(s * 9 + ph), y = 118 - 26 * std::sin(s * 3 + ph) - 70 * s * std::cos(ph), fl = 0.8f * std::sin(t * 26 + ph);
            const float w[9][2] = { { 0, -1.5f }, { 1, -3 }, { 2, -1.5f }, { 5, -2.5f - 3 * fl }, { 10, -5 * fl }, { 7, 1 - 2.5f * fl }, { 5, 0.5f - fl }, { 3, 2 }, { 0, 4 } };
            std::vector<std::array<float, 2>> p; for (int j = 0; j < 9; ++j) p.push_back({ x + 0.5f + w[j][0] * k, y + 0.5f + w[j][1] * k }); for (int j = 8; j >= 0; --j) p.push_back({ x + 0.5f - w[j][0] * k, y + 0.5f + w[j][1] * k });
            std::array<int, W> above; above.fill(-9); const u32 rim = lit > 0.3f ? GLOWN[4] : MOON[0];
            fill(p, 4, 0.25f, [&](int X, int Y) { at(X, Y) = above[(size_t)X] == Y - 1 ? logo_colour::rgb(4, 4, 10) : rim; above[(size_t)X] = Y; });
        }
        if (dark > 1.3f && dark < 2.9f) {                  // the wick still glows, weaker and weaker
            const u32 c[4] = { FIRE[2], FIRE[1], FIRE[0], logo_colour::q(66, 20, 24) }; const u32 k = c[std::min(3, (int)((dark - 1.3f) / 0.4f))];
            const int x = (int)fx_, y = (int)wick_ - 16; dot(x, y, k); dot(x, y + 1, k); if (dark < 2.3f) dot(x + 1, y + 1, k); if (dark < 1.9f) dot(x + 1, y, k);
        }
        if (const float s = dark - 1.36f; s > 0) for (int i = 0; i < 40; ++i) {         // smoke from the wick, two flat tones with holes
            const float u = s - (float)i * 0.02f; if (u <= 0) break;
            const float cy = wick_ - 16 - u * 95, r = 1.2f + u * 9, cx = fx_ + 2 + std::sin(u * 7 + 0.6f) * (3 + u * 12);
            for (int y = std::max(0, (int)(cy - r) - 1); y < std::min(H, (int)(cy + r) + 2); ++y) for (int x = std::max(0, (int)(cx - r) - 1); x < std::min(W, (int)(cx + r) + 2); ++x)
                if (std::hypot((float)x + 0.5f - cx, (float)y + 0.5f - cy) < r && (u <= 0.3f || ((x + y) & 1) == 0) && !(nmask_[(size_t)y * W + x] & 1)) at(x, y) = u < 0.35f ? MOON[1] : MOON[0];
        }
        const int lim = 267 + (int)(clamp((t - 5.15f) / 0.75f) * 106);
        for (int y = 0; y < slogan_.h; ++y) for (int x = 0; x < slogan_.w; ++x) if (slogan_.ix[(size_t)y * slogan_.w + x] && x + slogan_.x < lim) at(x + slogan_.x, y + slogan_.y) = dark < 0.75f ? slogan_.at(y * slogan_.w + x) : dark < 1.1f ? MOON[2] : dark < 1.35f ? MOON[0] : NIGHT;
    }

    // ------------------------------------------------ ULTIMACHIP R
    // ModalModule's UltimaChip is one board with a YM2612, an S-DSP and the sound of the Game Boy; the version for Rusty carries the YM2608 of the
    // PC-98 in the first socket. The logo tells it: the board flies in, the old chip leaves, each chip plays alone, the tube warms up, the name.
    static constexpr float U_DMG = 1.2f, U_FM = 2.8f, U_DSP = 4.4f, U_ALL = 6.0f, U_NAME = 6.8f, U_R = 8.0f, U_END = 12.8f, U_SOLO = 1.6f;
    struct Turn { float yc, ys, pc, ps, x, h, z; P3 operator()(float a, float b, float c) const { const float X = a * yc + c * ys, Z = c * yc - a * ys; return { x + X, h + b * pc + Z * ps, z - b * ps + Z * pc }; } };
    std::vector<uint8_t> ulevel_, uboard_, utrace_, uplate_, uemat_;
    std::vector<float> ustars_;
    Letter uletters_[10]; Pic uemblem_, ucap_[3], utiny_;
    float uex_ = 0, uey_ = 0;
    bool glass_ = false;

    bool prepareUltimaChip() {
        static const char* const names[9] = { "u.ym", "u.old", "u.dsp", "u.dmg", "u.flat", "u.side", "u.pin", "u.r", "u.plate" };
        ulevel_ = part("uc.level").d; uboard_ = part("uc.board").d; utrace_ = part("uc.trace").d; ustars_ = numbers("uc.stars");
        if (uboard_.size() != 300 * 170 || utrace_.size() != uboard_.size() || ulevel_.empty() || ulevel_.size() % 3) return false;
        uplate_.assign(300 * 170 * 4, 1);
        for (const char* n : names) { if (std::string(n) == "u.plate") { tex_.push_back({ 300, 170, uplate_.data() }); texName_.push_back(n); continue; } const Part& p = part(n); if (p.d.empty() || p.w % 4) return false; tex_.push_back({ p.w / 4, p.h, p.d.data() }); texName_.push_back(n); }
        for (int i = 0; i < 10; ++i) { const std::string n = "uc.l" + std::to_string(i); uletters_[i].pic = picture(n); uletters_[i].metal = part(n + ".m").d; if (uletters_[i].pic.ix.empty()) return false; }
        uemblem_ = picture("uc.r"); utiny_ = picture("uc.tiny"); for (int i = 0; i < 3; ++i) ucap_[i] = picture("uc.c" + std::to_string(i));
        const std::vector<float> a = numbers("uc.r.at"); if (a.size() != 2) return false; uex_ = a[0]; uey_ = a[1];
        return !uemblem_.ix.empty();
    }
    float loud(int who, float T) const { const int n = (int)ulevel_.size() / 3, i = std::clamp((int)(T * 60), 0, n - 1); return (float)ulevel_[(size_t)(who * n + i)] / 255; }
    static void glow(u32& c, V3 k) { const auto one = [&](int s, float v) { return (u32)logo_colour::five(std::min(255, (int)(c >> s & 255) + (int)v)) << s; }; c = 0xFF000000u | one(16, k.r) | one(8, k.g) | one(0, k.b); }
    // a box of the board's own space, lit from the upper left and by the tube
    void slab(const Turn& M, float x0, float x1, float y0, float y1, float z0, float z1, const Tex* top, const Tex* side, V3 col, float heat, float order = 0) {
        const auto one = [&](P3 a, P3 b, P3 c, P3 d, P3 n, const Tex* t, float ru) {
            const P3 o = M(0, 0, 0), e = M(n.x, n.h, n.z), p[4] = { M(a.x, a.h, a.z), M(b.x, b.h, b.z), M(c.x, c.h, c.z), M(d.x, d.h, d.z) }; V3 k[4]; const P3 q4[4] = { a, b, c, d };
            const float l = 0.34f + 0.86f * std::max(0.0f, (e.x - o.x) * -0.36f + (e.h - o.h) * 0.74f + (e.z - o.z) * -0.57f);
            for (int i = 0; i < 4; ++i) { const float dx = q4[i].x, dz = q4[i].z - 37, near = heat / (1 + (dx * dx + dz * dz) / 5200) * (n.h > 0 ? 0.55f : std::max(0.0f, 0.25f - 0.6f * (n.x * dx + n.z * dz) / (std::fabs(dx) + std::fabs(dz) + 1))); k[i] = { col.r * (l + near * 0.25f), col.g * (l + near), col.b * (l + near * 1.1f) }; }
            const UV u[4] = { { 0, 0 }, { ru, 0 }, { ru, 1 }, { 0, 1 } }; face(p, u, 4, t, nullptr, 0, order, k);
        };
        one({ x0, y1, z1 }, { x1, y1, z1 }, { x1, y1, z0 }, { x0, y1, z0 }, { 0, 1, 0 }, top, 1);
        one({ x0, y1, z0 }, { x1, y1, z0 }, { x1, y0, z0 }, { x0, y0, z0 }, { 0, 0, -1 }, side, 1);
        one({ x1, y1, z1 }, { x0, y1, z1 }, { x0, y0, z1 }, { x1, y0, z1 }, { 0, 0, 1 }, side, 1);
        one({ x0, y1, z1 }, { x0, y1, z0 }, { x0, y0, z0 }, { x0, y0, z1 }, { -1, 0, 0 }, side, 1);
        one({ x1, y1, z0 }, { x1, y1, z1 }, { x1, y0, z1 }, { x1, y0, z0 }, { 1, 0, 0 }, side, 1);
        one({ x0, y0, z0 }, { x1, y0, z0 }, { x1, y0, z1 }, { x0, y0, z1 }, { 0, -1, 0 }, side, 1);
    }
    void chipOn(const Turn& M, float cx, float cz, float hw, float hd, float y, const char* top, bool four, float heat, float up) {
        const V3 grey{ 1, 1, 1 }; const Tex *pin = tex("u.pin"), *side = tex("u.side"); const int n = (int)(hw / 5.2f), m = (int)(hd / 5.2f);
        for (int i = 0; i < n; ++i) { const float x = cx - hw + 6 + (2 * hw - 12) * (float)i / (float)(n - 1); slab(M, x - 1.3f, x + 1.3f, y, y + 5, cz - hd - 4, cz - hd, pin, pin, grey, heat, 0.02f); slab(M, x - 1.3f, x + 1.3f, y, y + 5, cz + hd, cz + hd + 4, pin, pin, grey, heat, 0.02f); }
        if (four) for (int i = 0; i < m; ++i) { const float z = cz - hd + 6 + (2 * hd - 12) * (float)i / (float)(m - 1); slab(M, cx - hw - 4, cx - hw, y, y + 5, z - 1.3f, z + 1.3f, pin, pin, grey, heat, 0.02f); slab(M, cx + hw, cx + hw + 4, y, y + 5, z - 1.3f, z + 1.3f, pin, pin, grey, heat, 0.02f); }
        paint(up); slab(M, cx - hw, cx + hw, y + 3, y + 13, cz - hd, cz + hd, tex(top), side, grey, heat); paint(up);
    }
    // the tube of the module: a ring of glass laid over what stands behind it, the way the PlayStation adds colours
    void tube(const Turn& M, float heat, float up) {
        static const float ring[9][2] = { { 17, 8 }, { 21, 22 }, { 24, 40 }, { 23, 56 }, { 18, 70 }, { 11, 79 }, { 5, 83 }, { 4, 90 }, { 0, 93 } };
        const Tex* flat = tex("u.flat"); const V3 dark{ 0.42f, 0.44f, 0.52f };
        for (int i = 0; i < 12; ++i) { const float a = 2 * PI * (float)i / 12, b = 2 * PI * (float)(i + 1) / 12, r = 20; const P3 p[4] = { M(r * std::cos(b), 9, 37 + r * std::sin(b)), M(r * std::cos(a), 9, 37 + r * std::sin(a)), M(r * std::cos(a), 0, 37 + r * std::sin(a)), M(r * std::cos(b), 0, 37 + r * std::sin(b)) }; const UV u[4]{}; const float l = 0.5f + 0.5f * std::max(0.0f, -std::cos((a + b) / 2)); const V3 c[4] = { { dark.r * l * 1.5f, dark.g * l * 1.5f, dark.b * l * 1.5f }, { dark.r * l * 1.5f, dark.g * l * 1.5f, dark.b * l * 1.5f }, { dark.r * l, dark.g * l, dark.b * l }, { dark.r * l, dark.g * l, dark.b * l } }; face(p, u, 4, flat, nullptr, 0, 0, c); }
        paint(up);
        const V3 hot = heat < 0.5f ? V3{ 0.35f + 1.5f * heat, 0.28f + 0.75f * heat, 0.28f + 0.2f * heat } : V3{ 1.10f - 0.35f * (heat - 0.5f), 0.655f + 1.1f * (heat - 0.5f), 0.38f + 1.7f * (heat - 0.5f) };
        slab(M, -13, 13, 16, 54, 35.5f, 38.5f, tex("u.flat"), tex("u.r"), hot, 0); paint(up);
        for (int s = -1; s < 2; s += 2) { slab(M, (float)s * 16 - 0.9f, (float)s * 16 + 0.9f, 9, 62, 36, 38, flat, flat, { 0.5f, 0.55f, 0.6f }, 0); } slab(M, -17, 17, 61, 63.5f, 35, 39, flat, flat, { 0.6f, 0.66f, 0.7f }, 0); paint(up);
        glass_ = true;
        for (int j = 0; j < 8; ++j) for (int i = 0; i < 12; ++i) {
            const float a = 2 * PI * (float)i / 12, b = 2 * PI * (float)(i + 1) / 12; const auto at_ = [&](int k, float w) { return M(ring[k][0] * std::cos(w), ring[k][1], 37 + ring[k][0] * std::sin(w)); };
            const P3 p[4] = { at_(j + 1, b), at_(j + 1, a), at_(j, a), at_(j, b) }; const UV u[4]{}; V3 c[4];
            for (int k = 0; k < 4; ++k) { const float w = k == 0 || k == 3 ? b : a; const P3 o = M(0, 0, 0), e = M(std::cos(w), 0, std::sin(w)); const float side = std::fabs(e.x - o.x), hl = std::max(0.0f, 1 - std::fabs(e.x - o.x + 0.55f) * 5) * (e.z < o.z ? 1.0f : 0.0f), g = 0.05f + 0.20f * side * side * side + 0.5f * hl + (j > 4 ? 0.10f : 0.0f); c[k] = { g * 0.55f + 0.03f * heat, g + 0.20f * heat, g * 1.05f + 0.24f * heat }; }
            face(p, u, 4, flat, nullptr, 0, 0, c);
        }
        paint(up); glass_ = false;
    }
    void ellipse(float cx, float cy, float rx, float ry, float thick, V3 k) {
        if (rx < 1 || ry < 1) return;
        for (int y = std::max(0, (int)(cy - ry - thick)); y < std::min(H, (int)(cy + ry + thick) + 1); ++y) for (int x = std::max(0, (int)(cx - rx - thick)); x < std::min(W, (int)(cx + rx + thick) + 1); ++x) {
            const float d = std::fabs(std::hypot(((float)x + 0.5f - cx) / rx, ((float)y + 0.5f - cy) / ry) - 1) * std::min(rx, ry); if (d < thick && (d < thick * 0.45f || ((x + y) & 1))) glow(at(x, y), k);
        }
    }
    void voiceLine(int who, float T, float cy, float amp, float bright) {      // the wave each chip makes, in its own manner: turned phases, a drawn sample, steps of four bits
        if (amp < 0.5f || bright <= 0) return;
        static const V3 colour[3] = { { 255, 150, 40 }, { 150, 110, 255 }, { 70, 220, 80 } }; const V3 c = colour[who];
        const auto f = [&](float x) {
            const float p = x * 0.052f - T * 13; float v;
            if (who == 0) v = std::sin(p + 2.3f * std::sin(p * 2 + T * 2));
            else if (who == 1) { const float s = std::floor(x / 6) * 6 * 0.052f - T * 13; v = 0.62f * std::sin(s * 0.7f) + 0.38f * std::sin(s * 2.3f + 1) * std::sin(s * 0.31f); }
            else { const float s = p * 0.62f / (2 * PI), q_ = s - std::floor(s); v = q_ < 0.25f ? 1.0f : q_ < 0.5f ? -0.2f : -1.0f + std::floor((q_ - 0.5f) * 14) / 7; }
            const float e = std::sin(PI * clamp(x / W)); return cy - v * amp * e;
        };
        float was = f(0); const float dim = bright;
        for (int x = 0; x < W; ++x) {
            const float y = f((float)x + 0.5f), a = std::min(y, was) - 1, b = std::max(y, was) + 1; was = y;
            for (int j = std::max(0, (int)a - 3); j <= std::min(H - 1, (int)b + 3); ++j) { const bool in = (float)j >= a && (float)j <= b, near = (float)j >= a - 1.5f && (float)j <= b + 1.5f; if (!in && !near && ((x + j) & 1)) continue; const float k = dim * (in ? 0.95f : near ? 0.42f : 0.20f); glow(at(x, j), { c.r * k + (in ? 60 * dim : 0), c.g * k + (in ? 60 * dim : 0), c.b * k + (in ? 60 * dim : 0) }); }
        }
    }
    // a flat picture turned about its own upright axis, with a thickness; mx, my: where its middle goes
    void turned(const Pic& p, float mx, float my, float s, float ang, float light) {
        const float c = std::cos(ang), w = std::fabs(c) * s, deep = std::sin(ang) * (c < 0 ? -1.0f : 1.0f) * 7 * s; const int n = std::max(1, (int)std::fabs(deep) + 1);
        const float hw = (float)p.w * w / 2, hh = (float)p.h * s / 2;
        for (int k = n - 1; k >= 0; --k) {
            const float ox = deep * (float)k / (float)n; const int x0 = std::max(0, (int)std::floor(mx + ox - hw + 0.5f)), x1 = std::min(W, std::max(x0 + 1, (int)std::floor(mx + ox + hw + 0.5f))), y0 = std::max(0, (int)std::floor(my - hh + 0.5f)), y1 = std::min(H, (int)std::floor(my + hh + 0.5f));
            for (int y = y0; y < y1; ++y) { const int sy = std::clamp((int)(((float)y + 0.5f - my + hh) / s), 0, p.h - 1); for (int x = x0; x < x1; ++x) {
                const float u = w > 0.02f ? ((float)x + 0.5f - mx - ox) / w + (float)p.w / 2 : (float)p.w / 2; const int sx = std::clamp((int)(c < 0 ? (float)p.w - u : u), 0, p.w - 1); const size_t i = (size_t)sy * p.w + sx; if (!p.ix[i]) continue;
                const u32 a = p.at((int)i); if (k) { at(x, y) = tone(a, 0.42f); continue; }
                const float l = 0.62f + 0.38f * std::fabs(c); at(x, y) = l < 0.98f ? tone(a, l) : a; if (light > 0) glow(at(x, y), { 255 * light, 255 * light, 255 * light });
            } }
        }
    }
    void lay(const Pic& p, float vis, int lim = W) { if (vis > 0) for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w && x + p.x < lim; ++x) if (p.ix[(size_t)y * p.w + x]) at(x + p.x, y + p.y) = tone(p.at(y * p.w + x), vis); }

    void ultimachip(float T) {
        std::fill(px.begin(), px.end(), NIGHT);
        const float in = ease(T / 1.15f), after = ease((T - U_NAME - 0.05f) / 0.75f), first = ease(T / 0.5f);
        // the stars of a shoot-em-up: fast on the way in, almost still for the solos, a leap with the name
        const float run = 1.6f * (1 - std::pow(1 - clamp(T / 1.15f), 2.5f)) + 0.05f * T + 1.5f * (1 - std::pow(1 - clamp((T - U_NAME) / 1.4f), 2.5f)) + 0.10f * std::max(0.0f, T - U_NAME);
        const float speed = 1.6f * 2.5f / 1.15f * std::pow(1 - clamp(T / 1.15f), 1.5f) + 0.05f + (T > U_NAME ? 0.10f + 1.5f * 2.5f / 1.4f * std::pow(1 - clamp((T - U_NAME) / 1.4f), 1.5f) : 0.0f);
        for (size_t i = 0; i + 2 < ustars_.size(); i += 3) {
            float z = ustars_[i + 2] - run; z -= std::floor(z); z = 0.06f + z * 0.94f; const float z2 = z + 0.004f + speed * 0.022f, bx = ustars_[i] * 120, by = ustars_[i + 1] * 80;
            const float xa = 320 + bx / z, ya = 185 + by / z, xb = 320 + bx / z2, yb = 185 + by / z2; const int n = std::clamp((int)std::max(std::fabs(xa - xb), std::fabs(ya - yb)), 1, 70), b = std::clamp((int)((1 - z) * 5 * first), 0, 4);
            static constexpr u32 far[5] = { logo_colour::q(20, 28, 56), logo_colour::q(36, 58, 98), logo_colour::q(70, 112, 156), logo_colour::q(130, 180, 208), logo_colour::q(222, 240, 246) };
            for (int k = 0; k < n; ++k) dot((int)(xa + (xb - xa) * (float)k / (float)n), (int)(ya + (yb - ya) * (float)k / (float)n), far[std::max(0, b - 2 * k / n)]);
        }
        // the board
        const auto kick = [&](float at_, float how) { const float s = T - at_; return s < 0 || s > 0.5f ? 0.0f : how * std::exp(-s * 9) * std::cos(s * 34); };
        const float spin = -3.4f * std::pow(1 - clamp(T / 1.15f), 2.0f), look_ = along(T, { { 1.15f, 0.42f }, { 2.45f, 0.30f }, { 3.0f, 0.04f }, { 4.0f, -0.08f }, { 4.7f, -0.44f }, { 5.8f, -0.32f }, { 6.5f, 0.0f } });
        const float yaw = spin + look_ + after * 0.30f * std::sin((T - U_NAME) * 0.9f), tilt = (0.92f + 0.10f * std::sin(T * 0.8f)) * (1 - after) + after * (0.66f + 0.05f * std::sin(T * 1.3f)), dep = 3000 * std::pow(1 - clamp(T / 1.15f), 2.2f) + 330 + 125 * after - 34 * ease((T - U_ALL) / 0.8f) * (1 - after);
        const float mid_ = 196 + 26 * after + kick(U_DMG, 4) + kick(U_FM, 7) + kick(U_DSP, 5) + kick(U_NAME, 9) + (T > U_ALL && T < U_NAME ? (T - U_ALL) * 2.5f * std::sin(T * 90) : 0.0f);
        const Turn M{ std::cos(yaw), std::sin(yaw), std::cos(tilt), std::sin(tilt), -170 * std::pow(1 - clamp(T / 1.15f), 2.0f) * dep / 330, (float)EYE - (mid_ - HZ) * dep / FOV, dep };
        const float up = in < 1 ? ease(T / 0.7f) : 1.0f; look(0, 0);
        const float on[3] = { T > U_FM ? loud(0, T) : 0.0f, T > U_DSP ? loud(1, T) : 0.0f, T > U_DMG ? loud(2, T) : 0.0f };
        const float heat = clamp(0.10f * ease((T - 1.0f) / 1.0f) + 0.28f * ease((T - U_FM) / 3.0f) + 0.62f * ease((T - U_ALL) / 0.8f)) * (T > U_NAME ? 0.72f + 0.28f * std::max({ on[0], on[1], on[2] }) : 1.0f);
        // the waves run behind the board: the one that plays alone is large
        for (int i = 0; i < 3; ++i) {
            static const float from[3] = { U_FM, U_DSP, U_DMG }; static const int slot[3] = { 0, -1, 1 };
            const float solo = T >= from[i] && T < from[i] + U_SOLO ? 1.0f : 0.0f, all = T >= U_ALL ? ease((T - U_ALL) / 0.15f) : 0.0f;
            voiceLine(i, T, solo > 0 ? 200.0f : 200 + 26 * after + (float)slot[i] * (34 - 8 * after), (solo > 0 ? 118.0f : 58 - 28 * after) * on[i], std::max(solo, all) * (0.95f - 0.35f * after));
        }
        static constexpr V3 base[7] = { { 14, 40, 46 }, { 10, 62, 66 }, { 14, 74, 78 }, { 24, 104, 104 }, { 232, 178, 72 }, { 196, 226, 222 }, { 50, 132, 130 } }, live[4] = { { 0, 0, 0 }, { 255, 170, 60 }, { 180, 140, 255 }, { 110, 240, 110 } };
        for (size_t i = 0; i < uboard_.size(); ++i) {
            V3 c = base[uboard_[i]]; const uint8_t t = utrace_[i], *old = &uplate_[i * 4]; (void)old;
            if (t) { const int who = t >> 6; const float l = on[who - 1], ph = (float)(t & 63) * 0.10f - T * 5, w = ph - std::floor(ph), k = l * (w < 0.35f ? 1.0f : 0.42f); c = { c.r + (live[who].r - c.r) * k, c.g + (live[who].g - c.g) * k, c.b + (live[who].b - c.b) * k }; }
            uplate_[i * 4] = (uint8_t)c.r; uplate_[i * 4 + 1] = (uint8_t)c.g; uplate_[i * 4 + 2] = (uint8_t)c.b;
        }
        const Tex *plate = tex("u.plate"), *flat = tex("u.flat");
        slab(M, -150, 150, -7, -0.5f, -85, 85, flat, flat, { 0.10f, 0.42f, 0.42f }, heat); paint(up);
        for (int j = 0; j < 5; ++j) for (int i = 0; i < 8; ++i) {
            const float xa = -150 + 37.5f * (float)i, xb = xa + 37.5f, za = 85 - 34 * (float)j, zb = za - 34; const P3 p[4] = { M(xa, 0, za), M(xb, 0, za), M(xb, 0, zb), M(xa, 0, zb) }; const UV u[4] = { { (float)i / 8, (float)j / 5 }, { (float)(i + 1) / 8 - 1e-4f, (float)j / 5 }, { (float)(i + 1) / 8 - 1e-4f, (float)(j + 1) / 5 - 1e-4f }, { (float)i / 8, (float)(j + 1) / 5 - 1e-4f } };
            V3 c[4]; const float cx_[4] = { xa, xb, xb, xa }, cz_[4] = { za, za, zb, zb }; for (int k = 0; k < 4; ++k) { const float dz = cz_[k] - 37, n = heat * 0.9f / (1 + (cx_[k] * cx_[k] + dz * dz) / 3600), l = 0.92f + 0.16f * (cz_[k] / 85) - 0.12f * (cx_[k] / 150); c[k] = { l + n * 0.35f, l + n, l + n }; }
            face(p, u, 4, plate, nullptr, 0, 0, c);
        }
        paint(up);
        const auto drop = [&](float at_) { const float s = at_ - T; return s <= 0 ? 0.0f : 900 * s * s + 260 * s; };      // a chip falls from above, faster and faster
        const auto socket = [&](float cx, float cz, float hw, float hd) { slab(M, cx - hw, cx + hw, 0, 3, cz - hd, cz + hd, flat, flat, { 0.16f, 0.17f, 0.21f }, heat); paint(up); };
        const Tex* gold = tex("u.side"); for (int s = -1; s < 2; s += 2) for (int k = 0; k < 2; ++k) slab(M, (float)s * 138 - 5, (float)s * 138 + 5, 0, 13, 62 - 18 * (float)k - 5, 62 - 18 * (float)k + 5, flat, gold, { 0.9f, 0.62f, 0.30f }, heat); paint(up);
        socket(-92, 33, 30, 30); socket(92, 33, 27, 27); socket(0, -48, 74, 20);
        const auto fly = [&](float at_, float turn) { Turn R = M; const float s = std::max(0.0f, at_ - T), a = turn * s; const float c = std::cos(a), n = std::sin(a); R.yc = M.yc * c - M.ys * n; R.ys = M.ys * c + M.yc * n; return R; };
        (void)fly;
        if (T > U_DSP - 0.42f) chipOn(M, -92, 33, 31, 31, 3 + drop(U_DSP), "u.dsp", true, heat, up);
        if (T > U_DMG - 0.42f) chipOn(M, 92, 33, 28, 28, 3 + drop(U_DMG), "u.dmg", true, heat, up);
        tube(M, heat, up);
        if (const float s = T - U_FM + 0.62f; s < 0.60f) { // the YM2612 leaves its socket for the YM2608 of the PC-98
            Turn R = M; const float l = std::max(0.0f, s), y = 3 + 60 * l + 1500 * l * l * l; const float a = l * l * 9, c = std::cos(a), n = std::sin(a); R.yc = M.yc * c - M.ys * n; R.ys = M.ys * c + M.yc * n;
            const P3 at0 = M(0, 0, -48), at1 = R(0, 0, -48); R.x += at0.x - at1.x - 700 * l * l; R.h += at0.h - at1.h; R.z += at0.z - at1.z - 120 * l; chipOn(R, 0, -48, 55, 22, y, "u.old", false, heat, up);
        }
        if (T > U_FM - 0.42f) chipOn(M, 0, -48, 75, 22, 3 + drop(U_FM), "u.ym", false, heat, up);
        // where the light of the tube is on the screen
        const P3 tp = M(0, 42, 37); const float tx = W / 2 + tp.x / (tp.z / FOV), ty = HZ + ((float)EYE - tp.h) / (tp.z / FOV);
        for (const auto& l : { std::array<float, 4>{ U_DMG, 92, 33, 2 }, std::array<float, 4>{ U_FM, 0, -48, 0 }, std::array<float, 4>{ U_DSP, -92, 33, 1 } }) if (const float s = T - l[0]; s > 0 && s < 0.35f) {      // a ring runs over the board where a chip lands
            const P3 p = M(l[1], 0, l[2]); const float d = p.z / FOV, k = 1 - s / 0.35f; const V3 c = live[(int)l[3] + 1]; ellipse(W / 2 + p.x / d, HZ + ((float)EYE - p.h) / d, 60 + 420 * s, (60 + 420 * s) * 0.62f, 3 + 3 * k, { c.r * k, c.g * k, c.b * k });
        }
        if (T > U_ALL && T < U_NAME) { const float s = (T - U_ALL) / 0.8f; for (int k = 0; k < 3; ++k) { const float a = 1 - std::fmod(s * 3 + (float)k / 3, 1.0f); ellipse(tx, ty, 20 + 210 * a, 14 + 150 * a, 2, { 20 * s * (1 - a) * 3, 90 * s * (1 - a) * 2, 100 * s * (1 - a) * 2 }); } }     // the tube draws the light in
        if (T >= U_NAME) for (int k = 0; k < 2; ++k) if (const float s = (T - U_NAME) - 0.10f * (float)k; s > 0 && s < 0.8f) { const float a = 1 - s / 0.8f, r = 30 + 760 * s; ellipse(tx, ty, r, r * 0.42f, 3 + 10 * a, { 90 * a, 230 * a, 240 * a }); }
        // the name flies out of the tube, letter by letter
        for (int i = 0; i < 10; ++i) {
            const float land_ = U_NAME + 0.22f + 0.058f * (float)i, go = land_ - 0.24f, p = clamp((T - go) / 0.24f); if (T < go) continue;
            const Pic& l = uletters_[i].pic; const float e = 1 - (1 - p) * (1 - p), ex = (float)l.x + (float)l.w / 2, ey = (float)l.y + (float)l.h / 2, s = 0.12f + 0.88f * e, hit = T - land_;
            if (p < 1) { turned(l, tx + (ex - tx) * e, ty + (ey - ty) * e - 34 * std::sin(PI * p), s, (1 - e) * 7.5f, 0.35f * (1 - p)); continue; }
            const float w = hit < 0.16f ? 0.55f * (1 - hit / 0.16f) : 0.0f, wave = T > U_END ? std::sin(clamp((T - U_END - 0.03f * (float)i) / 0.30f) * PI) : 0.0f;
            turned(l, ex, ey - 9 * wave, 1, wave * 0.5f, w);
        }
        if (T > U_R - 0.30f) {                             // the R of Rusty strikes last
            const float p = clamp((T - U_R + 0.30f) / 0.30f), s = 1 + 3.2f * (1 - p) * (1 - p), hit = T - U_R; const bool end = T > U_END;
            turned(uemblem_, uex_ + 60 * (1 - p), uey_ - 40 * (1 - p), s, (1 - p) * 9 + (end ? 2 * PI * ease((T - U_END) / 0.7f) : 0.0f), hit < 0 ? 0.0f : hit < 0.2f ? 0.7f * (1 - hit / 0.2f) : 0.0f);
            if (hit > 0 && hit < 0.45f) { const float a = 1 - hit / 0.45f; ellipse(uex_, uey_, 40 + 420 * hit, 40 + 300 * hit, 2 + 5 * a, { 240 * a, 90 * a, 60 * a }); }
        }
        for (const float g0 : { U_R + 0.55f, 10.8f, U_END + 0.3f }) if (T > g0 && T < g0 + 0.6f) {      // a gleam runs over the metal
            const float gx = -20 + (T - g0) / 0.6f * 620;
            for (int i = 0; i < 10; ++i) { const Pic& l = uletters_[i].pic; const std::vector<uint8_t>& m = uletters_[i].metal; for (int y = 0; y < l.h; ++y) for (int x = 0; x < l.w; ++x) if (m[(size_t)y * l.w + x]) { const float e = std::fabs((float)(x + l.x) + (float)y * 0.6f - gx); if (e < 9) glow(at(x + l.x, y + l.y), e < 4 ? V3{ 150, 150, 150 } : V3{ 60, 66, 70 }); } }
        }
        // what plays now, in words; under the name the three chips with their lights
        for (int i = 0; i < 3; ++i) { static const float from[3] = { U_FM, U_DSP, U_DMG }; if (T > from[i] && T < from[i] + U_SOLO) lay(ucap_[i], 1 - ease((T - from[i] - U_SOLO + 0.14f) / 0.14f), ucap_[i].x + (int)((float)(ucap_[i].w + 8) * clamp((T - from[i]) / 0.18f))); }
        const float say = ease((T - U_R) / 0.35f); lay(utiny_, say);
        if (say > 0) for (int i = 0; i < 3; ++i) {
            static const int who[3] = { 1, 0, 2 }, cx[3] = { 140, 320, 500 }; const V3 c = live[who[i] + 1]; const int lit = (int)(loud(who[i], T) * 16.5f);
            for (int k = 0; k < 16; ++k) for (int y = 339; y < 346; ++y) for (int x = 0; x < 6; ++x) { const float b = (k < lit ? 1.0f : 0.20f) * (y == 339 ? 1.0f : 0.82f) * say; at(cx[i] - 64 + k * 8 + x, y) = tone(logo_colour::q((int)(k > 13 && k < lit ? 255 * say : c.r * b), (int)(c.g * b), (int)(c.b * b)), 1); }
        }
        if (const float s = T - U_NAME; s >= 0 && s < 0.26f) { const float k = std::floor((1 - s / 0.26f) * 7) / 7 * 230; for (u32& c : px) glow(c, { k * 0.8f, k, k }); }     // the flash, seven steps
        lower(1 - ease((T - 14.1f) / 1.1f));
    }
};
