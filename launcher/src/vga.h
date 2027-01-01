#pragma once
#include "machine.h"
#include <map>

// The window kit of the setup program: 640 x 400 dots, the letters of the card (8 x 16), a small fixed set of colours, everything
// between them made of a chequer of dots. After the setup programs of 1993-95: a wall of tiles, framed windows with a title bar,
// sunken fields, bars of blocks, round and square marks, a letter of its own for every button, a line of keys at the bottom.
class Vga {
public:
    enum Colour { BLACK, IND0, IND1, IND2, IND3, IND4, CRIM0, CRIM1, CRIM2, CRIM3, CRIM4, GOLD0, GOLD1, GOLD2, GOLD3, STEEL1, STEEL2, STEEL3, WHITE, GREEN0, GREEN, CYAN, BLUE0, BLUE, BLUE2, COLOURS };
    static SDL_Color rgb(int c) {
        static const uint32_t k[COLOURS] = { 0x000000, 0x0C0818, 0x141028, 0x20183C, 0x34285C, 0x504084, 0x340814, 0x58101C, 0x841828, 0xB82430, 0xE85454, 0x482C10, 0x8C6024, 0xC89C40, 0xF0DC84, 0x444C60, 0x78849C, 0xC0C8DC, 0xFCFCF8, 0x105018, 0x54E054, 0x54E0E0, 0x102C70, 0x2458B8, 0x68A0F0 };
        return { (Uint8)(k[c] >> 16), (Uint8)(k[c] >> 8), (Uint8)k[c], 255 };
    }
    SDL_Renderer* r = nullptr;
    void open(SDL_Renderer* to) {
        r = to;
        const int n = (int)SDL_arraysize(kLetters);
        std::vector<uint32_t> px((size_t)n * 8 * 16), grid(640 * 400);
        for (int i = 0; i < n; ++i) for (int y = 0; y < 16; ++y) for (int x = 0; x < 8; ++x) px[(size_t)y * n * 8 + i * 8 + x] = kLetters[i].row[y] & (0x80 >> x) ? 0xFFFFFFFFu : 0;
        for (int y = 0; y < 400; ++y) for (int x = 0; x < 640; ++x) grid[(size_t)y * 640 + x] = (x + y) & 1 ? 0xFFFFFFFFu : 0;
        text_ = make(n * 8, 16, px); grid_ = make(640, 400, grid);
    }
    void close() { for (SDL_Texture* t : { text_, grid_ }) if (t) SDL_DestroyTexture(t); text_ = grid_ = nullptr; }

    void fill(int x, int y, int w, int h, int c) { if (w <= 0 || h <= 0) return; const SDL_Color q = rgb(c); const SDL_Rect d{ x, y, w, h }; SDL_SetRenderDrawColor(r, q.r, q.g, q.b, 255); SDL_RenderFillRect(r, &d); }
    void mix(int x, int y, int w, int h, int a, int b) {     // two colours, dot by dot
        if (w <= 0 || h <= 0) return;
        fill(x, y, w, h, a);
        const SDL_Color q = rgb(b); const SDL_Rect d{ x, y, w, h };
        SDL_SetTextureColorMod(grid_, q.r, q.g, q.b); SDL_RenderCopy(r, grid_, &d, &d);
    }
    void edge(int x, int y, int w, int h, int lit, int dark) { fill(x, y, w, 1, lit); fill(x, y, 1, h, lit); fill(x, y + h - 1, w, 1, dark); fill(x + w - 1, y, 1, h, dark); }

    // ---- letters. '&' stands before the letter that works as a key
    static int width(const std::string& s) { int n = 0; for (uint32_t c : BitmapFont::decodeUtf8Public(s)) n += c != '&'; return n * 8; }
    int text(int x, int y, const std::string& s, int c, int key = -1, int y0 = 0, int y1 = 16) {
        const auto cp = BitmapFont::decodeUtf8Public(s);
        for (int pass = 0; pass < 2; ++pass) {               // a shadow of one dot, then the letters
            int at = x; bool hot = false;
            for (uint32_t u : cp) {
                if (u == '&') { hot = true; continue; }
                const SDL_Color q = rgb(!pass ? (int)BLACK : hot && key >= 0 ? key : c); hot = false;
                const SDL_Rect a{ Machine::glyph(u) * 8, y0, 8, y1 - y0 }, d{ at + !pass, y + y0 + !pass, 8, y1 - y0 };
                SDL_SetTextureColorMod(text_, q.r, q.g, q.b); SDL_RenderCopy(r, text_, &a, &d); at += 8;
            }
        }
        return x + width(s);
    }
    void middle(int x, int y, const std::string& s, int c, int key = -1) { text(x - width(s) / 2, y, s, c, key); }
    void right(int x, int y, const std::string& s, int c) { text(x - width(s), y, s, c); }
    static std::vector<std::string> wrap(const std::string& t, int cols) {
        std::vector<std::string> out;
        for (size_t a = 0; a <= t.size();) {
            const size_t e = std::min(t.find('\n', a), t.size()); std::string line; int n = 0;
            for (size_t b = a; b < e;) {
                const size_t f = std::min(t.find(' ', b), e); const std::string word = t.substr(b, f - b); const int k = width(word) / 8;
                if (n && n + 1 + k > cols) { out.push_back(line); line.clear(); n = 0; }
                if (n || (b > a && word.empty())) { line += ' '; ++n; }
                line += word; n += k; b = f + 1;
            }
            out.push_back(line); a = e + 1;
        }
        return out;
    }
    int lines(int x, int y, int w, const std::string& t, int c, int step = 16) { for (const std::string& l : wrap(t, w / 8)) { text(x, y, l, c); y += step; } return y; }   // below the last line

    // ---- windows and fields
    void window(int x, int y, int w, int h, const std::string& name) {
        for (int i = 0; i < 6; ++i) shade(x + 6, y + h + i, w), shadeDown(x + w + i, y + 6, h - 6);
        fill(x, y, w, h, BLACK); mix(x + 3, y + 3, w - 6, h - 6, IND1, IND0);
        edge(x + 1, y + 1, w - 2, h - 2, GOLD2, GOLD0); edge(x + 2, y + 2, w - 4, h - 4, GOLD1, BLACK);
        const int bx = x + 6, by = y + 6, bw = w - 12;
        fill(bx, by, bw, 22, BLACK); fill(bx + 1, by + 1, bw - 2, 20, CRIM1);
        fill(bx + 1, by + 1, bw - 2, 2, CRIM2); mix(bx + 1, by + 3, bw - 2, 4, CRIM2, CRIM1); mix(bx + 1, by + 14, bw - 2, 4, CRIM1, CRIM0); fill(bx + 1, by + 18, bw - 2, 3, CRIM0);
        edge(bx + 1, by + 1, bw - 2, 20, GOLD2, GOLD0);
        const int tx = x + (w - width(name)) / 2;            // struck in three tones, as if in metal, and a dot thicker
        text(tx, by + 3, name, WHITE); text(tx + 1, by + 3, name, GOLD2); text(tx, by + 3, name, WHITE, -1, 0, 6); text(tx, by + 3, name, GOLD3, -1, 6, 10); text(tx, by + 3, name, GOLD2, -1, 10, 16);
        for (int side : { bx + 12, bx + bw - 13 }) for (int d = -5; d <= 5; ++d) { const int k = 5 - std::abs(d); fill(side - k, by + 11 + d, 2 * k + 1, 1, d < 0 ? GOLD3 : GOLD1); if (k > 1) fill(side - k + 1, by + 11 + d, 2 * k - 1, 1, CRIM3); }
    }
    void group(int x, int y, int w, int h, const std::string& name) {                // a part of the page with its name and a rule under it
        mix(x + 1, y + 1, w - 2, h - 2, IND0, BLACK); edge(x, y, w, h, IND4, BLACK); edge(x + 1, y + 1, w - 2, h - 2, BLACK, IND3);
        if (!name.empty()) { text(x + 10, y + 5, name, GOLD3); fill(x + 10, y + 23, w - 20, 1, GOLD0); }
    }
    void well(int x, int y, int w, int h, int in = BLACK) { fill(x, y, w, h, in); edge(x, y, w, h, BLACK, IND4); edge(x + 1, y + 1, w - 2, h - 2, IND2, IND3); }
    void button(SDL_Rect q, const std::string& name, bool on, bool hot, bool down, bool chief) {
        const int body = !on ? IND1 : chief ? (hot ? CRIM3 : CRIM2) : hot ? IND4 : IND3, high = !on ? IND2 : chief ? (hot ? CRIM4 : CRIM3) : hot ? STEEL1 : IND4, low = !on ? IND1 : chief ? (hot ? CRIM2 : CRIM1) : hot ? IND3 : IND2;
        fill(q.x, q.y, q.w, q.h, BLACK); fill(q.x + 1, q.y + 1, q.w - 2, q.h - 2, body);
        mix(q.x + 3, q.y + 3, q.w - 6, 3, down ? low : high, body); mix(q.x + 3, q.y + q.h - 6, q.w - 6, 3, body, down ? body : low);
        edge(q.x + 1, q.y + 1, q.w - 2, q.h - 2, down ? (int)BLACK : hot ? (int)GOLD3 : on ? (int)STEEL2 : (int)IND3, down ? (int)GOLD1 : hot ? (int)GOLD1 : (int)BLACK);
        edge(q.x + 2, q.y + 2, q.w - 4, q.h - 4, down ? low : hot ? (int)GOLD2 : high, down ? high : hot ? (int)GOLD0 : (int)IND0);
        const int d = down ? 1 : 0;
        middle(q.x + q.w / 2 + d, q.y + (q.h - 16) / 2 + d, name, !on ? STEEL1 : hot ? WHITE : STEEL3, on ? GOLD3 : -1);
    }
    void radio(int x, int y, const std::string& name, bool set, bool hot) {
        static const char* k[12] = { "....DDDD....", "..DD....DD..", ".D........D.", ".D........H.", "D..........H", "D..........H", "D..........H", "D..........H", ".D........H.", ".H........H.", "..HH....HH..", "....HHHH...." };
        for (int j = 0; j < 12; ++j) for (int i = 0; i < 12; ++i) if (k[j][i] != '.') fill(x + i, y + 2 + j, 1, 1, k[j][i] == 'D' ? STEEL1 : hot ? GOLD3 : STEEL2);
        if (set) { fill(x + 4, y + 5, 4, 6, GOLD2); fill(x + 3, y + 6, 6, 4, GOLD2); fill(x + 4, y + 6, 2, 2, GOLD3); }
        label(x + 20, y, name, set, hot);
    }
    void check(int x, int y, const std::string& name, bool set, bool hot) {
        well(x, y + 1, 14, 14);
        if (set) { for (int i = 0; i < 3; ++i) fill(x + 3 + i, y + 7 + i, 2, 2, GOLD3); for (int i = 0; i < 5; ++i) fill(x + 5 + i, y + 9 - i, 2, 2, GOLD3); }
        label(x + 20, y, name, set, hot);
    }
    void bar(int x, int y, int w, int h, double part, int hi, int mid, int lo) {     // blocks, never half of one
        well(x, y, w, h, IND0);
        const int n = (w - 6) / 11, lit = part >= .999 ? n : (int)(part * n), x0 = x + (w - n * 11 + 1) / 2;
        for (int i = 0; i < n; ++i) {
            const int bx = x0 + i * 11;
            if (i >= lit) { fill(bx, y + 4, 10, h - 8, IND1); continue; }
            fill(bx, y + 4, 10, h - 8, mid); edge(bx, y + 4, 10, h - 8, hi, lo);
        }
    }
    void lamp(int x, int y, const std::string& name, bool on, int lit) { fill(x, y + 4, 9, 9, BLACK); fill(x + 1, y + 5, 7, 7, on ? lit : (int)IND2); if (on) fill(x + 2, y + 6, 2, 2, WHITE); text(x + 15, y, name, on ? STEEL3 : STEEL1); }
    void footer(const std::string& s) { fill(0, 384, 640, 16, STEEL2); int x = 8; const auto cp = BitmapFont::decodeUtf8Public(s); bool key = true; for (uint32_t u : cp) { if (u == '|') { key = !key; continue; } const SDL_Color q = rgb(key ? CRIM1 : BLACK); const SDL_Rect a{ Machine::glyph(u) * 8, 0, 8, 16 }, d{ x, 384, 8, 16 }; SDL_SetTextureColorMod(text_, q.r, q.g, q.b); SDL_RenderCopy(r, text_, &a, &d); x += 8; } }

    void pointer(int x, int y, bool busy) {
        static const char* kArrow[16] = { "X", "XX", "X.X", "X..X", "X...X", "X....X", "X.....X", "X......X", "X.......X", "X.....XXXX", "X..X..X", "X.X X..X", "XX  X..X", "X    X..X", "     X..X", "      XX" };
        static const char* kGlass[16] = { "XXXXXXXXXXXX", "X..........X", "XXXXXXXXXXXX", " X........X", " X........X", " X.X.X.X..X", "  X.X.X..X", "   X.X..X", "   X..X.X", "  X...X..X", " X....X...X", " X...X.X..X", " X..X.X.X.X", "XXXXXXXXXXXX", "X..........X", "XXXXXXXXXXXX" };
        for (int j = 0; j < 16; ++j) for (int i = 0; (busy ? kGlass : kArrow)[j][i]; ++i) { const char c = (busy ? kGlass : kArrow)[j][i]; if (c != ' ') fill(x + i, y + j, 1, 1, c == 'X' ? BLACK : WHITE); }
    }

private:
    SDL_Texture *text_ = nullptr, *grid_ = nullptr;
    SDL_Texture* make(int w, int h, const std::vector<uint32_t>& px) {
        SDL_Texture* t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
        if (t) { SDL_UpdateTexture(t, nullptr, px.data(), w * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeNearest); }
        return t;
    }
    void dark(const SDL_Rect& d) { SDL_SetTextureColorMod(grid_, 0, 0, 0); SDL_RenderCopy(r, grid_, &d, &d); }
    void shade(int x, int y, int w) { if (y < 400) dark({ x, y, std::min(w, 640 - x), 1 }); }
    void shadeDown(int x, int y, int h) { if (x < 640) dark({ x, y, 1, std::min(h, 400 - y) }); }
    void label(int x, int y, const std::string& s, bool set, bool hot) { if (hot) fill(x - 3, y, width(s) + 6, 16, IND3); text(x, y, s, hot ? GOLD3 : set ? WHITE : STEEL3, hot ? WHITE : GOLD3); }
};
