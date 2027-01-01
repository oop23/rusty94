#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <vector>

// The parts of the computer as models of lines that turn while the installer looks for them.
namespace wire {
struct P { float x, y, z; };
struct Face { P p[4]; int chip; };                           // chip: lights up when it answers
struct Model { std::vector<std::pair<P, P>> line; std::vector<Face> face; };

inline void box(Model& m, P a, P b, int chip = -1) {
    const P c[8] = { { a.x, a.y, a.z }, { b.x, a.y, a.z }, { b.x, b.y, a.z }, { a.x, b.y, a.z }, { a.x, a.y, b.z }, { b.x, a.y, b.z }, { b.x, b.y, b.z }, { a.x, b.y, b.z } };
    static const int e[12][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 }, { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 } };
    for (const auto& i : e) m.line.push_back({ c[i[0]], c[i[1]] });
    if (chip >= 0) m.face.push_back({ { c[4], c[5], c[6], c[7] }, chip });
}
inline void ring(Model& m, float r, float z, int n, float y = 0) { for (int i = 0; i < n; ++i) { const float a = 6.2832f * i / n, b = 6.2832f * (i + 1) / n; m.line.push_back({ { r * std::cos(a), y + r * std::sin(a), z }, { r * std::cos(b), y + r * std::sin(b), z } }); } }

enum Part { CPU, RAM, VIDEO, CDROM, SOUND, DISK, PARTS };
inline const Model& model(int part) {
    static Model all[PARTS];
    Model& m = all[part];
    if (!m.line.empty()) return m;
    if (part == CPU) {
        box(m, { -.62f, -.62f, -.05f }, { .62f, .62f, .05f }); box(m, { -.34f, -.34f, .05f }, { .34f, .34f, .12f }, 0);
        for (int i = 0; i < 9; ++i) for (int j = 0; j < 9; ++j) if (i < 2 || i > 6 || j < 2 || j > 6) { const float x = -.52f + i * .13f, y = -.52f + j * .13f; m.line.push_back({ { x, y, -.05f }, { x, y, -.2f } }); }
    } else if (part == RAM) {
        for (int k = 0; k < 4; ++k) {
            const float z = -.42f + k * .28f; box(m, { -1, -.22f, z - .015f }, { 1, .22f, z + .015f });
            for (int i = 0; i < 8; ++i) box(m, { -.93f + i * .235f, -.08f, z + .015f }, { -.75f + i * .235f, .16f, z + .055f }, k);
        }
    } else if (part == VIDEO) {
        box(m, { -.75f, -.5f, .15f }, { .75f, .62f, .4f });
        const P s[4] = { { -.6f, -.37f, .4f }, { .6f, -.37f, .4f }, { .6f, .5f, .4f }, { -.6f, .5f, .4f } };
        for (int i = 0; i < 4; ++i) m.line.push_back({ s[i], s[(i + 1) % 4] });
        m.face.push_back({ { s[0], s[1], s[2], s[3] }, 0 });
        const P f[4] = { { -.75f, -.5f, .15f }, { .75f, -.5f, .15f }, { .75f, .62f, .15f }, { -.75f, .62f, .15f } }, b[4] = { { -.4f, -.3f, -.6f }, { .4f, -.3f, -.6f }, { .4f, .4f, -.6f }, { -.4f, .4f, -.6f } };
        for (int i = 0; i < 4; ++i) { m.line.push_back({ f[i], b[i] }); m.line.push_back({ b[i], b[(i + 1) % 4] }); }
        box(m, { -.35f, -.72f, -.3f }, { .35f, -.5f, .3f });
    } else if (part == CDROM) {
        for (float r : { .86f, .82f, .3f, .14f }) ring(m, r, 0, 40);
        for (int i = 0; i < 5; ++i) { const float a = i * 1.2566f; m.line.push_back({ { .34f * std::cos(a), .34f * std::sin(a), 0 }, { .8f * std::cos(a), .8f * std::sin(a), 0 } }); }
        for (int i = 0; i < 2; ++i) { const float a = .3f + i * 3.1416f, b = a + .55f; m.face.push_back({ { { .32f * std::cos(a), .32f * std::sin(a), 0 }, { .81f * std::cos(a), .81f * std::sin(a), 0 }, { .81f * std::cos(b), .81f * std::sin(b), 0 }, { .32f * std::cos(b), .32f * std::sin(b), 0 } }, 0 }); }
    } else if (part == SOUND) {                              // the same card as on its logo
        box(m, { -1, -.55f, -.02f }, { 1, .55f, .02f });
        box(m, { -.5f, -.3f, .02f }, { .4f, .06f, .1f }, 0);
        box(m, { -.88f, .2f, .02f }, { -.4f, .46f, .09f }, 1); box(m, { -.3f, .2f, .02f }, { .18f, .46f, .09f }, 2); box(m, { .36f, .2f, .02f }, { .8f, .46f, .09f }, 3);
        for (int i = 0; i < 24; ++i) { const float x = -.8f + i * .058f; m.line.push_back({ { x, -.55f, .02f }, { x, -.7f, .02f } }); }
        m.line.push_back({ { -.8f, -.7f, .02f }, { .534f, -.7f, .02f } });
        for (int i = 0; i < 4; ++i) m.line.push_back({ { -.64f + i * .1f, .2f, .02f }, { -.36f + i * .1f, .06f, .02f } });
        for (int i = 0; i < 4; ++i) m.line.push_back({ { .4f, -.25f + i * .07f, .02f }, { .52f + i * .07f, .2f, .02f } });
        box(m, { .98f, -.68f, -.12f }, { 1.02f, .62f, .16f });
    } else {
        box(m, { -.7f, -.9f, -.3f }, { .7f, .9f, .3f });
        for (int k = 0; k < 3; ++k) { ring(m, .56f, -.12f + k * .16f, 32, .24f); ring(m, .14f, -.12f + k * .16f, 12, .24f); }
        m.line.push_back({ { .45f, -.65f, .24f }, { .08f, .02f, .24f } }); m.line.push_back({ { .55f, -.6f, .24f }, { .08f, .02f, .24f } }); m.line.push_back({ { .45f, -.65f, .24f }, { .55f, -.6f, .24f } });
        m.face.push_back({ { { -.5f, -.8f, .3f }, { .2f, -.8f, .3f }, { .2f, -.5f, .3f }, { -.5f, -.5f, .3f } }, 0 });
    }
    return m;
}

// lit: how many chips have answered. grow: 0..1, how much of the lines is drawn yet
inline void draw(SDL_Renderer* r, const Model& m, float cx, float cy, float size, float turn, float lean, int lit, float grow) {
    const float ca = std::cos(turn), sa = std::sin(turn), cb = std::cos(lean), sb = std::sin(lean);
    auto put = [&](P p, float& z) { const float x = p.x * ca + p.z * sa, z1 = -p.x * sa + p.z * ca, y = p.y * cb - z1 * sb; z = p.y * sb + z1 * cb; const float k = 3.6f / (3.6f - z); return SDL_FPoint{ cx + x * k * size, cy - y * k * size }; };
    for (const Face& f : m.face) if (f.chip < lit) {
        SDL_Vertex v[4]; float z; for (int i = 0; i < 4; ++i) { v[i].position = put(f.p[i], z); v[i].color = { 144, 40, 40, 255 }; v[i].tex_coord = { 0, 0 }; }
        static const int q[6] = { 0, 1, 2, 0, 2, 3 }; SDL_RenderGeometry(r, nullptr, v, 4, q, 6);
    }
    const size_t n = (size_t)(m.line.size() * std::clamp(grow, 0.0f, 1.0f));
    for (int pass = 0; pass < 3; ++pass) for (size_t i = 0; i < n; ++i) {     // the far lines first and darker
        float za, zb; const SDL_FPoint a = put(m.line[i].first, za), b = put(m.line[i].second, zb); const float z = (za + zb) / 2;
        if ((z < -.25f ? 0 : z < .3f ? 1 : 2) != pass) continue;
        static const SDL_Color c[3] = { { 72, 64, 96, 255 }, { 160, 120, 80, 255 }, { 248, 208, 112, 255 } };
        SDL_SetRenderDrawColor(r, c[pass].r, c[pass].g, c[pass].b, 255);
        SDL_RenderDrawLine(r, (int)std::lround(a.x), (int)std::lround(a.y), (int)std::lround(b.x), (int)std::lround(b.y));
    }
}
}
