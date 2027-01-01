// The six buttons of the PS Vita drawn dot by dot: cross, circle, square, triangle, L, R (letters U+E000..U+E005)
#include "platform.h"

namespace platform {
int buttonSheet(std::vector<uint32_t>& px) {
    constexpr int IW = 14, IH = 14, N = 6;
    px.assign(IW * N * IH, 0);
    auto put = [&](int icon, int x, int y, uint32_t rgba) {
        if (x >= 0 && x < IW && y >= 0 && y < IH) px[(size_t)y * (IW * N) + icon * IW + x] = rgba;
    };
    auto pack = [](uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) -> uint32_t {
        return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
    };
    const uint32_t cOutline = pack(14, 12, 22);
    const uint32_t cRim     = pack(158, 166, 188);
    const uint32_t cFaceTop = pack(44, 48, 66);
    const uint32_t cFaceBot = pack(26, 28, 42);
    // Face buttons 0..3: dark circular PlayStation shell
    for (int ic = 0; ic < 4; ++ic) {
        for (int y = 0; y < IH; ++y) {
            for (int x = 0; x < IW; ++x) {
                const float dx = x - 6.5f, dy = y - 6.5f, d2 = dx * dx + dy * dy;
                if (d2 <= 43.0f) {
                    if (d2 >= 33.0f) put(ic, x, y, cOutline);
                    else if (d2 >= 24.5f) put(ic, x, y, cRim);
                    else put(ic, x, y, y < 6 ? cFaceTop : cFaceBot);
                }
            }
        }
    }
    // 0: Cross (blue #62B8FF)
    const uint32_t cCross = pack(98, 184, 255);
    for (int i = 4; i <= 9; ++i) {
        put(0, i, i, cCross); put(0, 13 - i, i, cCross);
        if (i < 9) { put(0, i + 1, i, cCross); put(0, 12 - i, i, cCross); }
    }
    // 1: Circle (coral-red #FF6E6E)
    const uint32_t cCirc = pack(255, 110, 110);
    for (int y = 3; y <= 10; ++y) for (int x = 3; x <= 10; ++x) {
        const float dx = x - 6.5f, dy = y - 6.5f, d2 = dx * dx + dy * dy;
        if (d2 >= 6.5f && d2 <= 14.5f) put(1, x, y, cCirc);
    }
    // 2: Square (pink #F58CE0)
    const uint32_t cSq = pack(245, 140, 224);
    for (int i = 4; i <= 9; ++i) {
        put(2, i, 4, cSq); put(2, i, 9, cSq);
        put(2, 4, i, cSq); put(2, 9, i, cSq);
    }
    // 3: Triangle (mint-green #4EE892)
    const uint32_t cTri = pack(78, 232, 146);
    for (int x = 3; x <= 10; ++x) put(3, x, 9, cTri);
    put(3, 6, 3, cTri); put(3, 7, 3, cTri);
    put(3, 6, 4, cTri); put(3, 7, 4, cTri);
    put(3, 5, 5, cTri); put(3, 8, 5, cTri);
    put(3, 5, 6, cTri); put(3, 8, 6, cTri);
    put(3, 4, 7, cTri); put(3, 9, 7, cTri);
    put(3, 3, 8, cTri); put(3, 4, 8, cTri); put(3, 9, 8, cTri); put(3, 10, 8, cTri);
    // 4 & 5: L / R shoulder bumpers (rounded metallic pill)
    const uint32_t cBumpRim = pack(196, 204, 220);
    const uint32_t cBumpBg  = pack(56, 62, 82);
    const uint32_t cLetter  = pack(248, 250, 255);
    for (int ic = 4; ic <= 5; ++ic) {
        for (int y = 2; y <= 11; ++y) {
            for (int x = 1; x <= 12; ++x) {
                const bool corner = (y == 2 || y == 11) && (x == 1 || x == 12);
                if (corner) continue;
                const bool border = (y == 2 || y == 11 || x == 1 || x == 12);
                put(ic, x, y, border ? cBumpRim : cBumpBg);
            }
        }
    }
    // 'L' glyph inside icon 4
    for (int y = 4; y <= 9; ++y) { put(4, 5, y, cLetter); put(4, 6, y, cLetter); }
    for (int x = 5; x <= 9; ++x) put(4, x, 9, cLetter);
    // 'R' glyph inside icon 5
    for (int y = 4; y <= 9; ++y) put(5, 4, y, cLetter);
    for (int x = 4; x <= 8; ++x) { put(5, x, 4, cLetter); put(5, x, 6, cLetter); }
    put(5, 9, 5, cLetter); put(5, 8, 5, cLetter);
    put(5, 7, 7, cLetter); put(5, 8, 8, cLetter); put(5, 9, 9, cLetter);
    return N;
}
const char* padSign(int b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_A: return "\xEE\x80\x80";
        case SDL_CONTROLLER_BUTTON_B: return "\xEE\x80\x81";
        case SDL_CONTROLLER_BUTTON_X: return "\xEE\x80\x82";
        case SDL_CONTROLLER_BUTTON_Y: return "\xEE\x80\x83";
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "\xEE\x80\x84";
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "\xEE\x80\x85";
        default: return nullptr;
    }
}
const char* padWord(int b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_A: return "CROSS";
        case SDL_CONTROLLER_BUTTON_B: return "CIRCLE";
        case SDL_CONTROLLER_BUTTON_X: return "SQUARE";
        case SDL_CONTROLLER_BUTTON_Y: return "TRIANGLE";
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "L";
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "R";
        default: return nullptr;
    }
}
const int* padLayout() {
    static const int d[] = {
        SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
        SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_B,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_BACK };
    return d;
}
}

#include "../common/own_pad.inl"
