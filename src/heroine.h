// A heroine of another game: how long her blow lasts, where it strikes and what it looks like, and what only she can do. All of it stands in the
// game.cfg of her game (docs/TOTSUGEKI.md), written there by its build tool; the moves themselves are in heroine_play.h.
#pragma once
#include "game_folder.h"
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

struct Heroine {
    struct Hit { int dx, dy, hw, h; };                 // columns ahead of her, lines under her feet; half the width in columns (255: no blow), height
    struct Arm { int dx, dy, cel; };                   // columns and lines from the corner of her cel, 4 columns and 47 lines off; -1: nothing
    int ticks = 0, dmg = 0, dmgEasy = 0, sound = 0;
    int magic = -1, magicDmg = 0, magicEasy = 0;       // her bomb: 0 balls of fire from above, 1 a pillar of light, 2 two waves
    bool twice = false, rings = false;                 // a second jump in the air; hangs on rings
    std::vector<Hit> hit[2];                           // level, up
    std::vector<Arm> arm[3][2];                        // standing, crouching, up; facing left, right

    static std::vector<Heroine> all() {
        std::vector<Heroine> out(std::max(0, std::atoi(gamedir::line("girls").c_str())));
        for (size_t g = 0; g < out.size(); ++g) {
            Heroine& h = out[g];
            const std::string me = "girl" + std::to_string(g);
            int twice = 0, rings = 0;
            std::sscanf(gamedir::line(me).c_str(), "%d,%d,%d,%d,%d,%d", &h.ticks, &h.dmg, &h.sound, &twice, &rings, &h.dmgEasy);
            if (!h.dmgEasy) h.dmgEasy = h.dmg;
            std::sscanf(gamedir::line(me + "magic").c_str(), "%d,%d,%d", &h.magicDmg, &h.magicEasy, &h.magic);
            h.twice = twice != 0; h.rings = rings != 0; h.ticks = std::max(1, h.ticks);
            for (int up = 0; up < 2; ++up) {
                std::istringstream s(gamedir::line(me + (up ? "hitup" : "hit")));
                for (Hit q; s >> q.dx >> q.dy >> q.hw >> q.h;) h.hit[up].push_back(q);
            }
            for (int k = 0; k < 6; ++k) {
                std::istringstream s(gamedir::line(me + "arm" + std::to_string(k / 2) + std::to_string(k % 2)));
                for (Arm q; s >> q.dx >> q.dy >> q.cel;) h.arm[k / 2][k % 2].push_back(q);
            }
        }
        return out;
    }
};
