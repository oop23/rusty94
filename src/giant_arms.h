// Map 20: the arms and the wings of the last boss (West, console effects; in 1993 the hands hung in the air by themselves).
// A shoulder, an elbow and a wrist in 3D with bones of one length; on the bones lie two sprites, the upper arm and the forearm,
// each drawn for eight directions of the light, so that however the arm turns the light still falls from above.
// The sprites are made by tools/build_giant_sprites.py (GIANT_ARM, GIANT_WING, GIANT_FX).
// All lengths are square dots: one across is one of the game's units, one down is half a unit (two lines per unit).
#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>

struct GiantArms {
    struct P { float x, y; };
    static constexpr float kBone = 122.0f;          // upper arm and forearm
    static constexpr int kW = 96, kH = 192, kJoint = 32, kLen = 128;       // a cel, where its first joint lies, how far the second one is
    static constexpr float kPi = 3.14159265f;

    // The elbow: on the circle round the line shoulder-wrist, as near as it can be to `out` sideways, `up` and towards the viewer.
    static P elbow(P s, P w, float side, float up, float bone) {
        float ax = w.x - s.x, ay = w.y - s.y;
        const float d = std::max(1.0f, std::sqrt(ax * ax + ay * ay));
        ax /= d; ay /= d;
        float px = side * 0.8f, py = -up * 0.75f, pz = 0.5f;
        const float along = px * ax + py * ay;
        px -= ax * along; py -= ay * along;
        const float n = std::max(0.01f, std::sqrt(px * px + py * py + pz * pz)), half = d * 0.5f;
        const float h = std::sqrt(std::max(0.0f, bone * bone - half * half));
        return { s.x + ax * half + px / n * h, s.y + ay * half + py / n * h };
    }

    // `ang`: how far the piece is turned from hanging straight down, in radians; the cel whose light then comes from above
    static int lit(float ang, bool flip) { return (int)std::lround((flip ? ang : -ang) / (kPi / 4.0f)) & 7; }

    // piece 0 the upper arm, 1 the forearm, from joint a to joint b, `thick` times as wide as drawn; flip: its outer side on the left
    static void piece(SDL_Renderer* r, SDL_Texture* tx, int which, P a, P b, float thick, bool flip) {
        const float dx = b.x - a.x, dy = b.y - a.y, ang = std::atan2(-dx, dy), k = std::max(0.42f, std::hypot(dx, dy) / kLen);
        const SDL_Rect src{ lit(ang, flip) * kW, which * kH, kW, kH };
        const float w = kW * thick, h = kH * k;
        const SDL_FRect d{ a.x - w * 0.5f, (a.y - kJoint * k) * 0.5f, w, h * 0.5f };
        const SDL_FPoint c{ w * 0.5f, kJoint * k * 0.5f };
        SDL_RenderCopyExF(r, tx, &src, &d, ang * 180.0 / kPi, &c, flip ? SDL_FLIP_HORIZONTAL : SDL_FLIP_NONE);
    }

    // `front` false: the upper arm, behind the giant; true: the forearm, over it
    // zs, zw: how much nearer than usual the shoulder and the hand are
    static void draw(SDL_Renderer* r, SDL_Texture* tx, P s, P w, float side, float up, bool front, float zs = 1.0f, float zw = 1.0f) {
        if (!tx) return;
        const P e = elbow(s, w, side, up, kBone * (zs + zw) * 0.5f), a = front ? e : s, b = front ? w : e;
        // the outer side is the one the elbow points to
        const float ox = e.x - (s.x + w.x) * 0.5f, oy = e.y - (s.y + w.y) * 0.5f, dx = b.x - a.x, dy = b.y - a.y;
        float o = ox * dy - oy * dx;
        if (std::fabs(o) < 60.0f) o = side * dy + up * dx;
        piece(r, tx, front ? 1 : 0, a, b, front ? 0.55f * zw + 0.45f * zs : zs, o < 0.0f);
    }

    // One wing, upright strip by upright strip, each at its own height: the beat runs from the root to the tips.
    // u: how far it is open, t: time
    static void wing(SDL_Renderer* r, SDL_Texture* tx, P root, float side, float u, float t, bool coarse) {
        if (!tx || u <= 0.01f) return;
        const int step = coarse ? 8 : 2;
        const float tall = 0.62f + 0.38f * u;
        float x = 0.0f; int was = 0;
        for (int c = 0; c < 352; c += step) {
            const float v = c / 340.0f, beat = std::sin(t * 2.2f - 1.0f * v) + 0.3f * std::sin(t * 4.4f + 0.6f - 1.6f * v);
            x += step * (0.16f + 0.84f * u) * (1.0f - 0.07f * v * std::max(0.0f, beat));
            const int now = (int)std::lround(x); if (now == was) continue;
            const float y = root.y - 226.0f * tall - (34.0f * beat + (1.0f - u) * 46.0f) * std::pow(v, 1.5f);
            const SDL_Rect src{ c, 0, step, 384 };
            const float left = side > 0.0f ? root.x - 6.0f + was : root.x + 6.0f - now;
            const SDL_FRect d{ std::round(left), std::round(y) * 0.5f, (float)(now - was), std::round(384.0f * tall) * 0.5f };
            SDL_RenderCopyExF(r, tx, &src, &d, 0.0, nullptr, side > 0.0f ? SDL_FLIP_NONE : SDL_FLIP_HORIZONTAL);
            was = now;
        }
    }

    // the small things of GIANT_FX: cel, middle, turned by ang (radians)
    static void cel(SDL_Renderer* r, SDL_Texture* tx, SDL_Rect src, float x, float y, float size = 1.0f, float ang = 0.0f, bool flip = false) {
        const float w = src.w * size, h = src.h * size;
        const SDL_FRect d{ std::round(x - w * 0.5f), std::round(y - h * 0.5f) * 0.5f, w, h * 0.5f };
        SDL_RenderCopyExF(r, tx, &src, &d, ang * 180.0 / kPi, nullptr, flip ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE);
    }
    // a flame or a pillar of fire that stands on y; up: how much of it has come out of the floor
    static void blaze(SDL_Renderer* r, SDL_Texture* tx, SDL_Rect src, float x, float y, float up, float wide = 1.0f) {
        const int h = std::clamp((int)std::lround(src.h * up), 0, src.h) & ~1;
        if (h < 2) return;
        src.h = h; const float w = std::round(src.w * wide);
        const SDL_FRect d{ std::round(x - w * 0.5f), (std::round(y) - h) * 0.5f, w, h * 0.5f };
        SDL_RenderCopyF(r, tx, &src, &d);
    }
};
