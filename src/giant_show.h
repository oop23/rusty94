// Map 20, the last boss with the console effects (West): what a cartridge with a vector chip would have added in 1995.
// Wire figures in 3D (his spectre, the crystals of the beam), a camera that jolts and rolls, glass that cracks under his hands.
// The rules of 1993 do not know about any of it; only the scene of his fury holds them, and only off the PC-98 difficulty.
#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

struct GiantShow {
    struct V3 { float x, y, z; };
    struct P2 { float x, y; };
    static constexpr float kFury = 3.0f, kFury2 = 4.6f, kCalm = 8.3f, kDeath = 14.8f, kShatter = 5.4f, kSmash = 1.55f, kLetGo = 2.25f;      // length of the scene, the sky calms down, the end, he breaks, the blow on the glass, the hands go

    float t = 0.0f;                 // time of the fight
    float fury = -1.0f;             // -1: none
    int level = 0;                  // 0 calm, 1 and 2: after a third and two thirds of his strength
    float depth = 1.0f, depthTo = 1.0f, kick = 0.0f;                           // how near he is (1: as in 1993)
    float zoom = 1.0f, roll = 0.0f, vRoll = 0.0f, vZoom = 0.0f;                // the camera: a spring
    struct Crack { std::vector<P2> p; float from; };
    std::vector<Crack> cracks;
    struct Rock { float x, y, vx, vy, z, vz, a, va; int tile; };
    std::vector<Rock> rocks;
    struct Shard { float x, y, vx, vy, a, va, r; };
    std::vector<Shard> shards;
    float glass = -1.0f;            // time since the blow
    float furyLen() const { return level == 2 ? kFury2 : kFury; }
    // ---- the second half of the fight: wings, storm, eyes
    float wings = 0.0f, heal = 0.0f, heat = 0.0f, blink = -1.0f, nextBlink = 2.0f, lookX = 0.0f, storm = -1.0f, nextStorm = 2.0f;
    std::vector<P2> bolt;
    P2 eyeWas[2][6]{}; float eyeStep = 0.0f;
    // ---- the attacks of the West edition (0 bat, 1 ball of fire, 2 pillar of fire, 3 flame on the floor); one step a tick like everything of 1993
    struct Fiend { int kind; float x, y, px, py, vx, vy; int t; bool alive; };
    std::vector<Fiend> fiends;
    int act = 0, last = 0, from = 1;            // which attack this round of 0x80 ticks brings (0: one of 1993), the one before, side the look starts from
    float beamX = 0.0f, beamPX = 0.0f; int beam = 0;                           // the look: 0 none, 1 a warning, 2 it burns
    // ---- his end
    float death = -1.0f; bool gone = false; float armOff[2] = { -1.0f, -1.0f }; float nextBang = 0.5f;
    struct Rift { std::vector<P2> p; float from; };                            // cracks of light, in dots of his body
    std::vector<Rift> rifts;
    struct Chunk { float x, y, vx, vy, a, va, z, vz; int ty, col, half; };
    std::vector<Chunk> chunks;
    struct Ball { float x, y, vx, vy, a, va; int part; bool flip; };       // a piece of an arm
    std::vector<Ball> balls;
    bool dying() const { return death >= 0.0f; }
    // the eyes that are still open: ribs, crown, side heads, his own
    bool eyeOut(int pair) const { static const float at[4] = { 1.3f, 2.1f, 3.2f, 4.9f }; return death >= at[pair]; }

    static float smooth(float u) { u = std::clamp(u, 0.0f, 1.0f); return u * u * (3.0f - 2.0f * u); }
    static float rnd(float a, float b) { return a + (b - a) * (float)(std::rand() % 1001) * 0.001f; }
    bool on() const { return fury >= 0.0f; }
    // which hands take part: the right one alone the first time, then both; how far each is on its way to the glass
    float hand(int k) const {
        if (!on() || (level == 1 && k == 0)) return 0.0f;
        if (fury < kSmash) { const float u = std::clamp((fury - kSmash + 0.42f) / 0.42f, 0.0f, 1.0f); return u * u; }
        return 1.0f - smooth((fury - kLetGo) / 0.55f);
    }

    void punch(float dZoom, float dRoll) { vZoom += dZoom; vRoll += dRoll; }

    void smash(float x, float y) {   // the glass of the screen gives way round the point x, y
        for (int k = 0, n = 13; k < n; ++k) {
            Crack c; float an = (k + rnd(-0.3f, 0.3f)) * 6.2832f / n, r = 6.0f, far = rnd(90.0f, 290.0f); c.from = 0.0f;
            c.p.push_back({ x + std::cos(an) * 5, y + std::sin(an) * 5 });
            while (r < far) { r += rnd(12.0f, 34.0f); an += rnd(-0.16f, 0.16f); c.p.push_back({ x + std::cos(an) * r, y + std::sin(an) * r }); }
            cracks.push_back(c);
        }
        for (int ring = 0; ring < 3; ++ring) {
            const float r = 20.0f + 30.0f * ring;
            for (int k = 0; k < 13; ++k) if (rnd(0, 1) > 0.25f + 0.15f * ring) {
                const float a = k * 0.4833f, b = a + 0.4833f; Crack c; c.from = 0.03f + 0.03f * ring;
                c.p = { { x + std::cos(a) * r * rnd(0.85f, 1.1f), y + std::sin(a) * r * rnd(0.85f, 1.1f) }, { x + std::cos(b) * r, y + std::sin(b) * r } };
                cracks.push_back(c);
            }
        }
    }

    void rubble(float x, float y, int n, int tile) {
        for (int k = 0; k < n; ++k) rocks.push_back({ x + rnd(-50, 50), y, rnd(-110, 110), rnd(-330, -150), 1.0f, rnd(0.8f, 3.2f), rnd(0, 360), rnd(-420, 420), tile });
    }

    void update(float dt) {
        t += dt;
        if (glass >= 0.0f) glass += dt;
        nextBlink -= dt;
        if (blink >= 0.0f) { blink += dt / 0.22f; if (blink > 1.0f) blink = -1.0f; }
        else if (nextBlink < 0.0f) { blink = 0.0f; nextBlink = rnd(1.6f, 5.0f); }
        if (storm >= 0.0f) { storm += dt; if (storm > 0.30f) storm = -1.0f; }
        const float slow = death >= kShatter && death < kShatter + 0.55f ? 0.22f : 1.0f;       // the moment he breaks hangs in the air
        for (Chunk& c : chunks) { const float h = dt * slow; c.x += c.vx * h * c.z; c.y += c.vy * h * c.z; c.vy += 520.0f * h; c.z = std::max(0.2f, c.z + c.vz * h); c.a += c.va * h; }
        chunks.erase(std::remove_if(chunks.begin(), chunks.end(), [](const Chunk& c) { return c.y > 620.0f; }), chunks.end());
        for (Ball& b : balls) { b.x += b.vx * dt; b.y += b.vy * dt; b.vy += 900.0f * dt; b.a += b.va * dt; }
        balls.erase(std::remove_if(balls.begin(), balls.end(), [](const Ball& b) { return b.y > 620.0f; }), balls.end());
        depth += (depthTo + kick - depth) * std::min(1.0f, dt * (depthTo > depth ? 7.0f : 3.2f));
        kick += -kick * std::min(1.0f, dt * 5.0f);
        for (float h = dt; h > 0.0f; h -= 0.008f) {      // two springs: out of the knock and back
            const float s = std::min(h, 0.008f);
            vZoom += (-(zoom - 1.0f) * 420.0f - vZoom * 17.0f) * s; zoom += vZoom * s;
            vRoll += (-roll * 380.0f - vRoll * 13.0f) * s; roll += vRoll * s;
        }
        zoom = std::clamp(zoom, 1.0f, 1.35f); roll = std::clamp(roll, -5.0f, 5.0f);
        if (std::fabs(roll) < 0.04f && std::fabs(vRoll) < 0.6f) roll = 0.0f;
        if (zoom < 1.002f && std::fabs(vZoom) < 0.05f) zoom = 1.0f;
        for (Rock& r : rocks) { r.x += r.vx * dt * r.z; r.y += r.vy * dt; r.vy += 620.0f * dt; r.z += r.vz * dt; r.a += r.va * dt; }
        rocks.erase(std::remove_if(rocks.begin(), rocks.end(), [](const Rock& r) { return r.y > 520.0f; }), rocks.end());
        for (Shard& s : shards) { s.x += s.vx * dt; s.y += s.vy * dt; s.vy += 900.0f * dt; s.a += s.va * dt; }
        shards.erase(std::remove_if(shards.begin(), shards.end(), [](const Shard& s) { return s.y > 560.0f; }), shards.end());
    }

    void letGlassFall() {
        for (const Crack& c : cracks) for (size_t i = 0; i < c.p.size(); i += 2)
            shards.push_back({ c.p[i].x, c.p[i].y, rnd(-70, 70), rnd(-120, 60), rnd(0, 6.28f), rnd(-7, 7), rnd(4, 15) });
        cracks.clear();
    }

    // ---- lines. Square dots: y counts two to a unit of the game; `tall`: the target has them, else every second line is all there is
    struct Pen {
        SDL_Renderer* r; bool tall; float sx = 1.0f, sy = 1.0f;
        Pen(SDL_Renderer* rr, bool t) : r(rr), tall(t) { SDL_RenderGetScale(r, &sx, &sy); if (tall) SDL_RenderSetScale(r, 1.0f, 1.0f); }
        ~Pen() { if (tall) SDL_RenderSetScale(r, sx, sy); }
        void colour(const uint8_t* c) const { SDL_SetRenderDrawColor(r, c[0], c[1], c[2], 255); }
        void line(float x0, float y0, float x1, float y1) const {
            const float k = tall ? 1.0f : 0.5f;
            // only what can be seen: the big figures reach far beyond the picture
            y0 *= k; y1 *= k;
            float u0 = 0.0f, u1 = 1.0f; const float dx = x1 - x0, dy = y1 - y0;
            const float p[4] = { -dx, dx, -dy, dy }, q[4] = { x0 + 8.0f, 892.0f - x0, y0 + 8.0f, 992.0f - y0 };
            for (int i = 0; i < 4; ++i) {
                if (std::fabs(p[i]) < 1e-4f) { if (q[i] < 0.0f) return; continue; }
                const float u = q[i] / p[i];
                if (p[i] < 0.0f) u0 = std::max(u0, u); else u1 = std::min(u1, u);
            }
            if (u0 > u1) return;
            const int ax = (int)std::lround(x0 + dx * u0), ay = (int)std::lround(y0 + dy * u0), bx = (int)std::lround(x0 + dx * u1), by = (int)std::lround(y0 + dy * u1);
            if (ay == by || ax == bx) { const SDL_Rect q{ std::min(ax, bx), std::min(ay, by), std::abs(ax - bx) + 1, std::abs(ay - by) + 1 }; SDL_RenderFillRect(r, &q); }
            else SDL_RenderDrawLine(r, ax, ay, bx, by);
        }
        void thick(float x0, float y0, float x1, float y1, int w) const {
            const bool flat = std::fabs(x1 - x0) > std::fabs(y1 - y0);
            if (w > 0 && x0 != x1 && y0 != y1) {             // a slanting bar: dot by dot along its longer way, sent to the card in one piece
                const float k = tall ? 1.0f : 0.5f; y0 *= k; y1 *= k;
                if (flat ? x0 > x1 : y0 > y1) { std::swap(x0, x1); std::swap(y0, y1); }
                SDL_Rect row[1000]; int n = 0;
                const float from = flat ? x0 : y0, to = flat ? x1 : y1; const int hi = std::min(flat ? 900 : 990, (int)std::lround(to)), half = flat && !tall ? w / 2 : w;
                for (int i = std::max(-8, (int)std::lround(from)); i <= hi && n < 1000; ++i) {
                    const float u = std::clamp((i - from) / std::max(0.01f, to - from), 0.0f, 1.0f); const int o = (int)std::lround(std::clamp(flat ? y0 + (y1 - y0) * u : x0 + (x1 - x0) * u, -2000.0f, 3000.0f));
                    row[n++] = flat ? SDL_Rect{ i, o - half, 1, 2 * half + 1 } : SDL_Rect{ o - w, i, 2 * w + 1, 1 };
                }
                if (n) SDL_RenderFillRects(r, row, n);
                return;
            }
            for (int k = -w; k <= w; ++k) flat ? line(x0, y0 + k, x1, y1 + k) : line(x0 + k, y0, x1 + k, y1);
        }
    };

    static void fill(const Pen& pen, P2 a, P2 b, P2 c, int step = 1) {           // a flat triangle, line by line
        if (a.y > b.y) std::swap(a, b);
        if (b.y > c.y) std::swap(b, c);
        if (a.y > b.y) std::swap(a, b);
        const int y0 = std::max(0, (int)std::ceil(a.y)), y1 = std::min(960, (int)std::floor(c.y));
        if (!pen.tall) step *= 2;
        SDL_Rect row[1000]; int n = 0;
        for (int y = y0 + (step - y0 % step) % step; y <= y1; y += step) {
            const float u = (y - a.y) / std::max(0.01f, c.y - a.y), l = a.x + (c.x - a.x) * u;
            const float r = y < b.y ? a.x + (b.x - a.x) * (y - a.y) / std::max(0.01f, b.y - a.y) : b.x + (c.x - b.x) * (y - b.y) / std::max(0.01f, c.y - b.y);
            const int x0 = std::clamp((int)std::lround(std::min(l, r)), -8, 900), x1 = std::clamp((int)std::lround(std::max(l, r)), -8, 900);
            if (n < 1000 && x1 > x0) row[n++] = { x0, pen.tall ? y : y / 2, x1 - x0 + 1, 1 };
        }
        if (n) SDL_RenderFillRects(pen.r, row, n);
    }

    void strike(float x0, float x1, float yTop, float yEnd) {                  // a bolt of the storm behind him
        bolt.clear(); float x = x0; const int n = 13;
        for (int i = 0; i <= n; ++i) { const float u = (float)i / n; bolt.push_back({ x0 + (x1 - x0) * u + (i ? rnd(-22, 22) : 0.0f), yTop + (yEnd - yTop) * u }); }
        (void)x; storm = 0.0f;
    }
    void drawBolt(const Pen& pen) const {
        if (storm < 0.0f || ((int)(storm * 30.0f) % 4) == 2) return;
        static const uint8_t c[3][3] = { { 90, 24, 107 }, { 189, 115, 222 }, { 255, 239, 255 } };
        for (int k = 0; k < 3; ++k) {
            pen.colour(c[k]);
            for (size_t i = 1; i < bolt.size(); ++i) {
                pen.thick(bolt[i - 1].x, bolt[i - 1].y, bolt[i].x, bolt[i].y, 3 - k - (k == 2 ? 1 : 0));
                if (i % 4 == 2 && k) { const float s = (i % 8) == 2 ? 1.0f : -1.0f; pen.line(bolt[i].x, bolt[i].y, bolt[i].x + s * 34, bolt[i].y + 30); pen.line(bolt[i].x + s * 34, bolt[i].y + 30, bolt[i].x + s * 42, bolt[i].y + 66); }
            }
        }
    }

    void tearOpen() {                 // the cracks of light, from the heart outwards; each gives birth to one more
        for (int k = 0; k < 11; ++k) {
            Rift f; f.from = 0.5f + 0.32f * k; float x = 320.0f + rnd(-16, 16), y = 190.0f + rnd(-30, 30), a = k * 2.4f + rnd(-0.3f, 0.3f);
            const int n = 7 + std::rand() % 6;
            for (int i = 0; i < n; ++i) { f.p.push_back({ x, y }); a += rnd(-0.75f, 0.75f); const float l = rnd(12, 30); x += std::cos(a) * l; y += std::sin(a) * l; x = std::clamp(x, 170.0f, 470.0f); y = std::clamp(y, 14.0f, 340.0f); }
            rifts.push_back(f);
        }
    }

    static V3 turn(V3 v, float yaw, float pitch, float rollR) {
        float c = std::cos(yaw), s = std::sin(yaw); V3 a{ v.x * c + v.z * s, v.y, -v.x * s + v.z * c };
        c = std::cos(pitch); s = std::sin(pitch); V3 b{ a.x, a.y * c - a.z * s, a.y * s + a.z * c };
        c = std::cos(rollR); s = std::sin(rollR); return { b.x * c - b.y * s, b.x * s + b.y * c, b.z };
    }
    using Lines = std::vector<std::vector<V3>>;

    // his head as a wire frame, half of it; the jaw hangs by `open`
    static Lines head(float open) {
        Lines h = {
            { { 0,-28,46 }, { 16,-32,44 }, { 34,-26,30 }, { 40,-10,14 } }, { { 8,-16,46 }, { 24,-24,42 }, { 30,-13,36 }, { 15,-8,44 }, { 8,-16,46 } },
            { { 0,-28,46 }, { 5,-12,49 }, { 7,4,50 }, { 0,7,57 }, { 0,-28,46 } }, { { 40,-10,14 }, { 36,10,22 }, { 23,19,38 }, { 7,14,48 }, { 0,14,50 } },
            { { 0,18,49 }, { 3,31,48 }, { 7,19,47 }, { 11,36,45 }, { 15,19,43 }, { 19,28,40 }, { 23,19,38 } },
            { { 0,-28,46 }, { 0,-52,30 }, { 0,-62,0 }, { 0,-50,-34 }, { 0,-20,-46 }, { 0,14,-36 } }, { { 40,-10,14 }, { 44,-26,-6 }, { 34,-46,-6 }, { 0,-62,0 } },
            { { 44,-26,-6 }, { 38,-20,-30 }, { 0,-20,-46 } }, { { 34,-26,30 }, { 34,-46,-6 }, { 26,-42,-32 }, { 38,-20,-30 }, { 34,12,-10 } }, { { 16,-32,44 }, { 18,-52,24 }, { 34,-46,-6 } },
            { { 36,10,22 }, { 34,12,-10 }, { 0,14,-36 } },
            // the net over brow, cheeks and skull
            { { 16,-32,44 }, { 8,-16,46 }, { 5,-12,49 } }, { { 34,-26,30 }, { 24,-24,42 } }, { { 40,-10,14 }, { 30,-13,36 }, { 27,4,34 }, { 36,10,22 } }, { { 15,-8,44 }, { 16,5,46 }, { 7,4,50 } }, { { 16,5,46 }, { 27,4,34 }, { 23,19,38 } },
            { { 16,5,46 }, { 7,14,48 } }, { { 0,-52,30 }, { 18,-52,24 }, { 34,-26,30 } }, { { 0,-50,-34 }, { 26,-42,-32 } }, { { 38,-20,-30 }, { 0,14,-36 } }, { { 40,-10,14 }, { 34,12,-10 } },
            // the ram's horn: two edges and the rungs between them
            { { 34,-46,-6 }, { 56,-66,-8 }, { 82,-64,-8 }, { 101,-42,0 }, { 98,-12,14 }, { 78,6,28 } }, { { 42,-24,2 }, { 58,-46,2 }, { 76,-46,4 }, { 85,-32,8 }, { 84,-12,18 }, { 78,6,28 } },
            { { 56,-66,-8 }, { 58,-46,2 } }, { { 82,-64,-8 }, { 76,-46,4 } }, { { 69,-66,-9 }, { 67,-47,3 } }, { { 93,-54,-4 }, { 82,-39,6 } }, { { 101,-27,7 }, { 86,-22,13 } }, { { 88,-3,21 }, { 81,-3,23 } }, { { 101,-42,0 }, { 85,-32,8 } }, { { 98,-12,14 }, { 84,-12,18 } } };
        const float c = std::cos(open), s = std::sin(open);
        for (std::vector<V3> j : Lines{ { { 34,12,10 }, { 30,32,22 }, { 16,44,38 }, { 0,48,42 } }, { { 36,10,22 }, { 26,24,32 }, { 14,33,42 }, { 0,36,46 } },
                                        { { 0,36,46 }, { 4,25,46 }, { 8,35,44 }, { 12,22,43 }, { 16,32,41 }, { 20,24,38 }, { 26,24,32 } }, { { 16,44,38 }, { 14,33,42 } }, { { 30,32,22 }, { 26,24,32 } } }) {
            for (V3& v : j) { const float y = v.y - 10.0f, z = v.z + 6.0f; v.y = 10.0f + y * c + z * s; v.z = -6.0f - y * s + z * c; }
            h.push_back(j);
        }
        return h;
    }

    static void wire(const Pen& pen, const Lines& l, bool mirror, float cx, float cy, float scale, float yaw, float pitch, float rollR, const uint8_t ramp[4][3], int w) {
        for (int pass = 0; pass < 4; ++pass) {              // far edges first, each step of depth in its own colour
            pen.colour(ramp[pass]);
            for (int m = 0; m < (mirror ? 2 : 1); ++m)
                for (const std::vector<V3>& s : l)
                    for (size_t i = 1; i < s.size(); ++i) {
                        V3 a = s[i - 1], b = s[i]; if (m) { a.x = -a.x; b.x = -b.x; }
                        a = turn(a, yaw, pitch, rollR); b = turn(b, yaw, pitch, rollR);
                        const int d = std::clamp((int)((a.z + b.z) * 0.5f / 26.0f + 2.0f), 0, 3);
                        if (d != pass) continue;
                        const float ka = scale * 220.0f / (220.0f - a.z), kb = scale * 220.0f / (220.0f - b.z);
                        pen.thick(cx + a.x * ka, cy + a.y * ka, cx + b.x * kb, cy + b.y * kb, pass == 3 ? w : w / 2);
                    }
        }
    }

    static const Lines& crystal() {      // eight faces
        static const Lines l = { { { 0,-1.5f,0 }, { 1,0,0 }, { 0,1.5f,0 }, { -1,0,0 }, { 0,-1.5f,0 }, { 0,0,1 }, { 0,1.5f,0 }, { 0,0,-1 }, { 0,-1.5f,0 } }, { { 1,0,0 }, { 0,0,1 }, { -1,0,0 }, { 0,0,-1 }, { 1,0,0 } } };
        return l;
    }
    static void figure(const Pen& pen, float cx, float cy, float rad, float a, const uint8_t ramp[4][3]) {
        Lines l = crystal();
        for (auto& s : l) for (V3& v : s) { v.x *= rad; v.y *= rad; v.z *= rad; }
        for (int pass = 0; pass < 2; ++pass) {
            pen.colour(ramp[pass ? 3 : 1]);
            for (const auto& s : l) for (size_t i = 1; i < s.size(); ++i) {
                const V3 p = turn(s[i - 1], a, a * 0.6f, 0.0f), q = turn(s[i], a, a * 0.6f, 0.0f);
                if ((p.z + q.z > 0.0f) == (pass == 1)) pen.line(cx + p.x, cy + p.y, cx + q.x, cy + q.y);
            }
        }
    }

    // a hoop in space, broken into dashes that run round it
    static void hoop(const Pen& pen, float cx, float cy, float rad, float tilt, float spin, float turnA, const uint8_t ramp[4][3], int part) {
        P2 was{}; bool have = false; float wz = 0.0f;
        for (int k = 0; k <= 48; ++k) {
            const float a = k * 0.1309f;
            const V3 v = turn({ std::cos(a) * rad, 0.0f, std::sin(a) * rad }, turnA, tilt, turnA * 0.35f);
            const float f = 520.0f / (520.0f - v.z); const P2 p{ cx + v.x * f, cy + v.y * f };
            if (have && (((k + (int)spin) % 12 + 12) % 12) < 9 && (part == 0 || (v.z > 0) == (part > 0))) {
                pen.colour(ramp[std::clamp((int)((v.z + wz) * 0.5f / rad * 2.0f + 2.0f), 0, 3)]);
                pen.thick(was.x, was.y, p.x, p.y, v.z > 0 ? 1 : 0);
            }
            was = p; wz = v.z; have = true;
        }
    }

    void drawGlass(const Pen& pen) const {
        static const uint8_t dark[3] = { 16, 24, 49 }, lit[3] = { 231, 239, 255 }, mid[3] = { 123, 148, 198 };
        for (int pass = 0; pass < 2; ++pass)
            for (const Crack& c : cracks) {
                if (glass < c.from) continue;
                const size_t n = std::min(c.p.size(), (size_t)(1.0f + (glass - c.from) * 60.0f) + 1);
                for (size_t i = 1; i < n; ++i) {
                    pen.colour(pass == 0 ? dark : (i & 1) ? lit : mid);
                    const float o = pass == 0 ? 1.0f : 0.0f;
                    pen.line(c.p[i - 1].x + o, c.p[i - 1].y + o, c.p[i].x + o, c.p[i].y + o);
                }
            }
        for (const Shard& s : shards) {
            pen.colour(((int)(s.a * 2.0f) & 1) ? lit : mid);
            P2 q[3]; for (int k = 0; k < 3; ++k) q[k] = { s.x + std::cos(s.a + k * 2.2f) * s.r, s.y + std::sin(s.a + k * 2.2f) * s.r * (k == 1 ? 0.5f : 1.0f) };
            for (int k = 0; k < 3; ++k) pen.line(q[k].x, q[k].y, q[(k + 1) % 3].x, q[(k + 1) % 3].y);
        }
    }
};
