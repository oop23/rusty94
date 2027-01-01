// Map 20, West with the console effects: how the last form of the Marquis comes. Under a full moon he hangs over the floor and draws
// in what he took from the girls; the moon burns out, the night turns red, and only then the giant climbs out of the depth.
// 1993 has none of it: the PC-98 difficulty, the Eastern edition and the game without effects begin with the giant at once.
#pragma once
#include "giant_show.h"

struct Eclipse {
    static constexpr float kArm = 1.3f, kBurn = 1.9f, kTotal = 6.0f, kFall = 7.0f, kEnd = 7.7f;   // the arm goes up, the moon catches fire, the last bead, he falls into the floor, over
    static constexpr int kSteps = 16, kCels = 42;
    float t = 0.0f;
    bool done = false, aloft = false; float wait = 0.0f;      // aloft: he comes from the hall and hangs in the air already; wait: he watches the hall go to pieces
    struct Soul { float a, r, y, dir, u, life; int ink; bool moon; };
    std::vector<Soul> souls;
    float next = 0.0f;
    float moonX = 440.0f, moonY = 120.0f;        // where the backdrop drew it, in dots of the screen

    float calm = -1.0f;                          // after his end: seconds since the sky began to calm down; -1 before that
    std::vector<Soul> freed;                     // what he took goes home
    static constexpr float kMoon0 = 1.0f, kMoon1 = 4.3f;                       // the shadow leaves the moon

    // the palette of a plane of the backdrop: 0 moonlit, kSteps red. The rim of the black sun lights up last, all at once
    int step(int layer) const {
        static const float from[9] = { 3.0f, 5.55f, 5.55f, 2.7f, 3.1f, 3.5f, 3.4f, 3.3f, 3.0f }, to[9] = { 5.7f, 6.15f, 6.15f, 5.2f, 5.6f, 5.9f, 5.8f, 5.7f, 5.6f };
        const int l = std::clamp(layer, 0, 8);
        if (calm >= 0.0f) {                      // the way back, slower: the rim of the black sun first, the clouds last
            static const float off[9] = { 0.7f, 0.2f, 0.2f, 0.9f, 1.2f, 1.0f, 1.1f, 1.1f, 0.8f };
            return kSteps - (int)(GiantShow::smooth((calm - off[l]) / (l == 1 || l == 2 ? 2.2f : 3.2f)) * kSteps + 0.001f);
        }
        if (done) return kSteps;
        return (int)(GiantShow::smooth((t - from[l]) / (to[l] - from[l])) * kSteps + 0.001f);
    }
    int cel() const { return t < kBurn ? 0 : t >= kTotal ? -1 : 1 + (int)((t - kBurn) / (kTotal - kBurn) * (kCels - 2)); }
    float power() const { return done ? 1.0f : GiantShow::smooth((t - kBurn) / (kTotal - kBurn)); }

    void update(float dt) {
        t += dt; next -= dt;
        while (next <= 0.0f && t > kArm + 0.35f && t < kTotal - 0.5f) {
            const bool moon = t > kBurn + 0.8f && std::rand() % 3 == 0;
            souls.push_back({ GiantShow::rnd(0.0f, 6.2832f), GiantShow::rnd(330.0f, 520.0f), GiantShow::rnd(-150.0f, 170.0f), std::rand() % 4 ? 1.0f : -1.0f, 0.0f, GiantShow::rnd(1.2f, 1.9f), std::rand() % 6, moon });
            next += 0.13f - 0.075f * power();
        }
        if (next < 0.0f) next = 0.0f;
        for (Soul& s : souls) s.u += dt / s.life;
        souls.erase(std::remove_if(souls.begin(), souls.end(), [](const Soul& s) { return s.u >= 1.2f; }), souls.end());
    }

    void updateCalm(float dt) {
        calm += dt; next -= dt;
        while (next <= 0.0f && calm < 3.4f) {
            freed.push_back({ GiantShow::rnd(0.0f, 6.2832f), GiantShow::rnd(90.0f, 330.0f), GiantShow::rnd(330.0f, 560.0f), std::rand() % 2 ? 1.0f : -1.0f, 0.0f, GiantShow::rnd(2.4f, 3.6f), std::rand() % 6, false });
            next += 0.11f + 0.05f * calm;
        }
        if (next < 0.0f) next = 0.0f;
        for (Soul& s : freed) s.u += dt / s.life;
        freed.erase(std::remove_if(freed.begin(), freed.end(), [](const Soul& s) { return s.u >= 1.25f; }), freed.end());
    }

    // The black disc slides off the moon: a shadow with a curved edge, as the sun lights a ball, from the upper right to the lower
    // left, worked out dot by dot; `div`: lines of the picture to a row of the screen
    void drawShadow(SDL_Renderer* r, int x0, int y0, int div, bool tall) const {
        const float f = -1.75f + 3.5f * GiantShow::smooth((calm - kMoon0) / (kMoon1 - kMoon0)), cs = std::cos(f), sn = std::sin(f);
        if (f >= 1.74f) return;
        static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
        const int line = tall ? 1 : div; const GiantShow::Pen pen(r, tall);                         // `tall`: the target has every line of the picture
        if (tall) y0 *= div;
        SDL_Rect run[1400]; int n = 0;
        for (int j = 0; j < 120 / line; ++j) {
            const float y = ((j + 0.5f) * line - 60.0f) * 1.2f / 64.0f;
            if (y * y >= 1.0f) continue;
            const float w = std::sqrt(1.0f - y * y);
            int from = -1;
            for (int i = 0; i <= 144; ++i) {
                const float x = (i + 0.5f - 72.0f) / 64.0f;
                bool dark = false;
                if (i < 144 && std::fabs(x) < w) {
                    const float s = x * 0.68f - y * 0.73f, z = std::sqrt(std::max(0.0f, 1.0f - x * x - y * y));
                    dark = -s * cs - z * sn > -0.16f + 0.32f * (bayer[j & 3][i & 3] + 0.5f) / 16.0f;
                }
                if (dark && from < 0) from = i;
                if (!dark && from >= 0) { if (n < 1400) run[n++] = { x0 + from, y0 + j, i - from, 1 }; from = -1; }
            }
        }
        SDL_SetRenderDrawColor(r, 8, 0, 8, 255);
        if (n) SDL_RenderFillRects(r, run, n);
    }

    void drawFreed(const GiantShow::Pen& pen, float cx, float cy, bool few) const {
        static const uint8_t ink[6][3] = { { 255, 173, 198 }, { 140, 206, 255 }, { 255, 222, 123 }, { 239, 247, 255 }, { 156, 239, 189 }, { 206, 165, 255 } };
        const int tail = few ? 6 : 12; const float gap = few ? 0.026f : 0.013f;
        auto at = [&](const Soul& s, float u) {
            u = std::clamp(u, 0.0f, 1.0f); const float a = s.a + s.dir * 3.4f * u, r = 12.0f + s.r * u * (1.4f - 0.4f * u), f = 620.0f / (620.0f - std::sin(a) * r * 0.6f);
            return GiantShow::P2{ cx + std::cos(a) * r * f, cy - s.y * u * u * (0.7f + 0.3f * u) + std::sin(a) * r * 0.22f };
        };
        for (const Soul& s : freed) {
            GiantShow::P2 a = at(s, s.u - tail * gap);
            const float out = 1.0f - std::clamp((s.u - 0.75f) / 0.25f, 0.0f, 1.0f);             // it goes out among the stars, in steps
            for (int k = tail - 1; k >= 0; --k) {
                const float u = s.u - k * gap; const GiantShow::P2 b = at(s, u);
                if (u > 0.0f && u - gap < 1.0f) {
                    const float l = (0.24f + 0.19f * (4 - k * 5 / tail)) * (0.3f + 0.7f * std::ceil(out * 4.0f) / 4.0f);
                    const uint8_t c[3] = { (uint8_t)((int)(ink[s.ink][0] * l) & 0xF8), (uint8_t)((int)(ink[s.ink][1] * l) & 0xF8), (uint8_t)((int)(ink[s.ink][2] * l) & 0xF8) };
                    pen.colour(c); pen.thick(a.x, a.y, b.x, b.y, k < tail / 3 ? 1 : 0);
                }
                a = b;
            }
            if (s.u < 1.0f) {
                static const uint8_t lit[3] = { 255, 247, 231 }; pen.colour(lit);
                const float l = (3.0f + 2.0f * std::sin(s.u * 40.0f + s.a)) * (0.4f + 0.6f * out);
                pen.line(a.x - l, a.y, a.x + l, a.y); pen.line(a.x, a.y - l, a.x, a.y + l);
            }
        }
    }

    // a light on its way: round him in space and inwards, or down from the burning moon
    GiantShow::V3 place(const Soul& s, float u, float cx, float cy) const {
        u = std::clamp(u, 0.0f, 1.0f);
        const float in = 1.0f - u * u * (1.6f - 0.6f * u);
        if (s.moon) {
            const float side = std::sin(u * 3.1416f) * (std::cos(s.a) * 120.0f), v = 1.0f - in;
            return { moonX + std::cos(s.a) * 50.0f * in + (cx - moonX) * v + side, moonY + std::sin(s.a) * 50.0f * in + (cy - moonY) * v - std::fabs(side) * 0.4f, 20.0f };
        }
        const float a = s.a + s.dir * (1.2f * u + 4.6f * u * u * u), r = s.r * in, z = std::sin(a) * r * 0.75f, f = 620.0f / (620.0f - z);
        return { cx + std::cos(a) * r * f, cy + (s.y * in + 14.0f * std::sin(u * 9.0f + s.a) * in) * f, z };
    }

    void drawSouls(const GiantShow::Pen& pen, float cx, float cy, bool front, bool few) const {
        // rose, sky, gold, white, mint, lilac: what was theirs; it ends in his red
        static const uint8_t ink[6][3] = { { 255, 173, 198 }, { 140, 206, 255 }, { 255, 222, 123 }, { 239, 247, 255 }, { 156, 239, 189 }, { 206, 165, 255 } };
        static const uint8_t hot[3] = { 255, 198, 90 }, red[3] = { 206, 41, 57 };
        const int tail = few ? 5 : 10; const float gap = few ? 0.036f : 0.018f;
        for (const Soul& s : souls) {
            const uint8_t* own = s.moon ? hot : ink[s.ink];
            GiantShow::V3 a = place(s, s.u - tail * gap, cx, cy);
            for (int k = tail - 1; k >= 0; --k) {
                const float u = s.u - k * gap;
                const GiantShow::V3 b = place(s, u, cx, cy);
                if (u > 0.0f && u - gap < 1.0f && (b.z > 0.0f) == front) {
                    const float near = std::clamp((u - 0.45f) / 0.5f, 0.0f, 1.0f); const int q = 4 - k * 5 / tail;      // the tail in five steps, no blending
                    uint8_t c[3];
                    for (int i = 0; i < 3; ++i) c[i] = (uint8_t)((int)((own[i] + (red[i] - own[i]) * near) * (0.24f + 0.19f * q)) & 0xF8);
                    pen.colour(c);
                    pen.thick(a.x, a.y, b.x, b.y, k < tail / 4 ? 2 : k < tail * 2 / 3 ? 1 : 0);
                }
                a = b;
            }
            if (s.u < 1.0f && (a.z > 0.0f) == front) {       // its head: a small star
                static const uint8_t lit[3] = { 255, 247, 231 }; pen.colour(lit);
                const float l = 3.0f + 2.0f * std::sin(s.u * 30.0f + s.a);
                pen.line(a.x - l, a.y, a.x + l, a.y); pen.line(a.x, a.y - l, a.x, a.y + l);
            }
        }
    }
};
