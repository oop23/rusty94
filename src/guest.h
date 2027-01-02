// The enemies of Totsugeki! Mix run as they were written in 1994: ENEMYn.COM and the part of TM.EXE that serves them work on a small
// processor of our own (script_cpu.h), 18.8 times a second (TM 0x419: three pictures of the 56.4 Hz screen). We tell them where the
// player stands and where a weapon strikes, and get back what to draw, what to stand on, what sounds and who is hurt. Checked against
// the original, tick by tick, on all its stages. STORYn.COM, the script of a stage, runs beside them: it opens doors, sends for the boss
// and says when the stage is won; what it wants loaded or faded is left to the engine. A game asks for them in its game.cfg (docs/TOTSUGEKI.md):
//   scripts=totsugeki
//   map3=2,0        map 3 of the engine is stage 2, map 0 of that stage (number of its enemy file, phase of its script)
#pragma once
#include "game_folder.h"
#include "script_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

struct Guest {
    struct Piece { int obj, part, kind, bank, frame, x, y, layer, flash, ox, oy; bool stillX = false, stillY = false; };
                                                       // x, y: middle and lower edge in the map, px; flash: colour 1..15 of a hit; ox, oy: its object
    struct Box { int x, y, w, h, dmg, obj; };
    std::vector<Piece> was, now;                       // the last two ticks: the picture goes from one to the other
    std::array<int16_t, 256> tileArt{};                // tiles that the script of the stage keeps in motion: sheet * 256 + cel, 0 none
    std::string tune;                                  // the tune the script of the stage has put on, "-" silence, empty: that of the round
    std::vector<int> sounds;                           // effects of the sound driver asked for since last time
    std::vector<Box> bodies;                           // what hurts when touched
    struct Solid { int obj, kind, x, y, hw, hh; };     // what one can stand on and bump into: middle and lower edge, half the width, height
    std::vector<Solid> solidWas, solids;
    // The programs move things by whole columns, so a slow one goes 8 dots, stands a tick, goes 8 again. Shown is the middle between
    // this tick and the one before: then it goes 4 and 4. In dots, by object.
    struct Glide { int kind = -1, x = 0, y = 0; float sx = 0, sy = 0, ox = 0, oy = 0; };      // where it is; the middle now and a tick ago
    std::array<Glide, 32> glide{};
    void glideOn(int obj, int kind, int x, int y) {
        if (obj < 0 || obj >= (int)glide.size()) return;
        Glide& g = glide[obj];
        if (g.kind != kind || std::abs(x - g.x) > 48 || std::abs(y - g.y) > 48) { g = { kind, x, y, (float)x, (float)y, (float)x, (float)y }; return; }
        g.ox = g.sx; g.oy = g.sy; g.sx = (x + g.x) * 0.5f; g.sy = (y + g.y) * 0.5f; g.x = x; g.y = y;
    }
    void shift(int obj, int kind, float a, float& dx, float& dy) const {                     // what is shown, a of the way, against where it is
        dx = dy = 0.0f;
        if (obj < 0 || obj >= (int)glide.size() || glide[obj].kind != kind) return;
        const Glide& g = glide[obj];
        dx = g.ox + (g.sx - g.ox) * a - g.x; dy = g.oy + (g.sy - g.oy) * a - g.y;
    }
    // What she carries, kept where TM.EXE keeps it: its items, hits and the clock work on these themselves.
    // life: hearts, three at first and six at most; mp: for the bombs, 20 and up to 50; bomb: 0 none, 1 magic, 2 nothing hurts her,
    // 3 time stands still, 4 a weapon that seeks; score in hundreds; girl: who plays (heroine.h), one past the last is Rusty
    struct Purse { int life = 3, lifeMax = 3, mp = 20, mpMax = 20, bomb = 0, lives = 2, time = FULL_TIME, score = 0, stage = 0, girl = 1;
                   int keys = 0, loot = 0, done = 0, bombs = 0; } purse;      // bombs: those she has found, a bit each
         // treasures that open more lands; the lands whose treasure she has, and those she has won, a bit each (TM 0x3925, 0x3928, 0x3932)
    // Hearts: three in 1994; the engine may give more from the start, and a treasure in three of the lands adds one (TM 0x6D20).
    int hearts = 3;
    int heartsNow() const { static const int kWith[3] = { 2, 4, 8 }; int n = hearts; for (int i : kWith) n += purse.loot >> i & 1; return n; }
    int land = 0;                                      // the number of this stage on the map of the choice (TM 0x393D)
    int quake = 0;                                     // for how many ticks the picture shakes (TM 0x3921)
    static constexpr int FULL_TIME = 0x1f3f;           // TM 0x4DCD: 500 on the bar, which shows it / 16 + 1
    int spring = 0;                                    // how much higher a jump goes from where she stands (0..16)
    bool thrown = false; int throwX = 0;               // something throws her up, and to the side: -1, 0, 1
    bool ring = false; int ringX = 0, ringY = 0;       // the weapon caught a ring to hang on
    bool on = false;
    int stage = 0, phase = 0;
    // Cells of the map that the programs changed in the last tick: a vine that grows, a door, a floor that falls in.
    struct Cell { int at; uint8_t tile, flag; };
    std::vector<Cell> cells;
    // what the script of the stage asked for in the last tick: another place, perhaps on another map of the stage (its phase)
    struct Way { bool go = false; int phase = 0, x = 0, y = 0, camX = 0, camY = 0; } way;
    // where the script holds the view, px; -1: it follows her
    int lockX() const { return on && cpu->rb(DATA, 0x3882) ? cpu->rw(DATA, 0x385b) * 8 : -1; }
    int lockY() const { return on && cpu->rb(DATA, 0x3883) ? cpu->rw(DATA, 0x385d) : -1; }
    bool won = false;                                  // the last enemy of the stage is gone
    int bossLife = 0, bossFull = 0;                    // of the one the script sent for

    struct Player { int col, row; bool right, crouch, alive, up = false, air = false; };
    struct Blow { bool live; int x, y, w, h, dmg; };   // nine at once at most

    void tellGirl() { if (cpu) cpu->wb(DATA, 0x393e, (uint8_t)std::clamp(purse.girl, 0, 2)); }

    // Scenes without a player: the opening (STORYOP with ENEMYOP) and the hall after the last fight (STORYED). Their script changes maps,
    // sheets and tunes by itself, so what it asks for is noted here; the clock stands while somebody speaks.
    struct Talk { uint16_t at; int colour, pace; };    // the text in its program, its colour and how many pictures a letter takes
    struct Show {
        bool on = false, over = false, fadeIn = false; std::string art, tune; int quiet = 0;
        std::array<std::string, 4> sheets;
        std::vector<Talk> talk;
    } show;
    int raw(int obj, int at) const { return cpu->rb(DATA, (uint16_t)(OBJ + obj * 128 + at)); }      // test
    bool openShow(const std::string& dir, const std::string& name) {
        const std::vector<uint8_t> none = { 1, 0, 1, 0, 0, 0 };
        home = dir;
        if (!load(dir, 0, 0, none, name)) return false;
        return told;
    }
    void tickShow() {
        if (!on) return;
        ScriptCpu& c = *cpu;
        go(0x4f40); go(0x3705);                                                 // TM 0x133: the script; where she would stand
        if (first) { first = false; go(0x6767); }
        go(0x67c1); go(0x61c4); go(0x5e8d); go(0x6d60);                         // who comes, what each does, the view goes on
        show.over = c.rb(DATA, 0x3830) == 0;
        if (show.talk.empty()) pictureShow();                                   // the talk holds the game before the picture of this tick is drawn
        if (c.stopped) { std::printf("[Guest] scene: %s at %04x:%04x\n", c.stopped, c.stopCs, c.stopIp); show.over = true; on = false; }
    }
    // What does not move while its object does is fixed to the wall (the winch over a ball on a rope): it stays out of the gliding.
    void pinned() {
        for (auto& p : now) for (const auto& q : was) if (q.obj == p.obj && q.kind == p.kind && q.part == p.part) {
            p.stillX = p.x == q.x && (p.ox != q.ox || q.stillX); p.stillY = p.y == q.y && (p.oy != q.oy || q.stillY);
            break;
        }
    }
    void pictureShow() {
        ScriptCpu& c = *cpu;
        scrX = (int16_t)c.rw(DATA, 0x3853); scrY = (int16_t)c.rw(DATA, 0x3855);
        was.swap(now); now.clear();
        go(0x5dc1); go(0x5e07); pinned();
        for (int k = 0; k < 25; ++k) {
            const uint16_t o = (uint16_t)(OBJ + k * 128);
            if (c.rb(DATA, o + 2)) glideOn(k, c.rb(DATA, o + 0x0e), (int16_t)c.rw(DATA, o + 0x2e) * 8, (int16_t)c.rw(DATA, o + 0x32)); else glide[k].kind = -1;
        }
        glideOn(VIEW, 1, scrX * 8, scrY);
        if (std::getenv("RUSTY_LOG_GUEST")) for (const Piece& p : now) std::printf("[Piece] view %d,%d obj %d kind %02x bank %d cel %d at %d,%d layer %d flash %d state %d\n", viewX(), viewY(), p.obj, p.kind, p.bank, p.frame, p.x, p.y, p.layer, p.flash, c.rb(DATA, (uint16_t)(OBJ + p.obj * 128 + 1)));
    }
    const std::string& sceneName() const { return stageName; }
    static constexpr int VIEW = 31;                    // the view glides with the same step as what it follows
    int viewX() const { return scrX * 8; }
    int viewY() const { return scrY; }
    int mapW() const { return w; }
    int mapH() const { return h; }
    uint8_t tileAt(int x, int y) const { return on && x >= 0 && y >= 0 && x < w && y < h ? cpu->rb(MAP, (uint16_t)(4 + y * w + x)) : 0; }
    uint8_t flagAt(int x, int y) const { return on && x >= 0 && y >= 0 && x < w && y < h ? cpu->rb(MAP, (uint16_t)(4 + w * h + y * w + x)) : 0; }
    bool cutNext() const {                             // the script leaves this place with the next tick: call 0x20, the picture goes dark
        if (!on || !show.on) return false;
        const bool op = stageName == "OP";
        const uint16_t clock = op ? 0x1656 : 0x98b, list = op ? 0x72b : 0x7c7, part = op ? 0x46 : 0x26;
        if (cpu->rw(TALE, clock) != 1) return false;
        const uint16_t next = cpu->rw(TALE, (uint16_t)(list + 4 * (cpu->rb(TALE, part) + 1)));
        return next == 0xffff || (cpu->rb(TALE, next) == 0xb8 && cpu->rw(TALE, (uint16_t)(next + 1)) == 0x20);
    }

    bool load(const std::string& dir, int st, int ph, const std::vector<uint8_t>& map, const std::string& scene = "") {
        drop();
        const std::string id = scene.empty() ? std::to_string(st) : scene;
        show.on = !scene.empty(); stageName = id;
        std::vector<uint8_t> prog, foes;
        if (!file(dir + "/prog/TM.bin", prog) || !file(dir + "/prog/ENEMY" + id + ".bin", foes) || map.size() < 4 || map.size() > 0xf000 || foes.size() > 0xa000 || prog.size() > 0xa0000) return false;
        cpu.reset(new ScriptCpu);
        ScriptCpu& c = *cpu;
        std::copy(prog.begin(), prog.end(), c.mem.begin());
        std::fill_n(c.mem.begin() + FOES * 16, 0xa000, 0);
        std::copy(foes.begin(), foes.end(), c.mem.begin() + FOES * 16);
        std::copy(map.begin(), map.end(), c.mem.begin() + MAP * 16);
        seen = map; cells.clear();
        w = map[0] | map[1] << 8; h = map[2] | map[3] << 8;
        c.ww(DATA, 0x394e, (uint16_t)w); c.ww(DATA, 0x3950, (uint16_t)h); c.ww(DATA, 0x3952, (uint16_t)(w * h));
        c.wb(DATA, 0x394d, 1);                                                  // there is a sound driver
        c.wb(DATA, 0x384c, 0);
        tellGirl(); c.wb(DATA, 0x393d, (uint8_t)land);
        static const uint8_t kHook[3] = { 0xcd, 0xf1, 0xc3 };                   // the graphics driver is ours: int F1, back
        std::copy(kHook, kHook + 3, c.mem.begin() + 0x1b10);
        c.interrupt = [this](int n) { asked(n); };
        c.s[ScriptCpu::SS] = 0xe000; c.r[ScriptCpu::SP] = 0xfff0;
        c.farCall = [this](uint16_t g, uint16_t) { return speaks(g) || overTheTop(); };
        stage = st; on = true; first = true; way = {}; won = false; bosses.clear(); bossLife = bossFull = 0;
        std::vector<uint8_t> tale;
        told = file(dir + "/prog/STORY" + id + ".bin", tale) && tale.size() < 0x8000;
        if (show.on) c.wb(0, 0x2250, 0xc3);                                     // wait for the next picture: not inside a tick
        if (told) {
            std::fill_n(c.mem.begin() + TALE * 16, 0x8000, 0);
            std::copy(tale.begin(), tale.end(), c.mem.begin() + TALE * 16);
            static const uint8_t kFar[6] = { 0x2e, 0xff, 0x1e, 0xdc, 0x0d, 0xc3 };      // lcall cs:[0DDC], back; as TM 0x464 does it
            std::copy(kFar, kFar + 6, c.mem.begin() + 0x1b13);
            // TM 0x6105: what is solid takes her body for a wall and is pushed up until it is over her head. In 1994 nobody got into a platform
            // from below; here one jumps through the thin ones (16 lines and less), so these do not feel her.
            static const uint8_t kThin[] = { 0x55, 0x53, 0x80, 0x3c, 0x01, 0x75, 0x44, 0x80, 0x7c, 0x19, 0x01, 0x75, 0x3e, 0x83, 0x7c, 0x2c, 0x10, 0x76, 0x38, 0x8b, 0x1e, 
                0x71, 0x38, 0x8b, 0xe9, 0x83, 0xed, 0x02, 0x3b, 0xeb, 0x73, 0x2b, 0x8b, 0xe9, 0x83, 0xc5, 0x03, 0x3b, 0xeb, 0x76, 0x22, 0x8b, 
                0x1e, 0x73, 0x38, 0x83, 0xeb, 0x02, 0x3b, 0xda, 0x72, 0x17, 0x83, 0xeb, 0x12, 0x80, 0x3e, 0x4e, 0x38, 0x01, 0x74, 0x03, 0x83, 
                0xeb, 0x0e, 0x83, 0xeb, 0x02, 0x3b, 0xda, 0x73, 0x03, 0x0d, 0x01, 0x00, 0x5b, 0x5d, 0xc3, 0x90, 0x90 };
            static const uint8_t kThere[8] = { 0x55, 0x53, 0x80, 0x3c, 0x01, 0x75, 0x46, 0x80 };
            if (std::equal(kThere, kThere + 8, c.mem.begin() + 0x6105)) std::copy(std::begin(kThin), std::end(kThin), c.mem.begin() + 0x6105);
            c.farCall = [this](uint16_t g, uint16_t o) { return speaks(g) || overTheTop() || (g == 0 && o == 0x7cac && (show.on ? requestShow() : request())); };
            tune.clear(); tileArt.fill(0);
            tell(c.rw(TALE, 0));                                                // the beginning of the stage
            if (ph) told = enter(ph);
            c.wb(DATA, 0x384c, (uint8_t)ph);
            way = {}; sounds.clear();
        }
        phase = ph;
        return true;
    }
    void drop() { cpu.reset(); on = false; was.clear(); now.clear(); sounds.clear(); bodies.clear(); solidWas.clear(); solids.clear(); glide = {}; tileArt.fill(0); spring = shove = 0; thrown = ring = false; show = {}; }

    // one step of the original; sx, sy: what JO would call the scroll, columns of 8 px and lines
    void tick(const Player& p, const std::vector<Blow>& blows, int sx, int sy) {
        if (!on) return;
        ScriptCpu& c = *cpu;
        // TM 0x4F03: with the first picture, and after a leap of the view, everything in sight comes at once; else only what its edge meets
        if (first || std::abs(sx - scrX) > 8 || std::abs(sy - scrY) > 64) c.wb(DATA, 0x3922, 1);
        scrX = sx; scrY = sy;
        c.ww(DATA, 0x3853, (uint16_t)sx); c.ww(DATA, 0x3855, (uint16_t)sy);
        c.ww(DATA, 0x3871, (uint16_t)p.col); c.ww(DATA, 0x3873, (uint16_t)p.row);
        c.ww(DATA, 0x3863, (uint16_t)(p.col - sx - 4)); c.ww(DATA, 0x3865, (uint16_t)(p.row - sy - 0x2f));
        c.ww(DATA, 0x3843, p.right ? 1 : 0); c.wb(DATA, 0x384e, p.crouch ? 1 : 0);
        c.ww(DATA, 0x386b, 0x8000); c.ww(DATA, 0x386d, 0x8000);
        c.wb(DATA, 0x3836, (uint8_t)purse.life); c.wb(DATA, 0x3926, (uint8_t)purse.lifeMax);
        c.wb(DATA, 0x383f, (uint8_t)purse.mp); c.wb(DATA, 0x3927, (uint8_t)purse.mpMax);
        c.wb(DATA, 0x3842, (uint8_t)purse.bomb); c.wb(DATA, 0x3837, (uint8_t)purse.lives); c.ww(DATA, 0x3840, (uint16_t)purse.time);
        c.ww(DATA, 0x3838, (uint16_t)(purse.score % 10000)); c.wb(DATA, 0x383a, (uint8_t)std::min(9, purse.score / 10000));
        c.wb(DATA, 0x3925, (uint8_t)purse.keys); c.wb(DATA, 0x3921, 0);
        for (int i = 0; i < 10; ++i) { c.wb(DATA, (uint16_t)(0x3928 + i), purse.loot >> i & 1); c.wb(DATA, (uint16_t)(0x3932 + i), purse.done >> i & 1); }
        c.ww(DATA, 0x388c, 0); c.ww(DATA, 0x386f, 0); c.wb(DATA, 0x3852, 0); c.wb(DATA, 0x3892, 0);
        c.ww(DATA, 0x394b, p.up ? 1 : 0); c.wb(DATA, 0x3851, p.air ? 1 : 0);
        if (told && !first) {                                                   // she may fall through a thin zone between two ticks
            const int step = p.row > lastRow ? 16 : -16;
            for (int r = lastRow + step; std::abs(p.row - r) >= 16 && (p.row - r) * step > 0 && std::abs(p.row - lastRow) < 192; r += step)
                if (zoneAt(p.col, r) && !zoneAt(p.col, p.row)) { c.ww(DATA, 0x3873, (uint16_t)r); c.ww(DATA, 0x3865, (uint16_t)(r - sy - 0x2f)); break; }
        }
        lastRow = p.row;
        if (told && first && stage == 2 && phase == 0) {                        // STORY2 0xA83: the room she begins in, after a lost life or a save, too
            const int room = std::clamp(p.col / 80, 0, 5) + 6 * std::clamp((p.row - 1) / 208, 0, 4);
            c.ww(TALE, 0x1c85, (uint16_t)room);
            c.ww(DATA, 0x385b, (uint16_t)(room % 6 * 80)); c.ww(DATA, 0x385d, (uint16_t)(room / 6 * 208));
        }
        if (told) { go(0x4f40); c.ww(DATA, 0x3873, (uint16_t)p.row); if (way.go) { way.phase = c.rb(DATA, 0x384c); return; } }     // TM 0x4F40: where she stands, and what the stage does by itself
        if (first) { first = false; go(0x6767); }                               // everything that stands there from the beginning
        const uint16_t W = 0x81f8;                                              // the first of nine weapons
        for (int i = 0; i < 32 * 9; ++i) c.wb(DATA, (uint16_t)(W + i), 0);
        for (size_t i = 0; i < blows.size() && i < 9; ++i) {
            const Blow& b = blows[i]; const uint16_t at = (uint16_t)(W + 32 * i);
            c.wb(DATA, at, 1); c.wb(DATA, at + 2, (uint8_t)b.dmg);
            c.ww(DATA, at + 0x10, (uint16_t)std::max(1, b.w / 16)); c.ww(DATA, at + 0x12, (uint16_t)b.h);
            c.ww(DATA, at + 0x14, (uint16_t)((b.x + b.w / 2) / 8)); c.ww(DATA, at + 0x18, (uint16_t)(b.y + b.h));
        }
        go(0x67c1); go(0x61c4); go(0x5e8d);                                     // who comes into view; hits and touches; what each of them does
        landed = 0;
        for (size_t i = 0; i < blows.size() && i < 9; ++i) if (c.rb(DATA, (uint16_t)(W + 32 * i + 3))) landed |= 1 << i;
        purse.life = c.rb(DATA, 0x3836); purse.lifeMax = heartsNow();
        purse.mp = c.rb(DATA, 0x383f); purse.mpMax = c.rb(DATA, 0x3927);
        purse.bomb = c.rb(DATA, 0x3842); purse.lives = c.rb(DATA, 0x3837); purse.time = c.rw(DATA, 0x3840);
        purse.score = c.rb(DATA, 0x383a) * 10000 + c.rw(DATA, 0x3838);
        quake = c.rb(DATA, 0x3921);
        const int had = purse.loot;
        for (int i = 0; i < 10; ++i) if (c.rb(DATA, (uint16_t)(0x3928 + i))) purse.loot |= 1 << i;
        purse.lifeMax = heartsNow();
        if (purse.loot != had && c.rb(DATA, 0x3925) > purse.keys) ++purse.keys;      // one a treasure: ENEMY6 has the same statue twice in its list
        spring = c.rw(DATA, 0x386f); shove = (int16_t)c.rw(DATA, 0x388c);
        won = c.rb(DATA, 0x3886) == 1;
        bossLife = 0;
        for (int k = 0; k < 25; ++k) {
            const uint16_t o = (uint16_t)(OBJ + k * 128);
            const int hp = c.rb(DATA, o + 3);
            if (c.rb(DATA, o + 2) == 1 && hp != 0xff && std::find(bosses.begin(), bosses.end(), c.rb(DATA, o + 0x0e)) != bosses.end()) bossLife += hp;
        }
        bossFull = std::max(bossFull, bossLife);
        if (c.rb(DATA, 0x3852)) { const uint16_t d = c.rw(DATA, 0x3849); thrown = true; throwX = d == 0x8000 || !d ? 0 : d < 0x8000 ? 1 : -1; }
        if (c.rb(DATA, 0x3892)) { ring = true; ringX = c.rw(DATA, 0x3896) * 8; ringY = (int16_t)c.rw(DATA, 0x3898); }
        was.swap(now); now.clear();
        go(0x5dc1); go(0x5e07); pinned();                                                 // the second draws layer 5 and after it layer 3
        for (int k = 0; k < 25; ++k) {
            const uint16_t o = (uint16_t)(OBJ + k * 128);
            if (c.rb(DATA, o + 2)) glideOn(k, c.rb(DATA, o + 0x0e), (int16_t)c.rw(DATA, o + 0x2e) * 8, (int16_t)c.rw(DATA, o + 0x32)); else glide[k].kind = -1;
        }
        bodies.clear();
        solidWas.swap(solids); solids.clear();
        for (int k = 0; k < 25; ++k) {                                          // TM 0x4C82
            const uint16_t o = (uint16_t)(OBJ + k * 128);
            if (c.rb(DATA, o) != 1 || c.rb(DATA, o + 2) != 1 || c.rb(DATA, o + 0x19) != 1) continue;
            solids.push_back({ k, c.rb(DATA, o + 0x0e), ((int16_t)c.rw(DATA, o + 0x2e) + (int8_t)c.rb(DATA, o + 0x1b)) * 8,
                               (int16_t)c.rw(DATA, o + 0x32) + (int8_t)c.rb(DATA, o + 0x1c), c.rw(DATA, o + 0x2a) * 8, c.rw(DATA, o + 0x2c) });
        }
        for (int k = 0; k < 25; ++k) {                                          // TM 0x5144
            const uint16_t o = (uint16_t)(OBJ + k * 128);
            const int hw = c.rw(DATA, o + 0x2a), hh = c.rw(DATA, o + 0x2c), dmg = c.rb(DATA, o + 0x1e);
            if (!hw || !hh || !dmg || c.rb(DATA, o + 2) != 1 || (c.rb(DATA, o + 1) & 0x7f) < 4 || c.rb(DATA, o + 9) != 1) continue;
            int off = (int8_t)c.rb(DATA, o + 0x1b);
            if (c.rb(DATA, o + 0x18) && c.rb(DATA, o + 0x0a) >= 0x80) off = -off;
            const int x = (int16_t)c.rw(DATA, o + 0x2e) + off, y = (int16_t)c.rw(DATA, o + 0x32) + (int8_t)c.rb(DATA, o + 0x1c);
            bodies.push_back({ (x - hw) * 8, y - hh, hw * 16, hh, dmg, k });
        }
        lookAtMap();
        if (c.stopped) { std::printf("[Guest] %s at %04x:%04x\n", c.stopped, c.stopCs, c.stopIp); drop(); }
    }
    // The first enemy inside the original's view (TM 0x582D), and whether it is still one to go for, and where (0x56FC).
    int firstPrey(int x, int y) const {
        for (int k = 0; on && k < 25; ++k) {
            const uint16_t o = (uint16_t)(OBJ + k * 128);
            const int cx = cpu->rw(DATA, o + 0x2e) * 8, cy = cpu->rw(DATA, o + 0x32);
            if (cpu->rb(DATA, o + 2) == 1 && cpu->rb(DATA, o + 3) != 0xff && (cpu->rb(DATA, o + 1) & 0x7f) >= 4 && cpu->rb(DATA, o + 8) == 1
                && cx >= x && cx <= x + 640 && cy >= y && cy <= y + 200) return k;
        }
        return -1;
    }
    bool prey(int k, int& x, int& y) const {
        const uint16_t o = (uint16_t)(OBJ + k * 128);
        if (!on || k < 0 || !cpu->rb(DATA, o + 2) || !cpu->rb(DATA, o + 3) || cpu->rb(DATA, o + 3) == 0xff || cpu->rb(DATA, o + 8) != 1) return false;
        x = (int16_t)cpu->rw(DATA, o + 0x2e) * 8; y = (int16_t)cpu->rw(DATA, o + 0x32);
        return true;
    }
    // A vine that is longer than the map is high: TM 0x8094 then writes above the map, into the pictures of its last rows. Not ours.
    bool overTheTop() const { const int f = cpu->r[ScriptCpu::AX]; return (f == 0x46 || f == 0x47) && cpu->r[ScriptCpu::DX] >= 0x8000; }
    void lookAtMap() {
        const uint8_t* m = cpu->mem.data() + MAP * 16;
        const size_t n = (size_t)w * h;
        if (seen.size() < 4 + 2 * n || !std::memcmp(m + 4, seen.data() + 4, 2 * n)) return;
        for (size_t i = 0; i < n; ++i)
            if (m[4 + i] != seen[4 + i] || m[4 + n + i] != seen[4 + n + i]) { cells.push_back({ (int)i, m[4 + i], m[4 + n + i] }); seen[4 + i] = m[4 + i]; seen[4 + n + i] = m[4 + n + i]; }
    }
    // How hard something blows or sucks her this tick, columns of 8 px (TM 0x5AC9), and whether the belts of the stage run (TM 0x388F).
    int shove = 0;
    bool belts() const { return on && cpu->rb(DATA, 0x388f) != 0; }
    int landed = 0;                                    // which blows of the last tick met somebody, one bit each
    int living() const { int n = 0; if (on) for (int k = 0; k < 25; ++k) n += cpu->rb(DATA, (uint16_t)(OBJ + k * 128 + 2)) == 1; return n; }

private:
    static constexpr uint16_t DATA = 0x885, FOES = 0x6cef, MAP = 0x656e, OBJ = 0x8318, TALE = 0x771c;
    std::unique_ptr<ScriptCpu> cpu;
    std::vector<uint8_t> seen;                         // the map as the engine has it
    int w = 0, h = 0, scrX = 0, scrY = 0, lastRow = 0, lastObj = -1, part = 0;
    bool first = true, told = false, upHeld = false;
    std::vector<int> bosses;                           // kinds the script has sent for
    std::string stageName, home;

    std::string word(uint16_t g, uint16_t o) const { std::string s; if (cpu->rb(g, o) < 0x20) ++o; for (char c; s.size() < 16 && (c = (char)cpu->rb(g, o++)); ) s += c; return s; }
    static std::string bare(const std::string& s) { std::string n = s.substr(0, s.find('.')); for (char& c : n) c = (char)std::toupper((unsigned char)c); return n; }
    void setMap(const std::vector<uint8_t>& m) {
        ScriptCpu& c = *cpu;
        std::copy(m.begin(), m.end(), c.mem.begin() + MAP * 16);
        w = m[0] | m[1] << 8; h = m[2] | m[3] << 8;
        c.ww(DATA, 0x394e, (uint16_t)w); c.ww(DATA, 0x3950, (uint16_t)h); c.ww(DATA, 0x3952, (uint16_t)(w * h));
    }
    // TM 0x7984 waits with the whole game until the box is read; here it is only noted, and no tick goes by until it is.
    bool speaks(uint16_t g) {
        ScriptCpu& c = *cpu;
        if (!show.on || g != 0 || c.s[ScriptCpu::CS] != FOES || c.r[ScriptCpu::AX] != 0x22) return false;
        show.talk.push_back({ c.r[ScriptCpu::SI], c.r8(6), c.r8(2) });
        return true;
    }
    bool requestShow() {
        ScriptCpu& c = *cpu;
        const uint16_t ds = c.s[ScriptCpu::DS], dx = c.r[ScriptCpu::DX], si = c.r[ScriptCpu::SI];
        static const bool log = std::getenv("RUSTY_LOG_GUEST") != nullptr;
        if (log) std::printf("[Show] %02x si %04x dx %04x cx %04x at %04x\n", c.r[ScriptCpu::AX], si, dx, c.r[ScriptCpu::CX], c.ip);
        switch (c.r[ScriptCpu::AX]) {
            case 0x0d: {                                                        // a place: tiles, colours, map, programs
                show.art = bare(word(ds, c.rw(ds, si)));
                std::vector<uint8_t> m;
                if (file(home + "/prog/" + bare(word(ds, c.rw(ds, (uint16_t)(si + 4)))) + ".map", m) && m.size() < 0xf000) setMap(m);
                return true;
            }
            case 0x0e: show.sheets[c.r[ScriptCpu::CX] & 3] = bare(word(ds, dx)); return true;
            case 0x11: show.tune = word(ds, dx); return true;
            case 0x13: show.quiet = c.r8(2); return true;
            case 0x36: tileArt[c.r8(2)] = (int16_t)(c.r8(7) << 8 | c.r8(3)); return true;      // tile dl looks from now on like cel bl of sheet bh: water, flames, flags
            case 0x16: sounds.push_back(c.r8(3)); return true;
            case 0x1f: show.fadeIn = true; return true;
            case 0x08: case 0x12: case 0x14: case 0x15: case 0x17: case 0x18: case 0x19: case 0x1a: case 0x1c: case 0x1d: case 0x1e: case 0x20: case 0x22:
            case 0x23: case 0x24: case 0x25: case 0x30: case 0x33: case 0x34: case 0x39: case 0x3a: case 0x3b: case 0x3d: case 0x40: case 0x4e: case 0x54: return true;
            default: return false;
        }
    }

    // a procedure of STORYn.COM, far as TM calls it; zone: the entry of its list, which a handler may cross out
    void tell(uint16_t at, uint16_t zone = 0) {
        ScriptCpu& c = *cpu;
        c.ww(0, 0x0ddc, at); c.ww(0, 0x0dde, TALE);
        c.s[ScriptCpu::DS] = 0; c.s[ScriptCpu::ES] = TALE;
        c.r[ScriptCpu::SI] = 0x7cac; c.r[ScriptCpu::BP] = zone; c.r[ScriptCpu::AX] = 0;
        c.r[ScriptCpu::CX] = c.rw(DATA, 0x3853); c.r[ScriptCpu::DX] = c.rw(DATA, 0x3855);
        c.call(0, 0x1b13);
    }
    bool zoneAt(int col, int row) const {              // TM 0x4F54
        const ScriptCpu& c = *cpu;
        for (uint16_t z = c.rw(TALE, (uint16_t)(10 + 2 * c.rb(DATA, 0x384c))); c.rw(TALE, z) != 0xffff; z = (uint16_t)(z + 10)) {
            const int x = c.rw(TALE, z), y = c.rw(TALE, (uint16_t)(z + 2));
            if (col / 4 >= x && col / 4 <= x + c.rw(TALE, (uint16_t)(z + 4)) && row / 16 >= y && row / 16 <= y + c.rw(TALE, (uint16_t)(z + 6))) return true;
        }
        return false;
    }
    // Straight into a later map of the stage (a save, a lost life, the map switch): the handler that leads there is found and run.
    bool enter(int ph) {
        ScriptCpu& c = *cpu;
        const ScriptCpu begin = c;
        upHeld = true;
        auto there = [&]() { return !c.stopped && c.rb(DATA, 0x384c) == ph; };
        auto back = [&]() { const auto i = c.interrupt; const auto f = c.farCall; c = begin; c.interrupt = i; c.farCall = f; bosses.clear(); tune.clear(); };
        bool ok = false;
        if (stage == 10 && ph >= 2 && ph <= 5) {       // STORY10 0xAD7: a fallen boss brings the next one
            c.wb(TALE, 0x76, (uint8_t)(ph - 1)); c.ww(TALE, 0x1a53, 0);
            tell(0x0ad7); ok = there();
        }
        for (int from = ph - 1; from >= 0 && !ok; --from)
            for (uint16_t z = c.rw(TALE, (uint16_t)(10 + 2 * from)); c.rw(TALE, z) != 0xffff && !ok; z = (uint16_t)(z + 10))
                for (int room = 0; room < (stage == 2 ? 30 : 1) && !ok; ++room) {      // STORY2 0xA5B: from one of its rooms only
                    back();
                    if (stage == 2) c.ww(TALE, 0x1c85, (uint16_t)room);
                    else for (uint16_t y = c.rw(TALE, (uint16_t)(10 + 2 * from)); y != z; y = (uint16_t)(y + 10)) {      // what she walked through before it, unless it leads elsewhere (STORY7: the view is let go)
                        const ScriptCpu was = c;
                        way.go = false; tell(c.rw(TALE, (uint16_t)(y + 8)), y);
                        if (way.go || c.rb(DATA, 0x384c) != from) { const auto i = c.interrupt; const auto f = c.farCall; c = was; c.interrupt = i; c.farCall = f; }
                    }
                    tell(c.rw(TALE, (uint16_t)(z + 8)), z);
                    ok = there();
                }
        upHeld = false;
        if (!ok) { back(); std::printf("[Guest] no way into %d-%d\n", stage, ph + 1); }
        return ok;
    }
    // What STORYn.COM wants of TM (table A, 0x7C00, number in AX). true: done here; the rest TM does by itself, in its own variables.
    bool request() {
        ScriptCpu& c = *cpu;
        switch (c.r[ScriptCpu::AX]) {
            case 0x10: bosses.push_back(c.r8(3)); return false;                 // sends for someone: bl kind
            case 0x36: tileArt[c.r8(2)] = (int16_t)(c.r8(7) << 8 | c.r8(3)); return true;      // tile dl looks from now on like cel bl of sheet bh: water, flames, flags
            case 0x16: sounds.push_back(c.r8(3)); return true;
            case 0x11: if (const std::string n = bare(word(c.s[ScriptCpu::DS], c.r[ScriptCpu::DX])); n != "CLEAR") tune = n; return true;
            case 0x13: case 0x15: tune = "-"; return true;                      // it dies away, it stops
            case 0x21: {                                                        // a new place: she and the view are there
                const int sx = c.rw(DATA, 0x3853), sy = c.rw(DATA, 0x3855);
                way = { true, 0, (sx + (int16_t)c.rw(DATA, 0x3863) + 4) * 8, sy + (int16_t)c.rw(DATA, 0x3865) + 0x30, sx * 8, sy };
                first = true;
                return true;
            }
            case 0x35: way.go = false; c.r[ScriptCpu::AX] = 0x21; return request();      // STORY2 0xA27: the same for a room
            case 0x4f: if (upHeld) { c.r[ScriptCpu::DX] = 1; return true; } return false;
            case 0x08: case 0x0a: case 0x0d: case 0x0e: case 0x12: case 0x14: case 0x17: case 0x18: case 0x19: case 0x1a:
            case 0x1c: case 0x1d: case 0x1e: case 0x1f: case 0x20: case 0x22: case 0x23: case 0x24: case 0x25: case 0x30: case 0x33: case 0x34:
            case 0x39: case 0x3a: case 0x3b: case 0x3d: case 0x40: case 0x54: return true;          // files, tunes, colours, pictures: the engine has its own
            default: return false;
        }
    }

    static bool file(const std::string& path, std::vector<uint8_t>& to) {
        std::ifstream f(gamedir::at(path), std::ios::binary);
        to.assign(std::istreambuf_iterator<char>(f), {});
        return !to.empty();
    }
    void go(uint16_t at) { lastObj = -1; cpu->s[ScriptCpu::DS] = cpu->s[ScriptCpu::ES] = DATA; cpu->call(0, at); }
    void asked(int n) {
        ScriptCpu& c = *cpu;
        if (n == 0xf1 && c.r[ScriptCpu::AX] == 5) {                             // draw: bl cel, bh sheet and colour, cx column, dx lower edge
            const int o = (c.rw(c.s[ScriptCpu::SS], (uint16_t)(c.r[ScriptCpu::SP] + 2)) - OBJ) / 128;
            if (o < 0 || o >= 25) return;
            part = o == lastObj ? part + 1 : 0; lastObj = o;
            const int bx = c.r[ScriptCpu::BX];
            now.push_back({ o, part, c.rb(DATA, (uint16_t)(OBJ + o * 128 + 0x0e)), bx >> 8 & 15, bx & 255,
                            ((int16_t)c.r[ScriptCpu::CX] + scrX) * 8, (int16_t)c.r[ScriptCpu::DX] + scrY, c.rb(DATA, (uint16_t)(OBJ + o * 128 + 1)) & 0x7f, bx >> 12,
                            (int16_t)c.rw(DATA, (uint16_t)(OBJ + o * 128 + 0x2e)) * 8, (int16_t)c.rw(DATA, (uint16_t)(OBJ + o * 128 + 0x32)) });
        } else if (n == 0x60) {
            if (c.r8(4) == 3) sounds.push_back(c.r8(0));
            c.r[ScriptCpu::AX] = 0;
        } else if (n != 0xf1) c.r[ScriptCpu::AX] = 0;
    }
};
