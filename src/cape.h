#pragma once
#include <SDL.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <initializer_list>
#include <string>
#include <vector>
#include "image_file.h"

// Rusty's cape in West: drawn sprites on a layer of their own behind the body cel, as consoles
// did it when one sprite was not enough, and on a second one over the armour: what lies on her shoulder or is thrown across her
// back. Every cel is a drawing (tools/uhr_cape.py for the 400
// lines of Ultra-HiRez, tools/west_cape.py for the 200 of the other modes); there is no simulation. This class only chooses the cel: a loop for each
// movement and passages between them (breaking into a run, stop, turn, landing, the arm coming back after the whip).
// Picture only; nothing in the logic reads it.
class Cape {
public:
    static constexpr int W = 128, HMAX = 128, OX = 48;        // a layer of a cel, and the nape in it (she faces left)
    int H = 128, OY = 44;                                     // 64 and 22 where the picture has 200 lines
    struct Cel { int16_t x, y, has, wide; };                  // of a body cel: its nape
    enum Mode { NONE, IDLE, WALK, RUN, RISE, FALL, CROUCH, WHIP, HURT, POSE };

    bool load(const std::string& dir) {
        std::ifstream f(gamedir::at(dir + "/PAGE0.cape"), std::ios::binary);
        ImageFile g;
        uint32_t n[3] = {};
        uint16_t count[KINDS] = {};
        cels_.clear();
        if (!f || !loadImage(dir + "/CAPE.rgba", g) || !f.read(reinterpret_cast<char*>(n), sizeof n) || n[0] > 1000 || n[1] > 8192 || n[2] > 8192) return false;
        std::vector<Cel> c(n[0]);
        maskW_ = (int)n[1]; mask_.resize((size_t)n[1] * n[2]);
        f.read(reinterpret_cast<char*>(c.data()), (std::streamsize)(c.size() * sizeof(Cel)));
        f.read(reinterpret_cast<char*>(count), sizeof count);
        f.read(reinterpret_cast<char*>(mask_.data()), (std::streamsize)mask_.size());
        int sum = 0;
        for (int i = 0; i < KINDS; ++i) { first_[i] = sum; count_[i] = count[i]; sum += count[i]; if (!count[i]) return false; }
        if (!f || g.w != 2 * W || (g.h != (uint32_t)(128 * sum) && g.h != (uint32_t)(64 * sum))) return false;
        H = (int)g.h / sum; OY = 44 * H / 128;
        art_.resize((size_t)W * 2 * H * sum);
        std::memcpy(art_.data(), g.px.data(), g.px.size());
        cels_ = std::move(c);
        boxes_.assign((size_t)sum * 2, SDL_Rect{});
        for (int k = 0; k < sum * 2; ++k) {                        // what is drawn of each layer; whole lines of the 200
            const uint32_t* a = &art_[(size_t)W * 2 * H * (k >> 1) + (k & 1 ? W : 0)];
            int x0 = W, x1 = -1, y0 = H, y1 = -1;
            for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) if (a[(size_t)y * W * 2 + x] >> 24) { x0 = std::min(x0, x); x1 = std::max(x1, x); y0 = std::min(y0, y); y1 = y; }
            if (x1 >= 0) { y0 &= ~1; y1 |= 1; boxes_[(size_t)k] = SDL_Rect{ x0, y0, x1 - x0 + 1, y1 - y0 + 1 }; }
        }
        return true;
    }
    const Cel* cel(int f) const { return f >= 0 && f < (int)cels_.size() && cels_[f].has ? &cels_[f] : nullptr; }
    int still() const { return first_[IDLE_]; }                  // a cel for a picture that does not move: on her feet, lying
    int lying() const { return first_[DEFEAT_] + 1; }
    bool loaded() const { return !cels_.empty(); }
    void clear() { cels_.clear(); mask_.clear(); art_.clear(); maskW_ = 0; reset(); }
    void reset() { mode_ = NONE; plan_.clear(); }

    // body: cel of the body, 0..38 whichever way she faces, 78..81 from the front, 82..87 from behind
    int choose(float now, int body, bool right, bool ground, bool moving, bool rising) {
        Mode m = IDLE; int pose = -1;
        if (body >= 82) { m = POSE; pose = at(LADDER_, body - 82); }
        else if (body == 32 || body == 33) { m = POSE; pose = at(DEFEAT_, body - 32); }
        else if (body >= 78) { m = POSE; pose = at(FRONT_, body - 78); }
        else if (body >= 36) { m = POSE; pose = at(SWING_, body - 36); }
        else if (body >= 25 && body <= 30) { m = WHIP; pose = at(WHIP_, (body - 25) % 3); }
        else if (body == 21) { m = WHIP; pose = at(KWHIP_, 0); }
        else if (body == 22) { m = WHIP; pose = at(WHIP_, 2); }
        else if (body == 31) m = HURT;
        else if (body == 11 || body == 20) m = CROUCH;
        else if (body == 23 || body == 24) m = IDLE;               // she skids: the cloth already plays the stop
        else if (body == 10 || (body >= 12 && body <= 19)) m = RUN;
        else if (!ground) m = rising ? RISE : FALL;
        else if (moving) m = WALK;

        const bool turned = mode_ != NONE && right != right_;
        if (mode_ == NONE || now < since_) { plan_.clear(); since_ = now; }
        else if (turned && (m == IDLE || m == WALK || m == RUN)) go(now, { TURN_ }, 0, m == RUN ? 4 : 0);   // running, only the swing itself: then the cloth is on her elbow again
        else if (m != mode_) {
            const bool air = mode_ == RISE || mode_ == FALL;
            if (m == CROUCH) { if (air) go(now, { KNEEL_ }); else go(now, { KNEEL_ }, 3); }
            else if (m == FALL) { if (mode_ == WHIP) go(now, { OPEN_ }, 1); else go(now, { OPEN_ }); }
            else if (m == RUN) { if (air) go(now, { LAND_ }, 3, 1); else go(now, { START_ }, 0, 1); }
            else if (m == WALK && mode_ == RUN) go(now, {});
            else if (m == WALK || m == IDLE) {
                if (mode_ == FALL) go(now, { LAND_ });
                else if (mode_ == RUN) go(now, { STOP_ });
                else if (mode_ == WHIP) go(now, { RECOVER_ });
                else if (mode_ == HURT) go(now, { STOP_ }, 4);
                else if (mode_ == WALK) go(now, { STOP_ }, 7);
                else if (mode_ == CROUCH || mode_ == POSE || mode_ == RISE) go(now, { STOP_ }, 7);
                else go(now, {});
            }
            else go(now, {});
        }
        mode_ = m; right_ = right;
        const float t = now - since_;
        if (pose >= 0) return pose;
        constexpr float STEP = .058f;
        const int k = (int)(t / STEP);
        if (k < (int)plan_.size()) return plan_[(size_t)k];
        const float l = t - STEP * (float)plan_.size();
        switch (m) {
            case WALK:   return loop(WALK_, l, .110f);
            case RUN:    return at(RUN_, body == 10 ? 8 : body - 12);   // one drawing for each cel of the body: the cloth is caught on the elbow
            case RISE:   return loop(RISE_, l, .110f);
            case FALL:   return loop(FALL_, l, .080f);
            case CROUCH: return at(CROUCH_, (int)(l / .14f));       // comes to rest
            case HURT:   return at(HURT_, (int)(l / .10f));
            default:     return loop(IDLE_, l, .60f);
        }
    }

    // the part of the layer that has anything drawn, turned the way she faces; empty: nothing to draw at all
    SDL_Rect box(int frame, bool front, bool right) const {
        SDL_Rect b = boxes_[(size_t)frame * 2 + front];
        if (right) b.x = W - b.x - b.w;
        return b;
    }
    // one layer of the cel, cut to its box, turned the way she faces. Behind her it takes the shade of body and hair, over the armour her hair
    // stays on top of it. napeX, napeY: the nape in the body cel; src: the body cel on its sheet (rows of the mask), null: no mask;
    // above: rows it reaches over the origin of the cel; hole: nothing under the body (see-through afterimages)
    void paint(std::vector<uint32_t>& out, int frame, bool front, bool right, int napeX, int napeY, const SDL_Rect* src, int above, bool hole = false) const {
        const SDL_Rect b = box(frame, front, right);
        out.resize((size_t)b.w * b.h);
        if (out.empty()) return;
        const uint32_t* a = &art_[(size_t)W * 2 * H * frame + (front ? W : 0)];
        const int ox = right ? W - 1 - OX : OX;
        // the body under the cape, with a rim of two so that the neighbours need no checks (this runs in the middle of play)
        constexpr int R = 2;
        const int M = b.w + 2 * R;
        static thread_local std::vector<uint8_t> rim;
        rim.assign((size_t)M * (b.h + 2 * R), 0);
        if (src) for (int y = 0; y < b.h + 2 * R; ++y) {
            const int sy = b.y + y - R + napeY - OY + above, dx = b.x + napeX - ox - R;   // sheet row, sheet column of rim[0]
            const int x0 = std::max(0, -dx), x1 = std::min(M, src->w - dx);
            if (sy >= 0 && sy < src->h && x1 > x0) std::memcpy(&rim[(size_t)y * M + x0], &mask_[(size_t)(src->y + sy) * maskW_ + src->x + dx + x0], (size_t)(x1 - x0));
        }
        for (int y = 0; y < b.h; ++y) {
            const uint32_t* in = a + (size_t)(b.y + y) * W * 2;
            const uint8_t* m = &rim[(size_t)(y + R) * M + R];
            uint32_t* to = &out[(size_t)y * b.w];
            for (int x = 0; x < b.w; ++x, ++m) {
                uint32_t c = in[right ? W - 1 - b.x - x : b.x + x];
                if (c >> 24) {
                    const int on = *m;
                    int q = 4;                                     // quarters of the light
                    if (front) {
                        if (on == 2) c = 0;
                        else if (m[-M] == 2 || m[-1] == 2 || m[1] == 2) q = 2;
                    } else if (on && hole) c = 0;
                    else if (!on) {
                        if (m[-1] || m[1] || m[-M] || m[M]) q = 1;
                        else if ((H == HMAX && m[-2 * M] == 2) || m[-M - 1] == 2 || m[-M + 1] == 2 || m[-2] == 2 || m[2] == 2) q = 2;
                    }
                    if (q < 4 && c) c = 0xFF000000u | ((c >> 16 & 255) * q / 4) << 16 | ((c >> 8 & 255) * q / 4) << 8 | (c & 255) * q / 4;
                }
                to[x] = c;
            }
        }
    }
    int slantRow() const { return H == HMAX ? idleRow() - 208 : maskW_ ? (int)(mask_.size() / maskW_) - 56 : 0; }   // those of the slanted strokes come before them; last on 200 lines
    int idleRow() const { return maskW_ ? (int)(mask_.size() / maskW_) - 184 : 0; }   // the masks of the cels of rest are the last ones

private:
    enum Kind { IDLE_, WALK_, RUN_, START_, STOP_, TURN_, RISE_, OPEN_, FALL_, LAND_, KNEEL_, CROUCH_, KWHIP_, WHIP_, RECOVER_, HURT_, FRONT_, SWING_, LADDER_, DEFEAT_, KINDS };   // order of tools/uhr_cape.py
    int first_[KINDS] = {}, count_[KINDS] = {};
    std::vector<Cel> cels_;
    std::vector<uint8_t> mask_;
    std::vector<uint32_t> art_;
    std::vector<SDL_Rect> boxes_;                                 // of every layer: what is drawn
    int maskW_ = 0;
    Mode mode_ = NONE;
    bool right_ = false;
    float since_ = 0;
    std::vector<int> plan_;                                       // the passage being played before the loop

    int at(Kind k, int i) const { return first_[k] + (i < 0 ? 0 : i >= count_[k] ? count_[k] - 1 : i); }
    int loop(Kind k, float t, float each) const { return first_[k] + (int)(t / each) % count_[k]; }
    void go(float now, std::initializer_list<Kind> p, int from = 0, int leave = 0) {   // a passage: its cels from one on, without the last ones
        plan_.clear(); since_ = now;
        for (Kind k : p) for (int i = from; i < count_[k] - leave; ++i) plan_.push_back(first_[k] + i);
    }
};
