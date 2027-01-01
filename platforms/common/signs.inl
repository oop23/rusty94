// Buttons drawn dot by dot, 14 x 14, all in the manner of the Vita's own (vita/buttons.cpp): a dark round button with a light rim and a coloured sign, six to a set:
// the lower, right, left and upper one (SDL's A, B, X, Y) and the two shoulders. In the text they are the letters U+E000 and on.
#include "platform.h"
#include <cstdlib>
#include <cstring>

namespace platform { namespace signs {
enum Set { PLAYSTATION, XBOX, NINTENDO };
constexpr int S = 14, PER_SET = 6;
inline uint32_t rgb(int c) { return 0xFF000000u | (uint32_t)(c & 255) << 16 | (uint32_t)(c & 0xFF00) | (uint32_t)(c >> 16 & 255); }

// `letters` of the shoulders: L R, L1 R1, LB RB
inline int sheet(std::vector<uint32_t>& px, const Set* sets, int count, const char* const (*shoulders)[2]) {
    static const char* const kSign[8][8] = {
        { "........", ".##..##.", "..####..", "...##...", "..####..", ".##..##.", ".#....#.", "........" },     // cross
        { "..####..", ".######.", "##....##", "##....##", "##....##", "##....##", ".######.", "..####.." },     // circle
        { "........", ".######.", ".#....#.", ".#....#.", ".#....#.", ".#....#.", ".######.", "........" },     // square
        { "...##...", "...##...", "..#..#..", "..#..#..", ".#....#.", "##....##", "########", "........" },     // triangle
        { "..####..", ".##..##.", ".##..##.", ".##..##.", ".######.", ".##..##.", ".##..##.", ".##..##." },     // A B X Y
        { ".#####..", ".##..##.", ".##..##.", ".#####..", ".##..##.", ".##..##.", ".##..##.", ".#####.." },
        { ".##..##.", ".##..##.", "..####..", "...##...", "...##...", "..####..", ".##..##.", ".##..##." },
        { ".##..##.", ".##..##.", ".##..##.", "..####..", "...##...", "...##...", "...##...", "...##..." } };
    static const int kInk[3][4] = { { 0x62B8FF, 0xFF6E6E, 0xF58CE0, 0x4EE892 }, { 0x6CE05A, 0xFF6458, 0x5CB0FF, 0xFFD23C }, { 0xFF6472, 0xFFD23C, 0x6CB4FF, 0x5CE68A } };
    static const struct { char c; const char* row[6]; } kSmall[] = {
        { 'L', { "##..", "##..", "##..", "##..", "##..", "####" } }, { 'R', { "###.", "#..#", "#..#", "###.", "#.#.", "#..#" } },
        { 'B', { "###.", "#..#", "###.", "#..#", "#..#", "###." } }, { '1', { ".##.", "###.", ".##.", ".##.", ".##.", "####" } } };
    const int across = S * PER_SET * count;
    px.assign((size_t)across * S, 0);
    for (int s = 0; s < count; ++s) for (int k = 0; k < PER_SET; ++k) {
        auto put = [&](int x, int y, uint32_t c) { px[(size_t)y * across + (s * PER_SET + k) * S + x] = c; };
        for (int y = 0; y < S; ++y) for (int x = 0; x < S; ++x) {
            const int dx = 2 * x - 13, dy = 2 * y - 13, d = dx * dx + dy * dy;
            if (k < 4) {
                if (d <= 172) put(x, y, rgb(d >= 132 ? 0x0E0C16 : d >= 98 ? 0x9EA6BC : y < 6 ? 0x2C3042 : 0x1A1C2A));
            } else if (y >= 2 && y <= 11 && !((x == 0 || x == 13) && (y == 2 || y == 11)))
                put(x, y, rgb(x == 0 || x == 13 || y == 2 || y == 11 ? 0xC4CCDC : 0x383E52));
        }
        if (k < 4) {
            const char* const* g = kSign[sets[s] == PLAYSTATION ? k : 4 + k];
            for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) if (g[y][x] == '#') put(3 + x, 3 + y, rgb(kInk[sets[s]][k]));
        } else {
            const char* t = shoulders[s][k - 4];
            const int n = (int)std::strlen(t), x0 = 7 - (n * 5 - 1) / 2 - (n == 2 ? 1 : 0);
            for (int i = 0; i < n; ++i) for (const auto& g : kSmall) if (g.c == t[i])
                for (int y = 0; y < 6; ++y) for (int x = 0; x < 4; ++x) if (g.row[y][x] == '#') put(x0 + i * 5 + x, 4 + y, rgb(0xF8FAFF));
        }
    }
    return PER_SET * count;
}

inline int place(int button) {                             // of a button within its set; -1: it has no sign
    switch (button) {
        case SDL_CONTROLLER_BUTTON_A: return 0;
        case SDL_CONTROLLER_BUTTON_B: return 1;
        case SDL_CONTROLLER_BUTTON_X: return 2;
        case SDL_CONTROLLER_BUTTON_Y: return 3;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return 4;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return 5;
        default: return -1;
    }
}
inline const char* sign(int set, int button) {
    static char text[4];
    const int k = place(button);
    if (k < 0) return nullptr;
    text[0] = '\xEE'; text[1] = '\x80'; text[2] = (char)(0x80 + set * PER_SET + k); text[3] = 0;
    return text;
}
} }
