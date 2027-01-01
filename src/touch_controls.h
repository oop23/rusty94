#pragma once
// Touch overlay (phones): a cross or a floating stick, round buttons with icons, drawn in window pixels over the
// finished picture. It only reports what the fingers do: Act bits held now, fresh presses, and taps outside of any
// button. The game turns these into the same pad events a real controller sends, so nothing else knows about touch.
// Upright and sideways have a layout each; the edit mode moves the buttons with a finger. Saved in rusty_touch.cfg.
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
#include "input_map.h"

class TouchControls {
public:
    enum Id { STICK, JUMP, WHIP, SUB, OWL, DASH, RUN, PAUSE, MAP, COUNT };
    enum class Look { GAME, MENU, PAGE, TALK };  // which buttons make sense now: all / cross A B / A B / A B Y (auto text)
    struct Ctl { float x, y, r; };               // of the window's width, height and shorter side

    bool on = false;          // a touch device
    bool shown = true;        // option: overlay visible
    bool floating = false;    // option: stick appears under the thumb instead of the fixed cross
    bool runToggle = true;    // option: RUN stays on after a tap
    int opacity = 6;          // option: 2..10 (x 10 %)
    int size = 10;            // option: 7..14 (x 10 %)
    bool padInUse = false;    // a real pad spoke last: the overlay hides until the next touch
    bool editing = false;
    bool chord = false;       // the map button held and pause tapped: the FPS counter

    uint32_t held = 0;                                   // bit per Act
    std::vector<Act> presses;                            // since the last read
    struct Tap { float x, y; };
    std::vector<Tap> taps;                               // window pixels, not on a button

    TouchControls() { resetLayout(); }
    ~TouchControls() { drop(); }
    TouchControls(const TouchControls&) = delete;
    TouchControls& operator=(const TouchControls&) = delete;

    bool active() const { return on && shown; }

    void resetLayout() {
        custom_[0] = custom_[1] = false;
        defaults();
    }
    // Sideways the places are counted in heights from the nearer side edge, so the buttons keep their gaps on 16:9
    // and on 21:9 alike; upright they lie under the picture.
    void defaults() {
        static const Ctl wide[COUNT] = {                 // x < 0: from the right edge
            { 0.249f, 0.70f, 0.190f }, { -0.144f, 0.82f, 0.095f }, { -0.349f, 0.85f, 0.095f }, { -0.144f, 0.59f, 0.080f },
            { -0.333f, 0.62f, 0.070f }, { -0.515f, 0.89f, 0.070f }, { -0.144f, 0.38f, 0.065f }, { -0.100f, 0.10f, 0.055f }, { -0.235f, 0.10f, 0.055f } };
        static const Ctl tall[COUNT] = {
            { 0.25f, 0.80f, 0.200f }, { 0.86f, 0.83f, 0.105f }, { 0.63f, 0.85f, 0.105f }, { 0.86f, 0.725f, 0.090f },
            { 0.65f, 0.745f, 0.080f }, { 0.44f, 0.90f, 0.070f }, { 0.86f, 0.925f, 0.070f }, { 0.50f, 0.68f, 0.060f }, { 0.34f, 0.665f, 0.060f } };
        const float asp = w_ > h_ ? (float)w_ / h_ : 2.222f;
        if (!custom_[0]) for (int c = 0; c < COUNT; ++c) { lay_[0][c] = wide[c]; lay_[0][c].x = wide[c].x < 0 ? 1.0f + wide[c].x / asp : wide[c].x / asp; }
        if (!custom_[1]) std::copy(tall, tall + COUNT, lay_[1]);
    }

    void setScreen(int w, int h) {
        if (w == w_ && h == h_) return;
        w_ = std::max(1, w); h_ = std::max(1, h);
        defaults();
        release();                                       // turned over: no finger keeps its button
    }
    void setLook(Look l) { if (l != look_) { look_ = l; release(); } }
    void release() { fingers_.clear(); held = 0; stickX_ = stickY_ = 0.0f; stickOn_ = false; if (look_ != Look::GAME) runOn_ = false; }

    // type: 0 down, 1 move, 2 up; x, y in window pixels
    void finger(int type, int64_t id, float x, float y) {
        if (!on) return;
        padInUse = false;
        if (editing) { editFinger(type, id, x, y); return; }
        if (type == 0) {
            Finger f{ id, -1, x, y, x, y };
            if (active()) f.ctl = pick(x, y);
            if (f.ctl == STICK && floating) { stickCx_ = x; stickCy_ = y; }
            if (f.ctl > STICK) press(f.ctl);
            fingers_.push_back(f);
        }
        for (size_t i = 0; i < fingers_.size(); ++i) {
            Finger& f = fingers_[i];
            if (f.id != id) continue;
            f.x = x; f.y = y;
            if (type == 1 && f.ctl > STICK) {            // sliding from one button onto the next presses it
                const int n = nearest(x, y, 1.0f);
                if (n > STICK && n != f.ctl) { f.ctl = n; press(n); }
            }
            if (type == 2) {
                if (f.ctl == MAP && !mapDone_) presses.push_back(Act::MAP);
                const float dx = x - f.x0, dy = y - f.y0;
                if (f.ctl < 0 && dx * dx + dy * dy < 0.0025f * unit() * unit()) taps.push_back({ x, y });
                fingers_.erase(fingers_.begin() + (long)i);
            }
            break;
        }
        refresh();
    }

    // Menus: a direction kept down repeats, as a console menu does.
    void tick(float dt) {
        if (look_ == Look::GAME) { repeat_ = 0.0f; return; }
        const uint32_t d = held & 15u;
        if (!d) { repeat_ = 0.0f; return; }
        if ((repeat_ += dt) > 0.40f) {
            repeat_ -= 0.09f;
            for (int a = 0; a < 4; ++a) if (d & (1u << a)) presses.push_back((Act)a);
        }
    }

    // What a button shows of the game (the weapon in hand): draws it into the disc, or says no.
    // rad 0 only asks.
    std::function<bool(int c, float cx, float cy, float rad, Uint8 alpha)> art;
    bool faint[COUNT] = {};                              // nothing to do for this button now: drawn weaker

    using TextFn = std::function<void(const std::string&, int x, int y, int scale, SDL_Color c)>;   // centred on x
    void draw(SDL_Renderer* r, bool polish, const TextFn& text) {
        if (!on || (!editing && (!shown || padInUse))) return;
        build(r);
        if (editing) {
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r, 6, 4, 14, 170);
            SDL_RenderFillRect(r, nullptr);
        }
        const int base = editing ? 235 : opacity * 255 / 10;
        for (int c = 0; c < COUNT; ++c) {
            if (!editing && !visible(c)) continue;
            float cx, cy, rad; at(c, cx, cy, rad);
            if (c == STICK && floating && stickOn_ && !editing) { cx = stickCx_; cy = stickCy_; }
            const bool lit = !editing && (c == STICK ? stickOn_ : (c == RUN && runToggle && look_ == Look::GAME) ? runOn_ : isDown(c));
            const Uint8 al = (Uint8)((lit ? std::max(base, 235) : base) * (look_ == Look::GAME && !editing && faint[c] ? 0.62f : 1.0f));
            if (c == SUB && art && (editing || look_ == Look::GAME) && tex_[T_BLANK] && art(c, cx, cy, 0.0f, al)) {
                const SDL_FRect d{ cx - rad, cy - rad, rad * 2, rad * 2 };
                SDL_SetTextureAlphaMod(tex_[T_BLANK], al);
                if (lit) SDL_SetTextureColorMod(tex_[T_BLANK], 255, 226, 150); else SDL_SetTextureColorMod(tex_[T_BLANK], 255, 255, 255);
                SDL_RenderCopyF(r, tex_[T_BLANK], nullptr, &d);
                art(c, cx, cy, rad, (Uint8)std::min(255, al * 5 / 4));
                frame(r, c, d);
                continue;
            }
            SDL_Texture* t = tex_[c == STICK ? (floating ? T_RING : T_CROSS) : look_ != Look::GAME && !editing ? (c == JUMP ? T_A : c == WHIP ? T_B : c == OWL ? T_Y : T_PAUSE) : T_JUMP + c - JUMP];
            if (!t) continue;
            SDL_SetTextureAlphaMod(t, al);
            if (lit) SDL_SetTextureColorMod(t, 255, 226, 150); else SDL_SetTextureColorMod(t, 255, 255, 255);
            const SDL_FRect d{ cx - rad, cy - rad, rad * 2, rad * 2 };
            SDL_RenderCopyF(r, t, nullptr, &d);
            if (c == STICK && (floating || stickOn_) && !editing) {     // where the thumb is
                const float k = rad * 0.40f;
                const SDL_FRect kd{ cx + stickX_ * rad * 0.62f - k, cy + stickY_ * rad * 0.62f - k, k * 2, k * 2 };
                SDL_SetTextureAlphaMod(tex_[T_KNOB], (Uint8)(stickOn_ ? 235 : base));
                SDL_RenderCopyF(r, tex_[T_KNOB], nullptr, &kd);
            }
            frame(r, c, d);
        }
        if (!editing) return;
        const int sc = std::max(1, (int)(std::min(h_ / 350.0f, w_ / 420.0f)));
        text(polish ? "PRZESUŃ PRZYCISKI PALCEM" : "MOVE THE BUTTONS WITH A FINGER", w_ / 2, h_ / 2 - (int)(unit() * 0.17f), sc, { 255, 216, 128, 255 });
        static const char* pl[4] = { "-", "+", "DOMYŚLNE", "GOTOWE" };
        static const char* en[4] = { "-", "+", "DEFAULT", "DONE" };
        for (int b = 0; b < 4; ++b) {
            const SDL_FRect q = editButton(b);
            SDL_SetRenderDrawColor(r, 10, 8, 22, 240); SDL_RenderFillRectF(r, &q);
            SDL_SetRenderDrawColor(r, 196, 152, 74, 255); SDL_RenderDrawRectF(r, &q);
            text((polish ? pl : en)[b], (int)(q.x + q.w / 2), (int)(q.y + q.h / 2) - 7 * sc, sc, { 214, 214, 230, 255 });
        }
    }

    void startEdit() { release(); editing = true; sel_ = JUMP; editFingerId_ = -1; }

    void load(const std::string& path) {
        std::FILE* f = std::fopen(path.c_str(), "r");
        if (!f) return;
        char line[128];
        while (std::fgets(line, sizeof(line), f)) {
            int o, c, a, b, d, e, g; float x, y, r;
            if (std::sscanf(line, "B %d %d %f %f %f", &o, &c, &x, &y, &r) == 5 && o >= 0 && o < 2 && c >= 0 && c < COUNT &&
                x >= 0 && x <= 1 && y >= 0 && y <= 1 && r > 0.02f && r < 0.5f) { lay_[o][c] = { x, y, r }; custom_[o] = true; }
            else if (std::sscanf(line, "O %d %d %d %d %d", &a, &b, &d, &e, &g) == 5) {
                shown = a != 0; floating = b != 0; runToggle = d != 0; opacity = std::clamp(e, 2, 10); size = std::clamp(g, 7, 14);
            }
        }
        std::fclose(f);
    }
    void save(const std::string& path) const {
        std::FILE* f = std::fopen(path.c_str(), "w");
        if (!f) return;
        std::fprintf(f, "O %d %d %d %d %d\n", shown, floating, runToggle, opacity, size);
        for (int o = 0; o < 2; ++o) for (int c = 0; custom_[o] && c < COUNT; ++c)
            std::fprintf(f, "B %d %d %.4f %.4f %.4f\n", o, c, lay_[o][c].x, lay_[o][c].y, lay_[o][c].r);
        std::fclose(f);
    }
    std::string file = "rusty_touch.cfg";

private:
    struct Finger { int64_t id; int ctl; float x, y, x0, y0; };
    std::vector<Finger> fingers_;
    Ctl lay_[2][COUNT];
    bool custom_[2] = { false, false };                  // moved by hand: no longer follows the default
    int w_ = 1, h_ = 1, sel_ = JUMP;
    int64_t editFingerId_ = -1;
    float editDx_ = 0, editDy_ = 0;
    Look look_ = Look::MENU;
    float stickX_ = 0, stickY_ = 0, stickCx_ = 0, stickCy_ = 0, repeat_ = 0;
    bool stickOn_ = false, runOn_ = false, mapDone_ = false;

    float unit() const { return (float)std::min(w_, h_); }
    Ctl* lay() { return lay_[h_ > w_ ? 1 : 0]; }
    // Only on short 16:9 screens, where the buttons would lie on the letters; on longer phones they keep one size and
    // one place everywhere (the author's wish). Sideways, outside the fight: small buttons one above another in the strips beside the text, so that they cover no
    // letters. Menus and talks answer to a tap on the picture anyway.
    bool aside() const { return !editing && w_ > h_ && w_ * 10 < h_ * 19 && look_ != Look::GAME; }
    void at(int c, float& cx, float& cy, float& rad) {
        if (aside()) {
            const float u = (float)h_;
            if (look_ == Look::MENU) {
                const bool st = c == STICK;
                rad = u * (st ? 0.093f : 0.075f); cx = st ? u * 0.096f : w_ - u * 0.092f; cy = u * (st ? 0.80f : c == JUMP ? 0.88f : 0.71f);
                return;
            }
            rad = u * 0.042f; cx = w_ - u * 0.045f;
            cy = u * (c == JUMP ? 0.93f : c == WHIP ? 0.81f : 0.69f);
            return;
        }
        const Ctl& k = lay()[c];
        cx = k.x * w_; cy = k.y * h_; rad = k.r * unit() * size / 10.0f;
    }
    void frame(SDL_Renderer* r, int c, const SDL_FRect& d) const {     // the button being placed
        if (!editing || c != sel_) return;
        SDL_SetRenderDrawColor(r, 255, 224, 98, 255);
        for (int k = 0; k < 3; ++k) { const SDL_FRect b{ d.x - 4 - k, d.y - 4 - k, d.w + 8 + 2 * k, d.h + 8 + 2 * k }; SDL_RenderDrawRectF(r, &b); }
    }
    bool visible(int c) const {
        if (look_ == Look::GAME) return true;
        if (c == STICK) return look_ == Look::MENU;
        return c == JUMP || c == WHIP || (c == OWL && look_ == Look::TALK);
    }
    bool isDown(int c) const { for (const auto& f : fingers_) if (f.ctl == c) return true; return false; }
    int nearest(float x, float y, float reach) {
        int best = -1; float bd = 1e9f;
        for (int c = 0; c < COUNT; ++c) {
            if (!visible(c)) continue;
            float cx, cy, rad; at(c, cx, cy, rad);
            const float d = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy)) / rad;
            if (d < reach && d < bd) { bd = d; best = c; }
        }
        return best;
    }
    int pick(float x, float y) {
        const int hit = nearest(x, y, aside() ? 1.3f : 1.1f);
        if (hit >= 0 || look_ != Look::GAME) return hit;
        if (floating && x < w_ * 0.45f && y > h_ * 0.30f) return STICK;
        return nearest(x, y, 1.9f);                      // near miss: the closest button takes it
    }
    static Act actOf(int c) {
        static const Act a[COUNT] = { Act::UP, Act::JUMP, Act::WHIP, Act::SUB, Act::OWL, Act::DASH, Act::RUN, Act::PAUSE, Act::MAP };
        return a[c];
    }
    void press(int c) {
        if (c == RUN && runToggle && look_ == Look::GAME) { runOn_ = !runOn_; return; }
        if (c == MAP) { mapDone_ = false; return; }      // answers when the finger goes
        if (c == PAUSE && look_ == Look::GAME && isDown(MAP)) { chord = mapDone_ = true; return; }
        presses.push_back(actOf(c));
    }
    void refresh() {
        const uint32_t was = held;
        held = 0; stickOn_ = false; stickX_ = stickY_ = 0.0f;
        for (const auto& f : fingers_) {
            if (f.ctl < 0) continue;
            if (f.ctl != STICK) { if (f.ctl != RUN || !runToggle) held |= 1u << (int)actOf(f.ctl); continue; }
            float cx, cy, rad; at(STICK, cx, cy, rad);
            if (floating) { cx = stickCx_; cy = stickCy_; }
            float dx = (f.x - cx) / rad, dy = (f.y - cy) / rad;
            const float len = std::sqrt(dx * dx + dy * dy);
            stickOn_ = true;
            if (len > 0.22f) {                           // up / down want a clearer slant: walking must not crouch or climb
                if (std::fabs(dx) > 0.38f * len) held |= 1u << (int)(dx < 0 ? Act::LEFT : Act::RIGHT);
                if (std::fabs(dy) > 0.52f * len) held |= 1u << (int)(dy < 0 ? Act::UP : Act::DOWN);
            }
            const float k = len > 1.0f ? 1.0f / len : 1.0f;
            stickX_ = dx * k; stickY_ = dy * k;
        }
        if (runOn_) held |= 1u << (int)Act::RUN;
        for (int a = 0; a < 4; ++a) if ((held & ~was) & (1u << a)) { presses.push_back((Act)a); repeat_ = 0.0f; }
    }

    SDL_FRect editButton(int b) const {
        const float u = unit(), bh = u * 0.12f, y = h_ * 0.5f - bh / 2;
        const float ws[4] = { u * 0.13f, u * 0.13f, u * 0.28f, u * 0.24f }, gap = u * 0.025f;
        float total = gap * 3; for (float v : ws) total += v;
        float x = w_ * 0.5f - total / 2;
        for (int i = 0; i < b; ++i) x += ws[i] + gap;
        return { x, y, ws[b], bh };
    }
    void editFinger(int type, int64_t id, float x, float y) {
        if (type == 0 && editFingerId_ == -1) {
            for (int b = 0; b < 4; ++b) {
                const SDL_FRect q = editButton(b);
                if (x < q.x || x > q.x + q.w || y < q.y || y > q.y + q.h) continue;
                Ctl& k = lay()[sel_];
                if (b < 2) custom_[h_ > w_ ? 1 : 0] = true;
                if (b < 2) k.r = std::clamp(k.r * (b ? 1.1f : 1.0f / 1.1f), 0.035f, 0.30f);
                else if (b == 2) resetLayout();
                else { editing = false; save(file); release(); }
                return;
            }
            float bd = 1e9f; int hit = -1;
            for (int c = 0; c < COUNT; ++c) {
                float cx, cy, rad; at(c, cx, cy, rad);
                const float d = std::sqrt((x - cx) * (x - cx) + (y - cy) * (y - cy)) / rad;
                if (d < 1.25f && d < bd) { bd = d; hit = c; editDx_ = cx - x; editDy_ = cy - y; }
            }
            if (hit >= 0) { sel_ = hit; editFingerId_ = id; }
        } else if (id == editFingerId_) {
            if (type == 2) { editFingerId_ = -1; return; }
            Ctl& k = lay()[sel_];
            const float rad = k.r * unit() * size / 10.0f * 0.6f;      // at least most of it stays on the screen
            custom_[h_ > w_ ? 1 : 0] = true;
            k.x = std::clamp(x + editDx_, rad, std::max(rad, w_ - rad)) / w_;
            k.y = std::clamp(y + editDy_, rad, std::max(rad, h_ - rad)) / h_;
        }
    }

    // ---- pictures: 32 x 32 (cross and ring 48 x 48), drawn once in the menus' colours, scaled without smoothing
    enum { T_CROSS, T_RING, T_KNOB, T_JUMP, T_WHIP, T_SUB, T_OWL, T_DASH, T_RUN, T_PAUSE, T_MAP, T_A, T_B, T_Y, T_BLANK, T_COUNT };
    SDL_Texture* tex_[T_COUNT] = {};
    SDL_Renderer* made_ = nullptr;
public:
    void drop() { for (auto& t : tex_) { if (t) SDL_DestroyTexture(t); t = nullptr; } made_ = nullptr; }
private:
    static constexpr uint32_t kRim = 0xFFC4984A, kRimDark = 0xFF5C4222, kFill = 0xE60E0A1C, kFillHi = 0xE6241A38, kInk = 0xFFE6DCC8, kInkDark = 0xFF7E6A58;

    static void disc(std::vector<uint32_t>& p, int n, float cx, float cy, float r) {
        for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
            const float d = std::sqrt((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
            if (d > r) continue;
            p[(size_t)(y * n + x)] = d > r - 1.0f ? kRimDark : d > r - 2.2f ? kRim : (y < cy - r * 0.35f ? kFillHi : kFill);
        }
    }
    static void mask(std::vector<uint32_t>& p, int n, const char* const* m) {
        for (int y = 0; y < 16; ++y) for (int x = 0; m[y][x] && x < 16; ++x)
            if (m[y][x] != '.') p[(size_t)((y + 8) * n + x + 8)] = m[y][x] == '#' ? kInk : kInkDark;
    }
    void make(SDL_Renderer* r, int slot, const std::vector<uint32_t>& p, int n) {
        SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, n, n);
        if (!t) return;
        SDL_UpdateTexture(t, nullptr, p.data(), n * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
        tex_[slot] = t;
    }
    void build(SDL_Renderer* r) {
        if (made_ == r) return;
        drop(); made_ = r;
        static const char* const icons[T_BLANK - T_JUMP][16] = {
            { "................", ".......##.......", "......####......", ".....######.....", "....########....", "...####++####...", "..####.##.####..", "..+++.####.+++..",
              ".....######.....", "....########....", "...####++####...", "..####....####..", "..+++......+++..", "................", "................", "................" },   // jump
            { "................", "......#####.....", "....###+++###...", "...##+.....+##..", "...##.......##..", "...##...##..##..", "...+##.+##..##..", "....+####+..##..",
              ".....+++...###..", ".........####+..", ".......####+....", ".....###+++.....", "....###+........", "...###+.........", "..###+..........", "..++............" },   // whip
            { "................", ".......##.......", "......####......", ".......##+......", ".......##+......", "...#...##+..#...", "..############..", "..############+.",
              "...#+++##+++#+..", ".......##+......", ".......##+......", ".......##+......", ".......##+......", "......####+.....", ".......##+......", "................" },   // sub-weapon
            { "................", "..........#.....", "..........##....", "..###########...", "..############..", "..+++++++++##+..", "..........#+....", "..........+.....",
              ".....#..........", "....##..........", "...###########..", "..############..", "...##+++++++++..", "....#+..........", ".....+..........", "................" },   // the next weapon
            { "................", "................", ".......##....##.", "......##+...##+.", ".....##+...##+..", "....##+...##+...", "...##+...##+....", "..##+...##+.....",
              "..##....##......", "..+##...+##.....", "...+##...+##....", "....+##...+##...", ".....+##...+##..", "......+##...+##.", ".......++....++.", "................" },   // back dash
            { "................", "................", ".##....##.......", ".+##...+##......", "..+##...+##.....", "...+##...+##....", "....+##...+##...", ".....+##...+##..",
              "......##....##..", ".....##+...##+..", "....##+...##+...", "...##+...##+....", "..##+...##+.....", ".##+...##+......", ".++....++.......", "................" },   // run
            { "................", "................", "...####..####...", "...####+.####+..", "...####+.####+..", "...####+.####+..", "...####+.####+..", "...####+.####+..",
              "...####+.####+..", "...####+.####+..", "...####+.####+..", "...####+.####+..", "...####+.####+..", "....++++..++++..", "................", "................" },   // pause
            { "................", "................", ".###........###.", ".#..###..###..#.", ".#..#..##..#..#.", ".#..#..++..#..#.", ".#..#..++..#..#.", ".#..#..++..#..#.",
              ".#..#..++..#..#.", ".#..#..++..#..#.", ".#..#..++..#..#.", ".#..#..++..#..#.", ".###...##...###.", "....###..###....", "................", "................" },   // the map: a folded sheet
            { "................", "................", "......####......", ".....######.....", "....###++###....", "....##+..##+....", "....##+..##+....", "....##+..##+....",
              "....########....", "....########+...", "....##+++##+....", "....##+..##+....", "....##+..##+....", "....##+..##+....", ".....++...++....", "................" },   // A
            { "................", "................", "....#######.....", "....########....", "....##+++###....", "....##+..##+....", "....##+.###+....", "....#######+....",
              "....########....", "....##+++###....", "....##+...##+...", "....##+..###+...", "....########+...", "....#######+....", ".....+++++++....", "................" },   // B
            { "................", "................", "...##......##...", "...##+.....##+..", "...###....###+..", "....##+...##+...", "....###..###+...", ".....##++##+....",
              ".....######+....", "......####+.....", ".......##+......", ".......##+......", ".......##+......", ".......##+......", "........++......", "................" },   // Y
        };
        for (int i = T_JUMP; i < T_BLANK; ++i) {
            std::vector<uint32_t> p(32 * 32, 0);
            disc(p, 32, 16, 16, 16); mask(p, 32, icons[i - T_JUMP]); make(r, i, p, 32);
        }
        { std::vector<uint32_t> p(32 * 32, 0); disc(p, 32, 16, 16, 15); make(r, T_KNOB, p, 32); }
        { std::vector<uint32_t> p(32 * 32, 0); disc(p, 32, 16, 16, 16); make(r, T_BLANK, p, 32); }
        { std::vector<uint32_t> p(64 * 64, 0); disc(p, 64, 32, 32, 32); for (auto& v : p) if (v == kFill || v == kFillHi) v = 0x700E0A1C; make(r, T_RING, p, 64); }
        {   // cross: two bars with a rim, an arrow on each arm
            const int n = 64, a = 22, b = 42;
            std::vector<uint32_t> p((size_t)(n * n), 0);
            auto in = [&](int x, int y, int k) { return (x >= a + k && x < b - k && y >= k + 1 && y < n - 1 - k) || (y >= a + k && y < b - k && x >= k + 1 && x < n - 1 - k); };
            for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x) {
                if (!in(x, y, 0)) continue;
                p[(size_t)(y * n + x)] = !in(x, y, 1) ? kRimDark : !in(x, y, 2) ? kRim : (y < a ? kFillHi : kFill);
            }
            for (int k = 0; k < 6; ++k) for (int j = -k; j <= k; ++j) {
                const int c1 = 31 + j + (j >= 0 ? 0 : 0);
                p[(size_t)((7 + k) * n + c1)] = kInk; p[(size_t)((56 - k) * n + c1)] = kInk;
                p[(size_t)(c1 * n + 7 + k)] = kInk; p[(size_t)(c1 * n + 56 - k)] = kInk;
            }
            make(r, T_CROSS, p, n);
        }
    }
};
