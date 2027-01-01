// West edition only: what the bosses do besides the fight of 1993 (T239). Between two rounds of its own script a boss
// may stop and begin one of its extra attacks; each is announced, each leaves a way out, and none hurts more than a touch
// of the boss itself. The hazards below live in ticks of 14.1 Hz like everything else and are drawn between the ticks.
#pragma once
#include <cmath>
#include <cstdint>
#include <vector>

struct BossExtras {
    enum Kind : uint8_t { PILLAR, SHOT, BEAM };
    enum Look : uint8_t { BOLT, FIRE, BONE, STONE, THORN, ICE, WATER, SILK, SHADE,      // pillars
                          EMBER, BAT, KNIFE, ROCK, FEATHER, GLOB, BUBBLE, POLLEN, RIB, STAR, SOUL,   // shots
                          LIGHT, BREATH, DARK };                                          // beams
    struct Haz {
        Kind kind = SHOT; Look look = STAR;
        float x = 0, y = 0, px = 0, py = 0;       // a shot's middle; the foot of a pillar; the start of a beam
        float vx = 0, vy = 0, g = 0, ax = 0;      // pixels a tick; g is added to vy, ax to vx
        float x2 = 0, y2 = 0;                     // end of a beam
        float w = 8, h = 8;                       // half width, height (a shot: half of it)
        float speed = 0;                          // > 0: aims at Rusty when the wait is over
        int t = 0, warn = 0, live = 90;           // ticks: age, before it hurts (a shot hangs), while it hurts
        bool frail = false, alive = true, floor = false;   // the whip knocks it out; it ends on the floor
        int seed = 0;
        // a wisp of embers flies along a wave: its height over the ticks to come
        float waveY(int ahead) const { return x2 + 34.0f * std::sin(y2 + (t + ahead) * 0.36f); }
        bool hot() const { return t >= warn && t < warn + live; }
    };
    std::vector<Haz> haz;
    struct Bit { Look look; float x, y, vx, vy, t, life; };            // what is left of one: hard dots that fly and fade by colour
    std::vector<Bit> bits;
    int act = 0, t = 0, last = 0, clock = 0, next = 80, count = 0, hits = 0;   // 0 = none; ticks into it; the one before; the wait
    float acc = 0.0f;
    float atX = 0, atY = 0, left = 0, scroll = 0; bool haveScroll = false;      // where the attack was aimed; the cart's road
    int keepSub = 0, keepT = 0, wasT = 0;                             // the boss's own pose, given back when the attack is over
    float glow = 0.0f;                                                // the sign round the boss, 0..1
};
