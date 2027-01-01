#pragma once
#include "assets.h"
#include "image_file.h"
#include "letters.h"
#include "noise.h"
#include <SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <functional>
#include <string>
#include <vector>

// The computer of 1994 the launcher pretends to be: a tube, a text screen of 80 x 25, a picture screen of 640 x 400, keys, noises.
// Programs are written for it as they were then, one step after another; whoever waits calls frame(). A closed window ends all of
// them at once by the exception Quit.
struct Quit {};

struct Key {
    enum Code { NONE, CHAR, ENTER, ESC, UP, DOWN, LEFT, RIGHT, TAB, BACK, DEL, HOME, END, PGUP, PGDN, F1, F5 = F1 + 4, F10 = F1 + 9, CLICK, HOVER };
    int code = NONE;
    std::string text;                                        // CHAR: one letter, UTF-8
    int x = 0, y = 0;                                        // CLICK: dot of the screen in use
    explicit operator bool() const { return code != NONE; }
    char ch() const { return code == CHAR && text.size() == 1 ? (char)std::tolower((unsigned char)text[0]) : 0; }
};

class Machine {
public:
    static constexpr int TW = 720, TH = 400, PW = 640, PH = 400, COLS = 80, ROWS = 25;
    enum Mode { DARK, TEXT, PICTURE };
    Mode mode = DARK;
    Noise noise;
    SDL_Window* win = nullptr;
    SDL_Renderer* r = nullptr;
    double now = 0;                                          // seconds since the start
    bool testing = false;
    uint32_t pal[16];
    int cx = 0, cy = 0;                                      // the cursor
    bool cursor = false;
    uint8_t ink = 0x07;
    std::function<void()> paint;                             // draws the picture screen
    std::function<void(float)> each;                         // called once a frame: seconds gone
    std::function<void()> over;                              // draws dots over the text screen (720 x 400)

    // ---- power
    bool open(const char* title, bool full) {
        testing = std::getenv("RUSTY_DOS_SCRIPT") != nullptr;
        win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 960, 720, SDL_WINDOW_RESIZABLE | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
        if (!win) return false;
        r = SDL_CreateRenderer(win, -1, testing ? SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE : SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_TARGETTEXTURE);
        if (!r) r = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE | SDL_RENDERER_TARGETTEXTURE);
        if (!r) return false;
        text_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, TW, TH);
        pic_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, PW, PH);
        dots_.resize((size_t)TW * TH);
        for (int i = 0; i < SDL_NumJoysticks() && !pad_; ++i) if (SDL_IsGameController(i)) pad_ = SDL_GameControllerOpen(i);
        colours(); cls();
        noise.start(testing);
        last_ = SDL_GetPerformanceCounter();
        if (testing) readScript(std::getenv("RUSTY_DOS_SCRIPT"));
        SDL_StartTextInput();
        return true;
    }
    void close() {
        noise.stop();
        if (big_) SDL_DestroyTexture(big_);
        if (r) SDL_DestroyRenderer(r);
        if (win) SDL_DestroyWindow(win);
        r = nullptr; win = nullptr;
    }
    void fullScreen(bool on) { SDL_SetWindowFullscreen(win, on ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); }
    bool isFull() const { return (SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN) != 0; }
    void warm(double from) { tube_ = from; }                 // the tube lights up from a line

    // ---- time and keys
    void frame() {
        events();
        show();
        if (testing) { now += 1.0 / 60; if (each) each(1.0f / 60); runScript(); return; }
        const Uint64 t = SDL_GetPerformanceCounter();
        double d = (double)(t - last_) / (double)SDL_GetPerformanceFrequency();
        if (d < .004) { SDL_Delay(8); d += .008; }           // no refresh to wait for: a hidden window, a software screen
        last_ = SDL_GetPerformanceCounter();
        now += std::min(d, .1);
        if (each) each((float)std::min(d, .1));
    }
    void wait(double sec) { const double end = now + (hurry ? std::min(sec, .02) : sec); while (now < end) { frame(); if (canSkip && !keys_.empty()) { hurry = true; keys_.clear(); break; } } }
    bool canSkip = false, hurry = false;                     // a key hurries the start on
    Key peek() { if (keys_.empty()) return {}; Key k = keys_.front(); keys_.pop_front(); return k; }
    Key ask(bool hover = false) {                            // hover: also when the mouse goes to another letter of the text screen
        moved_ = false;
        for (;;) { if (Key k = peek()) return k; if (hover && moved_) { Key k; k.code = Key::HOVER; k.x = mx; k.y = my; return k; } frame(); }
    }
    void forget() { keys_.clear(); }
    int mx = -1, my = -1;                                    // the mouse, in dots of the screen in use
    bool mouse = false, held = false;                        // seen since the last key; its button is down

    // ---- the text screen
    static int glyph(uint32_t cp) {
        const Letter* e = kLetters + SDL_arraysize(kLetters);
        const Letter* i = std::lower_bound(kLetters, e, cp, [](const Letter& l, uint32_t c) { return l.code < c; });
        return i != e && i->code == cp ? (int)(i - kLetters) : 0;
    }
    void colours() {
        static const uint32_t k[16] = { 0x000000, 0x0000AA, 0x00AA00, 0x00AAAA, 0xAA0000, 0xAA00AA, 0xAA5500, 0xAAAAAA, 0x555555, 0x5555FF, 0x55FF55, 0x55FFFF, 0xFF5555, 0xFF55FF, 0xFFFF55, 0xFFFFFF };
        for (int i = 0; i < 16; ++i) pal[i] = 0xFF000000u | k[i];
    }
    struct Cell { uint16_t g = 0; uint8_t a = 7; };
    Cell cell[ROWS][COLS];
    void cls(uint8_t a = 0x07, uint32_t cp = ' ') { const uint16_t g = (uint16_t)glyph(cp); for (auto& l : cell) for (Cell& c : l) c = { g, a }; cx = cy = 0; ink = a; }
    void put(int x, int y, uint32_t cp, uint8_t a) { if (x >= 0 && y >= 0 && x < COLS && y < ROWS) cell[y][x] = { (uint16_t)glyph(cp), a }; }
    static int width(const std::string& s) { return (int)BitmapFont::decodeUtf8Public(s).size(); }
    int at(int x, int y, const std::string& s, uint8_t a) { for (uint32_t c : BitmapFont::decodeUtf8Public(s)) put(x++, y, c, a); return x; }
    void middle(int x, int w, int y, const std::string& s, uint8_t a) { at(x + (w - width(s)) / 2, y, s, a); }
    void fill(int x, int y, int w, int h, uint32_t cp, uint8_t a) { for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) put(x + i, y + j, cp, a); }
    void tint(int x, int y, int w, int h, uint8_t a) { for (int j = std::max(0, y); j < std::min(ROWS, y + h); ++j) for (int i = std::max(0, x); i < std::min(COLS, x + w); ++i) cell[j][i].a = a; }
    void box(int x, int y, int w, int h, uint8_t a, bool twice = true, bool shade = true) {
        if (shade) { tint(x + 2, y + h, w, 1, 0x08); tint(x + w, y + 1, 2, h, 0x08); }
        const uint32_t* q; static const uint32_t D[6] = { 0x2554, 0x2557, 0x255A, 0x255D, 0x2550, 0x2551 }, S[6] = { 0x250C, 0x2510, 0x2514, 0x2518, 0x2500, 0x2502 };
        q = twice ? D : S;
        fill(x, y, w, h, ' ', a);
        for (int i = 1; i < w - 1; ++i) { put(x + i, y, q[4], a); put(x + i, y + h - 1, q[4], a); }
        for (int j = 1; j < h - 1; ++j) { put(x, y + j, q[5], a); put(x + w - 1, y + j, q[5], a); }
        put(x, y, q[0], a); put(x + w - 1, y, q[1], a); put(x, y + h - 1, q[2], a); put(x + w - 1, y + h - 1, q[3], a);
    }
    // printing as DOS does it, with the picture rolling up
    void newline() { cx = 0; if (++cy >= ROWS) { cy = ROWS - 1; for (int y = 0; y < ROWS - 1; ++y) std::copy(cell[y + 1], cell[y + 1] + COLS, cell[y]); for (Cell& c : cell[ROWS - 1]) c = { (uint16_t)glyph(' '), ink }; } }
    void print(const std::string& s) { for (uint32_t c : BitmapFont::decodeUtf8Public(s)) { if (c == '\n') { newline(); continue; } if (cx >= COLS) newline(); put(cx++, cy, c, ink); } }
    void print(const std::string& s, uint8_t a) { const uint8_t was = ink; ink = a; print(s); ink = was; }
    void type(const std::string& s, double each = .075) {    // somebody at the keys
        for (uint32_t c : BitmapFont::decodeUtf8Public(s)) { wait(each * (.6 + .8 * ((c * 37 + (uint32_t)cx * 11) % 10) / 10)); noise.key(); put(cx++, cy, c, ink); }
        wait(.25); noise.key();
    }
    std::vector<Cell> keep() const { return std::vector<Cell>(&cell[0][0], &cell[0][0] + COLS * ROWS); }
    void bring(const std::vector<Cell>& k) { std::copy(k.begin(), k.end(), &cell[0][0]); }

    // ---- dots
    void dots(const ImageFile& im, int x, int y) {           // over the text screen
        const uint32_t* p = reinterpret_cast<const uint32_t*>(im.px.data());
        for (int j = 0; j < (int)im.h; ++j) for (int i = 0; i < (int)im.w; ++i) {
            const uint32_t c = p[(size_t)j * im.w + i];
            if (c >> 24 && x + i >= 0 && y + j >= 0 && x + i < TW && y + j < TH) dots_[(size_t)(y + j) * TW + x + i] = 0xFF000000u | (c & 255) << 16 | (c & 0xFF00) | (c >> 16 & 255);
        }
    }
    SDL_Texture* texture(const std::string& path, int* w = nullptr, int* h = nullptr) {
        ImageFile im;
        if (!loadImage(path, im)) return nullptr;
        SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, (int)im.w, (int)im.h);
        if (!t) return nullptr;
        SDL_UpdateTexture(t, nullptr, im.px.data(), (int)im.w * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest);
        if (w) *w = (int)im.w;
        if (h) *h = (int)im.h;
        return t;
    }

private:
    SDL_Texture *text_ = nullptr, *pic_ = nullptr, *big_ = nullptr;
    int bigW_ = 0, bigH_ = 0;
    std::vector<uint32_t> dots_;
    std::deque<Key> keys_;
    SDL_GameController* pad_ = nullptr;
    Uint64 last_ = 0;
    double tube_ = -9;
    bool moved_ = false;
    SDL_Rect view_{ 0, 0, 960, 720 };
    struct Step { double t; std::string what, arg; };
    std::deque<Step> script_;

    void push(int code) { Key k; k.code = code; if (keys_.size() < 16) keys_.push_back(k); }
    void events() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) throw Quit{};
            if (e.type == SDL_MOUSEBUTTONUP) held = false;
            if (e.type == SDL_KEYDOWN) {
                mouse = false;
                const SDL_Keycode k = e.key.keysym.sym;
                if (k == SDLK_F11 || (k == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))) { if (!e.key.repeat) fullScreen(!isFull()); continue; }
                static const std::pair<SDL_Keycode, int> kMap[] = { { SDLK_RETURN, Key::ENTER }, { SDLK_KP_ENTER, Key::ENTER }, { SDLK_ESCAPE, Key::ESC }, { SDLK_UP, Key::UP }, { SDLK_DOWN, Key::DOWN }, { SDLK_LEFT, Key::LEFT },
                    { SDLK_RIGHT, Key::RIGHT }, { SDLK_TAB, Key::TAB }, { SDLK_BACKSPACE, Key::BACK }, { SDLK_DELETE, Key::DEL }, { SDLK_HOME, Key::HOME }, { SDLK_END, Key::END }, { SDLK_PAGEUP, Key::PGUP }, { SDLK_PAGEDOWN, Key::PGDN } };
                for (const auto& m : kMap) if (m.first == k) push(m.second);
                if (k >= SDLK_F1 && k <= SDLK_F10) push(Key::F1 + (int)(k - SDLK_F1));
            } else if (e.type == SDL_TEXTINPUT) {
                Key k; k.code = Key::CHAR; k.text = e.text.text;
                if (keys_.size() < 16) keys_.push_back(k);
            } else if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                switch (e.cbutton.button) {
                    case SDL_CONTROLLER_BUTTON_A: case SDL_CONTROLLER_BUTTON_START: push(Key::ENTER); break;
                    case SDL_CONTROLLER_BUTTON_B: case SDL_CONTROLLER_BUTTON_BACK: push(Key::ESC); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: push(Key::UP); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: push(Key::DOWN); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: push(Key::LEFT); break;
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: push(Key::RIGHT); break;
                    default: break;
                }
            } else if (e.type == SDL_CONTROLLERDEVICEADDED && !pad_) pad_ = SDL_GameControllerOpen(e.cdevice.which);
            else if (e.type == SDL_MOUSEMOTION || (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)) {
                const SDL_Point was{ mx, my };
                const int x = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, y = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
                int ww = 1, wh = 1, rw = 1, rh = 1; SDL_GetWindowSize(win, &ww, &wh); SDL_GetRendererOutputSize(r, &rw, &rh);
                const int w = mode == PICTURE ? PW : TW, h = mode == PICTURE ? PH : TH;
                mx = (x * rw / std::max(1, ww) - view_.x) * w / std::max(1, view_.w); my = (y * rh / std::max(1, wh) - view_.y) * h / std::max(1, view_.h);
                if (mx / 9 != was.x / 9 || my / 16 != was.y / 16) moved_ = true;
                mouse = mx >= 0 && my >= 0 && mx < w && my < h;
                if (e.type == SDL_MOUSEBUTTONDOWN) held = true;
                if (e.type == SDL_MOUSEBUTTONDOWN && mx >= 0 && my >= 0 && mx < w && my < h) { Key k; k.code = Key::CLICK; k.x = mx; k.y = my; keys_.push_back(k); }
            }
        }
    }
    void drawText() {
        for (int y = 0; y < ROWS; ++y) for (int x = 0; x < COLS; ++x) {
            const Cell& c = cell[y][x];
            const Letter& l = kLetters[c.g];
            uint32_t f = pal[c.a & 15], b = pal[c.a >> 4];
            const bool wide = l.code >= 0x2500 && l.code < 0x25A0;         // the card copies the eighth column of these into the ninth
            for (int j = 0; j < 16; ++j) {
                uint32_t* p = &dots_[(size_t)(y * 16 + j) * TW + x * 9];
                const uint8_t bits = l.row[j];
                for (int i = 0; i < 8; ++i) p[i] = bits & (0x80 >> i) ? f : b;
                p[8] = wide && (bits & 1) ? f : b;
            }
        }
        if (cursor && std::fmod(now, .53) < .27 && cx < COLS) for (int j = 13; j < 15; ++j) std::fill_n(&dots_[(size_t)(cy * 16 + j) * TW + cx * 9], 9, pal[ink & 15]);
        if (mouse && !cursor) { const int x = mx / 9, y = my / 16; if (x < COLS && y < ROWS) for (int j = 0; j < 16; ++j) for (int i = 0; i < 9; ++i) dots_[(size_t)(y * 16 + j) * TW + x * 9 + i] ^= 0xFFFFFF; }   // the mouse of a text screen: one letter turned inside out
        if (over) over();
        SDL_UpdateTexture(text_, nullptr, dots_.data(), TW * 4);
    }
    void show() {
        int rw = 960, rh = 720; SDL_GetRendererOutputSize(r, &rw, &rh);
        view_.h = std::min(rh, rw * 3 / 4); view_.w = view_.h * 4 / 3; view_.x = (rw - view_.w) / 2; view_.y = (rh - view_.h) / 2;
        if (const int want = !(mouse && (mode == PICTURE || (mode == TEXT && !cursor))); want != SDL_ShowCursor(SDL_QUERY)) SDL_ShowCursor(want);   // the programs draw their own
        SDL_Texture* src = nullptr; int w = TW;
        if (mode == TEXT) { drawText(); src = text_; }
        else if (mode == PICTURE) {
            w = PW; src = pic_;
            SDL_SetRenderTarget(r, pic_);
            SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r);
            if (paint) paint();
        }
        SDL_SetRenderTarget(r, nullptr);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255); SDL_RenderClear(r);
        if (src) {
            // whole dots first, then softly to the size of the window: even dots without a blur
            const int bw = w * std::clamp((view_.w + w - 1) / w, 1, 5), bh = 400 * std::clamp((view_.h + 399) / 400, 1, 7);
            if (!big_ || bw != bigW_ || bh != bigH_) { if (big_) SDL_DestroyTexture(big_); big_ = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, bw, bh); bigW_ = bw; bigH_ = bh; if (big_) SDL_SetTextureScaleMode(big_, SDL_ScaleModeLinear); }
            SDL_SetTextureScaleMode(src, SDL_ScaleModeNearest);
            SDL_Rect to = view_;
            const double t = now - tube_;
            if (t < .34) { const double q = std::max(0.0, t / .34); to.h = std::max(2, (int)(view_.h * q * q)); to.w = std::max(8, (int)(view_.w * std::min(1.0, q * 2.4))); to.x = view_.x + (view_.w - to.w) / 2; to.y = view_.y + (view_.h - to.h) / 2; }
            if (big_ && SDL_SetRenderTarget(r, big_) == 0) { SDL_RenderCopy(r, src, nullptr, nullptr); SDL_SetRenderTarget(r, nullptr); src = big_; }
            SDL_RenderCopy(r, src, nullptr, &to);
            if (t < .5) { SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_ADD); const Uint8 g = (Uint8)(110 * (1 - t / .5)); SDL_SetRenderDrawColor(r, g, g, (Uint8)(g + 20), 255); SDL_RenderFillRect(r, &to); SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE); }
        }
        if (!shot_.empty()) shoot();
        SDL_RenderPresent(r);
    }

    // ---- tests: RUSTY_DOS_SCRIPT = "1.5 shot a.bmp;2 key ENTER;3 text abc;9 quit x"
    std::string shot_;
    void shoot() {
        int w, h; SDL_GetRendererOutputSize(r, &w, &h);
        if (SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888)) { if (SDL_RenderReadPixels(r, nullptr, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0) SDL_SaveBMP(s, shot_.c_str()); SDL_FreeSurface(s); }
        shot_.clear();
    }
    void readScript(std::string s) {
        for (size_t p = 0; p < s.size();) {
            const size_t e = std::min(s.find(';', p), s.size()); const std::string l = s.substr(p, e - p); p = e + 1;
            const size_t a = l.find(' '), b = a == std::string::npos ? a : l.find(' ', a + 1);
            if (b != std::string::npos) script_.push_back({ std::atof(l.c_str()), l.substr(a + 1, b - a - 1), l.substr(b + 1) });
        }
    }
    void runScript() {
        while (!script_.empty() && script_.front().t <= now) {
            const Step s = script_.front(); script_.pop_front();
            if (s.what == "quit") throw Quit{};
            if (s.what == "shot") shot_ = s.arg;
            if (s.what == "mouse" || s.what == "click") { std::sscanf(s.arg.c_str(), "%d,%d", &mx, &my); mouse = moved_ = true; if (s.what == "click") { Key k; k.code = Key::CLICK; k.x = mx; k.y = my; keys_.push_back(k); } }
            if (s.what == "text") for (char c : s.arg) { Key k; k.code = Key::CHAR; k.text = std::string(1, c); keys_.push_back(k); }
            if (s.what == "key") { static const char* n[] = { "", "", "ENTER", "ESC", "UP", "DOWN", "LEFT", "RIGHT", "TAB", "BACK", "DEL", "HOME", "END", "PGUP", "PGDN", "F1", "F2", "F3", "F4", "F5" }; for (int i = 2; i < 20; ++i) if (s.arg == n[i]) push(i); }
        }
        if (script_.empty() && now > 600) throw Quit{};
    }
};
