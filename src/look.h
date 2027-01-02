#pragma once
// The colours of windows and menus. The code names them as Rusty has them; the game.cfg of another game may put its own in their place:
// lookN=r,g,b>r,g,b (game_folder.h). With no such lines every colour is itself.
#include <SDL.h>
#include <cstdio>
#include <map>
#include <string>
#include "game_folder.h"

namespace look {
inline SDL_Color ink(int r, int g, int b) {
    static const std::map<int, SDL_Color> own = [] {
        std::map<int, SDL_Color> m;
        for (int n = 1; n < 64; ++n) {
            int a[6];
            if (std::sscanf(gamedir::line("look" + std::to_string(n)).c_str(), "%d,%d,%d>%d,%d,%d", a, a + 1, a + 2, a + 3, a + 4, a + 5) != 6) break;
            m[a[0] << 16 | a[1] << 8 | a[2]] = { (Uint8)a[3], (Uint8)a[4], (Uint8)a[5], 255 };
        }
        return m;
    }();
    if (!own.empty()) if (const auto it = own.find(r << 16 | g << 8 | b); it != own.end()) return it->second;
    return { (Uint8)r, (Uint8)g, (Uint8)b, 255 };
}
inline void pen(SDL_Renderer* rr, int r, int g, int b, int a = 255) { const SDL_Color c = ink(r, g, b); SDL_SetRenderDrawColor(rr, c.r, c.g, c.b, (Uint8)a); }
}
