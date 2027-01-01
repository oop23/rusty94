// Map 20, West with the console effects, after the last fight (T310): the night is calm again, but he is not done. His ghost comes out of
// the floor, wavering line by line; dots that whirl about it settle into a figure of see-through facets, the Marquis as a vector demo of
// 1994 would show him. It throws itself at Rusty, her whip meets it, it flies to pieces, and the orb it held catches fire.
// What is drawn and moved here harms no one and waits for no key. The Game side is last_soul_play.h.
#pragma once
#include "giant_show.h"

struct LastSoul {
    using V3 = GiantShow::V3; using P2 = GiantShow::P2;
    static constexpr float kRise = 0.5f, kDots = 2.0f, kShape = 3.3f, kCall = 3.75f, kBack = 4.55f, kDive = 4.95f, kLash = 5.27f, kHit = 5.42f, kOrb = 6.05f, kFire = 7.1f, kBurn = 8.3f;
    static constexpr int kDotsN = 168;
    float t = -1.0f;                                  // -1: none
    float side = 1.0f, x0 = 0.0f, floorY = 0.0f;      // on which side of her, where he comes up; world, y in square dots (two to a unit)
    float hitX = 0.0f, hitY = 0.0f, hold = 0.0f;      // where the lash meets him; the moment stands still
    struct Tri { V3 p[3]; int ink; };                 // 0, 1: the two tones of the glass, 2: an eye, 3: gold
    struct Piece { V3 p[3]; float x, y, vx, vy, a, va, b, vb, life; int ink; };
    std::vector<Piece> pieces;
    bool on() const { return t >= 0.0f; }

    // ---- the figure: half of it, by what he wears: the high collar, the shoulder plates, the long cloak. `open`: the cloak spreads; `reach`: the claws come forward
    static void build(std::vector<Tri>& out, float clock, float open, float reach) {
        out.clear();
        auto mix = [](V3 a, V3 b, float u) { return V3{ a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u }; };
        for (int m = 0; m < 2; ++m) {
            auto add = [&](V3 a, V3 b, V3 c, int ink) {
                Tri t{ { a, b, c }, ink };
                for (V3& v : t.p) {
                    if (m) v.x = -v.x;
                    const float low = std::max(0.0f, v.y - 10.0f);                                            // the hem waves like smoke
                    v.x += std::sin(clock * 5.0f - v.y * 0.045f) * low * 0.16f; v.z += std::cos(clock * 4.1f - v.y * 0.05f) * low * 0.12f;
                }
                out.push_back(t);
            };
            const V3 crown{ 0,-94,2 }, brow{ 0,-79,22 }, browS{ 17,-82,11 }, temple{ 19,-72,-10 }, nose{ 0,-63,28 }, cheek{ 15,-60,13 }, jaw{ 10,-47,13 }, chin{ 0,-42,19 }, nape{ 0,-74,-20 };
            add(crown, browS, brow, 0); add(brow, browS, cheek, 1); add(brow, cheek, nose, 0); add(nose, cheek, jaw, 1); add(nose, jaw, chin, 0); add(crown, temple, browS, 1); add(browS, temple, cheek, 0); add(crown, nape, temple, 0);
            add({ 4,-71,25 }, { 16,-77,17 }, { 12,-67,20 }, 2);
            const V3 neck{ 9,-37,19 }, tip{ 50,-106,-12 }, edge{ 35,-45,2 }, back{ 22,-62,-26 };
            add(neck, tip, edge, 1); add(neck, back, tip, 0); add(edge, tip, back, 1);
            const V3 top{ 47,-54,0 }, outer{ 78,-37,0 }, front{ 55,-34,23 }, rear{ 54,-36,-20 }, inner{ 29,-39,5 }, under{ 58,-17,2 }, spike{ 92,-62,0 };
            add(top, outer, front, 3); add(top, front, inner, 0); add(front, outer, under, 1); add(inner, front, under, 0); add(top, rear, outer, 1); add(spike, top, outer, 3);
            const V3 breast{ 0,-24,28 }, rib{ 45,-27,10 }, belt{ 0,12,24 }, hip{ 21,12,17 }, flank{ 32,8,-8 }, k0{ 0,62,24 }, k1{ 37,58,22 }, k2{ 64,52,-8 }, h0{ 0,132,4 }, h1{ 27,102,10 }, h2{ 62,98,-10 };
            add({ 0,-38,14 }, neck, breast, 1); add(neck, rib, breast, 0); add(breast, rib, belt, 1); add(rib, hip, belt, 0); add(rib, flank, hip, 0);
            add(belt, hip, k0, 1); add(hip, k1, k0, 0); add(hip, flank, k1, 1); add(flank, k2, k1, 0); add(k0, k1, h1, 1); add(k0, h1, h0, 0); add(k1, k2, h2, 0); add(k1, h2, h1, 1);
            const V3 shoulder{ 54,-20,-8 }, elbow = mix(mix({ 58,18,10 }, { 106,-44,2 }, open), { 84,-34,40 }, reach), hand = mix(mix({ 38,42,28 }, { 152,-88,24 }, open), { 50,-22,92 }, reach);
            const V3 w1 = mix({ 58,72,-8 }, { 138,34,-16 }, open), w2 = mix({ 50,62,-4 }, { 88,82,-12 }, open);
            add(shoulder, elbow, w2, 0); add(elbow, w1, w2, 1); add(elbow, hand, w1, 0); add(shoulder, { elbow.x, elbow.y - 13.0f, elbow.z }, elbow, 1); add({ elbow.x, elbow.y - 13.0f, elbow.z }, hand, elbow, 0);
            const V3 along = mix({ 6,-30,6 }, { -4,12,34 }, std::max(reach, 1.0f - open));
            for (int c = -1; c <= 1; ++c) add({ hand.x + c * 7.0f - 4.0f, hand.y, hand.z }, { hand.x + c * 7.0f + 4.0f, hand.y, hand.z }, { hand.x + along.x + c * 13.0f, hand.y + along.y, hand.z + along.z }, 3);
        }
    }
    static V3 lean(V3 v, float yaw, float pitch) { return GiantShow::turn(v, yaw, pitch, 0.0f); }
    static P2 flat(V3 v, float cx, float cy, float s) { const float f = s * 420.0f / std::max(60.0f, 420.0f - v.z * s); return { cx + v.x * f, cy + v.y * f }; }

    // glass: the far facets show through the near ones, two tones turn about (what a demo called a glenz vector); five steps of light. heat: 0 cold, 1 struck
    static void glass(const GiantShow::Pen& pen, P2 a, P2 b, P2 c, V3 n, int ink, float solid, int heat, bool few) {
        static const uint8_t cold[2][5][3] = { { { 24, 24, 74 }, { 41, 49, 123 }, { 66, 90, 173 }, { 107, 148, 222 }, { 173, 214, 255 } }, { { 49, 24, 82 }, { 82, 49, 123 }, { 123, 82, 173 }, { 173, 132, 214 }, { 222, 198, 255 } } };
        static const uint8_t gold[5][3] = { { 66, 41, 33 }, { 115, 74, 41 }, { 173, 123, 57 }, { 222, 181, 90 }, { 255, 239, 173 } }, hot[5][3] = { { 90, 16, 24 }, { 156, 33, 33 }, { 222, 82, 33 }, { 247, 156, 66 }, { 255, 231, 156 } };
        const float len = std::max(0.001f, std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z)), li = std::fabs(n.x * 0.35f - n.y * 0.55f + n.z * 0.76f) / len;
        const int l = std::clamp((int)(li * 5.0f), 0, 4); const uint8_t* q = heat ? hot[std::max(0, l - heat + 1)] : ink == 3 ? gold[l] : cold[ink & 1][l];
        SDL_SetRenderDrawBlendMode(pen.r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(pen.r, q[0], q[1], q[2], (uint8_t)(std::clamp(solid, 0.0f, 1.0f) * (few ? 215.0f : ink == 3 ? 200.0f : 132.0f)));
        GiantShow::fill(pen, a, b, c, few ? 2 : 1);
        SDL_SetRenderDrawBlendMode(pen.r, SDL_BLENDMODE_NONE);
    }
    static void rim(const GiantShow::Pen& pen, P2 a, P2 b, P2 c, float z, int heat) {
        static const uint8_t cold[3][3] = { { 41, 49, 115 }, { 90, 140, 214 }, { 206, 239, 255 } }, hot[3][3] = { { 123, 24, 33 }, { 231, 99, 41 }, { 255, 231, 148 } };
        pen.colour((heat ? hot : cold)[std::clamp((z > 22.0f ? 2 : z > -4.0f ? 1 : 0) - std::max(0, heat - 1), 0, 2)]);
        pen.line(a.x, a.y, b.x, b.y); pen.line(b.x, b.y, c.x, c.y); pen.line(c.x, c.y, a.x, a.y);
    }
    static V3 normal(const V3* p) {
        const V3 u{ p[1].x - p[0].x, p[1].y - p[0].y, p[1].z - p[0].z }, v{ p[2].x - p[0].x, p[2].y - p[0].y, p[2].z - p[0].z };
        return { u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x };
    }

    // ---- where he is, how big, how he leans
    struct Pose { float x, y, size, yaw, pitch, open, reach; };
    Pose pose(float u) const {
        Pose q; const float in = GiantShow::smooth((u - kBack) / (kDive - kBack)), go = std::clamp((u - kDive) / (kHit - kDive), 0.0f, 1.0f), d = go * go;
        q.x = x0 + side * (4.0f * std::sin(u * 1.7f) + 46.0f * in); q.y = floorY - 150.0f - 26.0f * GiantShow::smooth((u - kShape) / 0.9f) - 5.0f * std::sin(u * 2.3f) - 22.0f * in;
        q.x += (hitX - q.x) * d; q.y += (hitY - q.y) * d;
        q.size = 0.86f + 0.14f * GiantShow::smooth((u - kShape) / 0.6f) + 0.10f * GiantShow::smooth((u - kCall) / 0.25f) - 0.08f * in + 0.04f * d;
        q.yaw = -side * (0.30f + 0.18f * in + 0.38f * d) + 0.10f * std::sin(u * 1.3f); q.pitch = -0.10f - 0.16f * in + 0.42f * d;
        q.open = GiantShow::smooth((u - kCall) / 0.45f); q.reach = GiantShow::smooth((u - kDive) / 0.22f);
        return q;
    }

    void shatter() {
        std::vector<Tri> f; const Pose q = pose(kHit); build(f, kHit, q.open, q.reach);
        for (const Tri& s : f) {
            Piece c; V3 w[3]; for (int k = 0; k < 3; ++k) w[k] = lean(s.p[k], q.yaw, q.pitch);
            const V3 m{ (w[0].x + w[1].x + w[2].x) / 3, (w[0].y + w[1].y + w[2].y) / 3, (w[0].z + w[1].z + w[2].z) / 3 };
            for (int k = 0; k < 3; ++k) c.p[k] = { (w[k].x - m.x) * q.size, (w[k].y - m.y) * q.size, (w[k].z - m.z) * q.size };
            const P2 o = flat(m, q.x, q.y, q.size); c.x = o.x; c.y = o.y;
            const float dx = m.x + side * -30.0f, dy = m.y, d = std::max(24.0f, std::hypot(dx, dy)), v = GiantShow::rnd(120, 330);
            c.vx = m.x / d * v + side * GiantShow::rnd(70, 260); c.vy = dy / d * v - GiantShow::rnd(20, 190);
            c.a = c.b = 0.0f; c.va = GiantShow::rnd(-7, 7); c.vb = GiantShow::rnd(-9, 9); c.life = GiantShow::rnd(1.1f, 2.1f); c.ink = s.ink;
            pieces.push_back(c);
        }
    }
    // the blow hangs in the air for a moment, then everything falls at its own pace
    void movePieces(float dt) {
        const float u = t - kHit, h = dt * (u < 0.55f ? 0.28f : 1.0f);
        for (Piece& c : pieces) {
            c.x += c.vx * h; c.y += c.vy * h; c.vy += 330.0f * h; c.a += c.va * h; c.b += c.vb * h; c.life -= h;
            if (c.y > floorY - 4.0f && c.vy > 0.0f) { c.y = floorY - 4.0f; c.vy *= -0.35f; c.vx *= 0.6f; c.va *= 0.5f; }
        }
        pieces.erase(std::remove_if(pieces.begin(), pieces.end(), [](const Piece& c) { return c.life <= 0.0f; }), pieces.end());
    }

    // ---- fire as the demos made it: every cell takes the heat of those under it and loses a little
    static constexpr int FW = 30, FH = 30;
    uint8_t heat[FH][FW] = {}; float heatAcc = 0.0f;
    void burnCells(float dt, float power) {
        for (heatAcc += dt; heatAcc >= 1.0f / 30.0f; heatAcc -= 1.0f / 30.0f) {
            for (int y = 0; y < FH - 1; ++y) for (int x = 0; x < FW; ++x) {
                const int from = heat[y + 1][std::clamp(x + std::rand() % 3 - 1, 0, FW - 1)];
                heat[y][x] = (uint8_t)std::max(0, from - (std::rand() % 100 < 62 ? 1 : 0) - (std::rand() % 9 == 0 ? 1 : 0));
            }
            for (int y = FH - 7; y < FH; ++y) for (int x = 0; x < FW; ++x) {             // the ball itself, always hot
                const float dx = (x + 0.5f - FW * 0.5f) / 4.4f, dy = (y - (FH - 4.0f)) / 4.0f;
                if (dx * dx + dy * dy < 1.0f) heat[y][x] = (uint8_t)(std::rand() % 100 < (int)(power * 100.0f) ? 11 : 4 * power);
                else if (y == FH - 1) heat[y][x] = 0;
            }
        }
    }
    void drawFire(const GiantShow::Pen& pen, float cx, float cy, int cell) const {           // cx, cy: the middle of the ball
        static const uint8_t c[6][3] = { { 90, 16, 24 }, { 156, 33, 33 }, { 214, 74, 33 }, { 239, 132, 49 }, { 255, 189, 82 }, { 255, 239, 173 } };
        static SDL_Rect row[FW * FH];
        for (int k = 0; k < 6; ++k) {
            int n = 0;
            for (int y = 0; y < FH; ++y) for (int x = 0; x < FW; ++x) if (heat[y][x] && std::min(5, heat[y][x] / 2) == k) {
                int w = 1; while (x + w < FW && heat[y][x + w] && std::min(5, heat[y][x + w] / 2) == k) ++w;
                const int px = (int)cx + (x - FW / 2) * cell, py = (int)cy + (y - (FH - 4)) * cell;
                row[n++] = pen.tall ? SDL_Rect{ px, py, w * cell, cell } : SDL_Rect{ px, py / 2, w * cell, cell / 2 };
                x += w - 1;
            }
            pen.colour(c[k]); if (n) SDL_RenderFillRects(pen.r, row, n);
        }
    }
};
