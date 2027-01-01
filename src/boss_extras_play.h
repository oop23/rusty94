// The extra attacks of the West bosses: scripts, touch, drawing (T239). Part of game.cpp.
namespace {
using BX = BossExtras;
constexpr float kBxTick = 1.0f / 14.1f;
constexpr uint8_t kBxVio[4][3] = { { 41, 16, 74 }, { 99, 41, 148 }, { 189, 107, 231 }, { 255, 231, 255 } };
constexpr uint8_t kBxBone[4][3] = { { 57, 41, 49 }, { 123, 99, 90 }, { 206, 181, 148 }, { 255, 247, 222 } };
constexpr uint8_t kBxStone[4][3] = { { 41, 41, 57 }, { 82, 82, 107 }, { 140, 140, 165 }, { 214, 214, 231 } };
constexpr uint8_t kBxLeaf[4][3] = { { 16, 41, 33 }, { 41, 90, 41 }, { 107, 156, 57 }, { 222, 239, 132 } };
constexpr uint8_t kBxSea[4][3] = { { 8, 41, 82 }, { 24, 99, 148 }, { 82, 181, 206 }, { 222, 255, 255 } };
constexpr uint8_t kBxSilk[4][3] = { { 66, 66, 90 }, { 123, 123, 148 }, { 189, 189, 206 }, { 247, 247, 255 } };
constexpr uint8_t kBxNight[4][3] = { { 24, 8, 41 }, { 82, 33, 107 }, { 173, 66, 140 }, { 255, 156, 140 } };

const uint8_t (*bxRamp(BX::Look l))[3] {
    switch (l) {
        case BX::BOLT: case BX::ICE: case BX::STAR: return kWireCold;
        case BX::FIRE: case BX::EMBER: case BX::BREATH: return kWireHot;
        case BX::BONE: case BX::RIB: return kBxBone;
        case BX::STONE: case BX::ROCK: case BX::FEATHER: return kBxStone;
        case BX::THORN: case BX::POLLEN: return kBxLeaf;
        case BX::WATER: case BX::BUBBLE: return kBxSea;
        case BX::SILK: case BX::GLOB: case BX::KNIFE: return kBxSilk;
        case BX::SHADE: case BX::BAT: return kBxNight;
        default: return kBxVio;
    }
}
BX::Look bxSign(int boss) {   // whose sign opens before an attack
    static const BX::Look k[13] = { BX::STAR, BX::STAR, BX::BAT, BX::ROCK, BX::SOUL, BX::GLOB, BX::BUBBLE, BX::POLLEN, BX::RIB, BX::SOUL, BX::ICE, BX::SOUL, BX::EMBER };
    return k[std::clamp(boss, 0, 12)];
}
// does the line a-b touch the box? (own arithmetic: the small SDL of the 3DS has no such call)
bool bxCrosses(float ax, float ay, float bx, float by, float x0, float y0, float x1, float y1) {
    float from = 0.0f, to = 1.0f;
    const float p[4] = { ax - bx, bx - ax, ay - by, by - ay }, q[4] = { ax - x0, x1 - ax, ay - y0, y1 - ay };
    for (int k = 0; k < 4; ++k) {
        if (std::fabs(p[k]) < 0.001f) { if (q[k] < 0.0f) return false; continue; }
        const float u = q[k] / p[k];
        if (p[k] < 0.0f) from = std::max(from, u); else to = std::min(to, u);
    }
    return from <= to;
}
float bxHash(int n) { n = (n << 13) ^ n; return (float)((n * (n * n * 15731 + 789221) + 1376312589) & 0x7FFFFFFF) / 2147483648.0f; }
}  // namespace

bool Game::bossExtrasOn() const {
    return extraAttacks_ && westernMode_ && difficulty_ != 2 && !origPhysics_ && !bossTest_ && boss_.active && !boss_.defeated && boss_.hp > 0 && !player_.dying;
}

// the floor under a column of the arena, or -1 where there is none (the gaps of the garden)
float Game::bossExtraFloor(float x, float top) const {
    if (currentStage_ == 8) return 172.0f;
    if (player_.onGround && std::fabs(x - player_.x) < 20.0f) return player_.y;      // the step she stands on
    const float y = findFloorY(x, top + 72.0f);
    return y > top + 214.0f ? -1.0f : y;
}

// True while the boss is held by one of its extra attacks: its own clock then stands still. `ready`: between two rounds of its script.
bool Game::bossExtra(float dt, bool ready) {
    BX& e = boss_.ex;
    for (BX::Bit& b : e.bits) { b.t += dt; b.vy += 260.0f * dt; b.x += b.vx * dt; b.y += b.vy * dt; }
    e.bits.erase(std::remove_if(e.bits.begin(), e.bits.end(), [](const BX::Bit& b) { return b.t >= b.life; }), e.bits.end());
    if (!bossExtrasOn()) { e.haz.clear(); e.act = 0; return false; }
    if (currentStage_ == 8) {                       // everything rides with the cart
        if (e.haveScroll) { const float d = stage5ScrollX_ - e.scroll; if (std::fabs(d) > 200.0f) e.haz.clear(); for (BX::Haz& h : e.haz) { h.x += d; h.px += d; h.x2 += d; } }
        e.scroll = stage5ScrollX_; e.haveScroll = true;
    }
    e.acc += dt;
    for (int guard = 0; e.acc >= kBxTick; ++guard) {
        if (guard >= 4) { e.acc = 0.0f; break; }
        e.acc -= kBxTick;
        bossExtraTick(ready);
    }
    e.glow += ((e.act && (bossGuarded() || e.t < 26) ? 1.0f : 0.0f) - e.glow) * std::min(1.0f, dt * 9.0f);
    const SDL_Rect pb = getPlayerHitbox();
    const int dmg = difficulty_ == 0 ? 2 : 3;
    for (BX::Haz& h : e.haz) {
        if (!h.alive || !h.hot()) continue;
        bool hit = false;
        if (h.kind == BX::PILLAR) hit = rectOverlap(pb, SDL_Rect{ (int)(h.x - h.w), (int)(h.y - h.h), (int)(2.0f * h.w), (int)h.h });
        else if (h.kind == BX::SHOT) hit = rectOverlap(pb, SDL_Rect{ (int)(h.x - h.w), (int)(h.y - h.h), (int)(2.0f * h.w), (int)(2.0f * h.h) });
        else {
            hit = bxCrosses(h.x, h.y, h.x2, h.y2, pb.x - h.w, pb.y - h.w, pb.x + pb.w + h.w, pb.y + pb.h + h.w);
        }
        if (!hit) continue;
        const int before = player_.hp;
        damagePlayer(h.look == BX::BOLT ? dmg - 1 : dmg, player_.x < h.x ? -1.0f : 1.0f);
        if (player_.hp < before) ++e.hits;
        if (h.kind == BX::SHOT && h.look != BX::KNIFE) { h.alive = false; bossExtraPuff(h); }
    }
    return e.act != 0;
}

// The sign round a boss that casts keeps the lash off (WHIP_BLOCK); the spider and the flowers go on fighting meanwhile.
bool Game::bossGuarded() const { return boss_.ex.act != 0 && boss_.bossId != 5 && boss_.bossId != 7 && bossExtrasOn(); }

// The same for a boss that stands still while it casts: keeps its pose, lets it hurt by touch. True: its own clock waits.
bool Game::bossHeld(float dt, bool ready) {
    Boss1& b = boss_; BX& e = b.ex;
    const bool was = e.act != 0;
    const bool held = bossExtra(dt, ready);
    if (held && !was) {
        if (marquisBoss()) { b.b3PX = b.x; b.b3PY = b.y; }                // he flashes from place to place: caught between two of them he was drawn where he was not
        for (Boss1::B3Obj& o : b.b3Objs) if (gateauCodeBoss()) { spawnHitSparks(o.x, o.y - 8.0f, 6); o.alive = false; }   // what he threw goes back to him
        if (gateauCodeBoss()) b.b3Objs.clear();
        e.keepSub = b.b3Sub; e.keepT = b.b3T; e.wasT = -1;
    }
    if (!held) { if (was) { b.b3Sub = e.keepSub; b.b3T = e.keepT; } return false; }
    if (e.t != e.wasT) {
        e.wasT = e.t;
        if (b.bossId == 2) b.b2Anim = 38 + e.t % 3;
        else if (gateauCodeBoss()) { b.b3Sub = 3; b.b3T = std::min(e.t + 1, 6); }
        else if (maryBoss()) { b.b3Sub = 2; b.b3T = std::min(e.t + 1, 2); }     // before the discs of 1993 come: they would hide her
        else if (marquisBoss()) { b.b3Sub = 2; b.b3T = std::min(e.t + 1, 23); }
        else if (b.bossId == 8) { if (e.act == 1) b.b3T = e.keepT; else { b.b3Sub = 1; b.b3T = 6 + (int)(6.0f * std::sin(e.t * 0.35f)) + 6; } }
        else if (b.bossId == 3) b.b3T = e.keepT + (e.t & 31);
    }
    if (b.bossId != 2) b.shielded = true;
    if (b.bossId != 2 && joTouches(getPlayerHitbox(), bossRect(0, 0))) damagePlayer(difficulty_ == 0 ? 2 : 3, player_.x < b.x ? -1.0f : 1.0f);
    return true;
}

void Game::bossExtraPuff(const BX::Haz& h) {
    for (int i = 0; i < 12; ++i) {
        const float a = i * 0.5236f + (std::rand() % 50) * 0.01f, v = 50.0f + std::rand() % 90;
        boss_.ex.bits.push_back({ h.look, h.x, h.y, std::cos(a) * v + h.vx * 3.0f, std::sin(a) * v * 0.7f - 30.0f, 0.0f, 0.30f + (std::rand() % 25) * 0.01f });
    }
}

// the lash and what she throws knock the frail ones out of the air
bool Game::bossExtraHit(const SDL_Rect& r) {
    bool hit = false;
    for (BX::Haz& h : boss_.ex.haz) {
        if (!h.alive || !h.frail || (h.look == BX::SOUL && h.t < h.warn) || !rectOverlap(r, SDL_Rect{ (int)(h.x - h.w - 4), (int)(h.y - h.h - 4), (int)(2.0f * h.w) + 8, (int)(2.0f * h.h) + 8 })) continue;
        h.alive = false; hit = true; bossExtraPuff(h); spawnHitSparks(h.x, h.y, 5); player_.score += 50;
    }
    return hit;
}

void Game::bossExtraTick(bool ready) {
    BX& e = boss_.ex;
    const int id = gateauCodeBoss() ? (boss_.bossId == 9 ? 9 : 4) : maryBoss() ? 10 : marquisBoss() ? 11 : wyvernOn() ? 1 : boss_.bossId;
    const bool easy = difficulty_ == 0;
    const float sx = currentStage_ == 8 ? camX_ + (curViewW() - 640) * 0.5f : id == 2 && e.act ? e.left : id == 2 ? camX_ + (curViewW() - 640) * 0.5f : bossLockMinX_, sy = currentStage_ == 8 ? 0.0f : id == 6 ? arenaScrollY() : wyvernOn() ? wf_.sy : bossTrigger_.active ? bossTrigger_.lockY : 0.0f;
    const float edge = std::max(0.0f, (curViewW() - 640) * 0.5f);      // the wide picture shows more: what flies in starts behind its edge
    const float px = std::clamp(player_.x, sx + 24.0f, sx + 616.0f), py = player_.y;
    auto snd = [&](SfxId uc, SfxId old, float pitch = 1.0f, float vol = 1.0f) { if (newSfx()) audio_.playQuiet(uc, uc == SfxId::HISS || uc == SfxId::CAPE_2 || uc == SfxId::PETALS_2 ? vol : std::min(vol, 0.55f), pitch); /* the other effects play at 0.3 to 0.46 */ else audio_.playSfx(old); };

    // ---- the hazards, one step
    unsigned heard = 0;                                                // a ray of seven pieces is heard once, not seven times over (T298)
    for (size_t i = 0; i < e.haz.size(); ++i) {
        BX::Haz& h = e.haz[i];
        h.px = h.x; h.py = h.y; ++h.t;
        if (h.t == h.warn && h.kind != BX::SHOT && !(heard >> (int)h.look & 1u)) {
            heard |= 1u << (int)h.look;
            switch (h.look) {
                case BX::BOLT: snd(SfxId::THUNDER, SfxId::LIGHTNING, 1.0f, 0.55f); shakeTimer_ = std::max(shakeTimer_, 0.10f); break;
                case BX::FIRE: snd(SfxId::GIANT_FIRE, SfxId::SSG_2C, 1.25f, 0.8f); break;
                case BX::BONE: case BX::THORN: snd(h.look == BX::BONE ? SfxId::BREAK_BONES : SfxId::BREAK_THING, SfxId::SSG_12, 1.1f, 0.8f); break;
                case BX::STONE: snd(SfxId::BREAK_STONE, SfxId::SSG_12); break;
                case BX::ICE: snd(SfxId::ICE, SfxId::SSG_2C, 1.15f, 0.42f); break;
                case BX::WATER: snd(SfxId::DEATH_WATER, SfxId::SSG_1E, 1.2f); break;
                case BX::SILK: snd(SfxId::HISS, SfxId::SSG_19, 1.3f, 1.6f); break;
                case BX::SHADE: snd(SfxId::BREAK_GHOST, SfxId::SSG_28, 1.2f, 0.7f); break;
                default: snd(SfxId::GIANT_LASER, SfxId::SSG_21, 1.2f, 0.75f); break;
            }
        }
        if (h.kind == BX::PILLAR && h.speed > 0.0f) {
            // the shadow follows her until it stands still and strikes; the whirl comes after her with a swing it cannot stop at once
            const bool follow = h.look == BX::SHADE ? h.t < h.warn - 8 : h.t >= h.warn;
            if (h.look == BX::SHADE) h.vx = follow ? std::clamp(px - h.x, -h.speed, h.speed) : 0.0f;
            else if (follow) h.vx = std::clamp(h.vx + (px > h.x ? 0.7f : -0.7f), -h.speed, h.speed);
            const float nx = std::clamp(h.x + h.vx, sx + 12.0f, sx + 628.0f), fl = h.look == BX::WATER ? findFloorY(nx, h.y - 12.0f) : bossExtraFloor(nx, sy);
            if (fl > 0.0f && (h.look == BX::SHADE || std::fabs(fl - h.y) < 10.0f)) { h.x = nx; h.y = fl; } else h.vx = 0.0f;
            if (h.look == BX::WATER && follow && (h.t - h.warn) % 9 == 0) snd(SfxId::DEATH_WATER, SfxId::SSG_1E, 1.5f, 0.35f);
        }
        if (h.kind == BX::SHOT && h.t >= h.warn) {
            if (h.t == h.warn && h.speed > 0.0f) {
                const float dx = player_.x - h.x, dy = player_.y - 20.0f - h.y, d = std::max(8.0f, std::hypot(dx, dy));
                h.vx = dx / d * h.speed; h.vy = dy / d * h.speed;
            }
            h.vy += h.g; h.vx += h.ax; h.x += h.vx; h.y += h.vy;
            if (h.look == BX::EMBER) h.y = h.waveY(0);
            if (h.look == BX::RIB) {                          // out over her head, back along the floor
                if (h.vx > -3.0f && h.y < h.y2) h.y = std::min(h.y2, h.y + 3.5f);
                if (h.vx > 0.0f && h.x > h.x2) h.alive = false;
            }
            if (h.look == BX::POLLEN) h.x += 3.0f * std::sin(h.t * 0.33f + h.seed);
            if (h.floor && h.vy > 0.0f && h.y >= h.y2 - h.h) {
                h.alive = false; h.y = h.y2 - h.h; bossExtraPuff(h);
                if (h.look == BX::ROCK) { snd(SfxId::BREAK_STONE, SfxId::SSG_12, 0.9f + 0.05f * (h.seed % 5), 0.8f); shakeTimer_ = std::max(shakeTimer_, 0.06f); }
                else if (h.look == BX::ICE) snd(SfxId::ICE, SfxId::SSG_1B, 1.5f, 0.45f);
                else if (h.look == BX::RIB) snd(SfxId::BREAK_BONES, SfxId::SSG_1B, 1.3f, 0.6f);
            }
            if (h.x < sx - 90.0f - edge || h.x > sx + 730.0f + edge || h.y > sy + 260.0f || h.y < sy - 220.0f) h.alive = false;
        }
        if (h.t >= h.warn + h.live) h.alive = false;
    }
    e.haz.erase(std::remove_if(e.haz.begin(), e.haz.end(), [](const BX::Haz& h) { return !h.alive; }), e.haz.end());

    // ---- the ways to make one
    auto pillar = [&](BX::Look l, float x, int warn, int live, float w, float h) {
        x = std::clamp(x, sx + 12.0f, sx + 628.0f);
        const float fl = bossExtraFloor(x, sy);
        if (fl < 0.0f) return;
        BX::Haz z; z.kind = BX::PILLAR; z.look = l; z.x = z.px = x; z.y = z.py = fl; z.warn = warn; z.live = live; z.w = w; z.h = h; z.seed = ++e.count; e.haz.push_back(z);
    };
    auto shot = [&](BX::Look l, float x, float y, float vx, float vy, int wait, float w, float h) -> BX::Haz& {
        BX::Haz z; z.kind = BX::SHOT; z.look = l; z.x = z.px = x; z.y = z.py = y; z.vx = vx; z.vy = vy; z.warn = wait; z.live = 110; z.w = w; z.h = h; z.seed = ++e.count; e.haz.push_back(z);
        return e.haz.back();
    };
    auto beam = [&](BX::Look l, float x, float y, float x2, float y2, int warn, int live, float w) {
        BX::Haz z; z.kind = BX::BEAM; z.look = l; z.x = z.px = x; z.y = z.py = y; z.x2 = x2; z.y2 = y2; z.warn = warn; z.live = live; z.w = w; z.seed = ++e.count; e.haz.push_back(z);
    };
    // a row that hangs under the ceiling and falls all but a gap two places wide, near enough to Rusty to be reached
    auto curtain = [&](BX::Look l, int wait) {
        const int here = std::clamp((int)((px - sx) / 40.0f), 0, 15), gap = std::clamp(here + (std::rand() % 2 ? 1 : -1) * (1 + std::rand() % (easy ? 2 : 3)), 0, 13);
        for (int k = 0; k < 16; ++k) {
            if (k >= gap && k < gap + 3) continue;
            const float x = sx + 20.0f + k * 40.0f, fl = bossExtraFloor(x, sy);
            BX::Haz& z = shot(l, x, sy + 22.0f + (k & 1) * 5.0f, 0.0f, 3.0f, wait, 5.0f, 11.0f);
            z.g = 1.1f; z.floor = fl > 0.0f; z.y2 = fl;
        }
    };
    if (player_.onGround) e.atY = player_.y;
    const float lowY = currentStage_ == 8 ? (e.atY > 0.0f ? e.atY : 150.0f) : bossExtraFloor(px, sy) > 0.0f ? bossExtraFloor(px, sy) : sy + 176.0f;
    auto lance = [&](BX::Look l, bool right, bool low, int wait, float v) { shot(l, right ? sx + 652.0f + edge : sx - 12.0f - edge, lowY - (low ? 8.0f : 29.0f), right ? -v : v, 0.0f, wait, 10.0f, 3.0f); };

    // ---- when it begins
    if (!e.act) {
        if (e.clock < e.next) ++e.clock;
        const float left = (float)boss_.hp / std::max(1, boss_.maxHp);
        static const int kHas[13] = { 0, 2, 2, 2, 2, 2, 2, 1, 3, 3, 3, 3, 0 };
        static const int forced = std::getenv("RUSTY_EXTRA") ? std::atoi(std::getenv("RUSTY_EXTRA")) : 0;   // test: this one only
        const int open = id == 7 && left > 0.6f && !forced ? 0 : std::min(kHas[std::clamp(id, 0, 12)], left > 0.75f ? 1 : left > 0.45f ? 2 : 3);   // the garden: with every flower alive there is no room for more
        if (forced) e.next = 12;
        if (!open || !ready || e.clock < e.next || !e.haz.empty()) return;
        int pick = 1 + std::rand() % open;
        if (pick == e.last && open > 1) pick = pick % open + 1;
        if (forced) pick = std::min(forced, kHas[std::clamp(id, 0, 12)]);
        e.act = e.last = pick; e.t = 0; e.atX = px; e.left = sx;
        static const SfxId kCall[13] = { SfxId::CHARGE, SfxId::BEAST_A, SfxId::BREAK_GHOST, SfxId::BEAST_B, SfxId::CHARGE, SfxId::HISS, SfxId::BEAST_B, SfxId::PETALS_2, SfxId::GIANT_GROWL, SfxId::CHARGE, SfxId::CHARGE, SfxId::GIANT_INHALE, SfxId::CHARGE };
        snd(kCall[std::clamp(id, 0, 12)], SfxId::SSG_29, 1.0f, id == 5 || id == 7 ? 1.5f : id == 1 || id == 3 || id == 6 || id == 8 ? 0.34f : 0.6f);   // a cry sits with the other effects, not over them
        return;
    }

    const int t = ++e.t;
    auto done = [&](int at) { if (t >= at && e.haz.empty()) { e.act = 0; e.clock = 0; e.next = (easy ? 11 : 8) * 14 + std::rand() % 40; } };
    const float bx = wyvernOn() ? wf_.hx : boss_.x, by = wyvernOn() ? wf_.hy : boss_.y;
    const float mid = sx + 320.0f;
    switch (id * 10 + e.act) {
    // ---- 1: the wyvern and its rider
    case 11:   // the rider calls the storm: a spear of lightning where she stands, again and again, the last three at once
        if (t >= 10 && t <= 34 && (t - 10) % (easy ? 12 : 8) == 0) pillar(BX::BOLT, px, 15, 3, 13.0f, 190.0f);
        if (t == 46) for (int k = -1; k <= 1; ++k) pillar(BX::BOLT, px + k * 112.0f, 17, 4, 13.0f, 190.0f);
        done(50); break;
    case 12:   // wing beats: wisps of embers that fly along a wave; she passes under a crest
        if (t >= 12 && (t - 12) % (easy ? 20 : 15) == 0 && (t - 12) / (easy ? 20 : 15) < 4) {
            const bool right = wf_.x > player_.x;
            const float phase = std::rand() % 628 * 0.01f;
            for (int k = 0; k < 2; ++k) {
                BX::Haz& z = shot(BX::EMBER, right ? sx + 648.0f + edge + k * 14.0f : sx - 8.0f - edge - k * 14.0f, 0.0f, right ? -9.0f : 9.0f, 0.0f, 3, 7.0f, 4.0f);
                z.x2 = lowY - 42.0f; z.y2 = phase - k * 0.56f; z.y = z.py = z.waveY(0); z.frail = true;
            }
            snd(SfxId::CAPE_2, SfxId::SSG_19, 0.7f, 1.4f);
        }
        done(30); break;
    // ---- 2: the vampiress
    case 21:   // bats out of her cloak, one after the other
        if (t == 4) for (int k = 0; k < (easy ? 4 : 6); ++k) {
            const float a = k * 1.05f; BX::Haz& z = shot(BX::BAT, bx + std::cos(a) * 58.0f, by - 34.0f + std::sin(a) * 30.0f, 0, 0, 14 + k * 7, 7.0f, 5.0f);
            z.speed = 13.0f; z.frail = true;
        }
        if (t >= 18 && t < 18 + (easy ? 4 : 6) * 7 && (t - 18) % 7 == 0) { snd(SfxId::BAT_CRY, SfxId::SSG_19, 1.0f + 0.03f * softRand(5), 0.5f); if (newSfx()) audio_.playQuiet(SfxId::WING_BEAT, 0.45f, 1.15f); }
        done(20); break;
    case 22:   // her shadow leaves her, creeps after Rusty, stands still, and stands up
        if (t == 6 || t == 44 || (!easy && t == 82)) {
            pillar(BX::SHADE, std::clamp(bx, px - 190.0f, px + 190.0f), easy ? 34 : 30, 5, 15.0f, 84.0f);
            if (!e.haz.empty()) e.haz.back().speed = 9.0f;
            snd(SfxId::HISS, SfxId::SSG_28, 0.7f, 1.2f);
        }
        done(84); break;
    // ---- 3: the winged statue
    case 31:   // stones from the vault: each shows its place on the floor first
        if (t >= 6 && t <= 60 && (t - 6) % (easy ? 9 : 6) == 0) {
            const bool on = ((t - 6) / (easy ? 9 : 6)) % 2 == 0; const float x = on ? px : sx + 30.0f + std::rand() % 580, fl = bossExtraFloor(x, sy);
            if (fl > 0.0f) { BX::Haz& z = shot(BX::ROCK, x, sy - 8.0f, 0, 2.0f, 13, 10.0f, 9.0f); z.g = 1.5f; z.floor = true; z.y2 = fl; }
        }
        done(62); break;
    case 32: if (t == 6 || t == 32 || (!easy && t == 58)) curtain(BX::FEATHER, 17); done(60); break;
    // ---- 4 and 9: Brian Gateau, knives, bombs and magic
    case 41: case 91: {   // knives hang round the place where she stood, then go for it one by one
        const int n = id == 9 ? 9 : easy ? 6 : 7;
        if (t == 6 || (id == 9 && t == 44)) {
            const float cx = px, cy = py - 20.0f;
            for (int k = 0; k < n; ++k) {
                const float a = 3.14159f + 3.14159f * k / (n - 1), r = 118.0f;
                BX::Haz& z = shot(BX::KNIFE, cx + std::cos(a) * r, cy + std::sin(a) * r * 0.92f, -std::cos(a) * 21.0f, -std::sin(a) * 21.0f * 0.92f, 15 + k * 3, 5.0f, 4.0f);
                z.live = 7;      // it breaks just past the middle of the ring
                z.floor = true; const float fl = bossExtraFloor(cx, sy); z.y2 = fl > 0.0f ? fl : sy + 200.0f;
            }
            snd(SfxId::CLINK, SfxId::SSG_19, 1.2f);
        }
        if (t >= 21 && (t - 21) % 38 < n * 3 && (t - 21) % 3 == 0 && (id == 9 ? t < 100 : t < 59)) snd(SfxId::CLINK, SfxId::SSG_0B, 1.5f, 0.6f);
        done(id == 9 ? 50 : 20); break; }
    case 42: case 92:     // he lays seals where she has been; they sleep, then all burst at once (on the roof of the castle one after the other)
        if (t >= 6 && (t - 6) % 8 == 0 && (t - 6) / 8 < (easy ? 5 : 7)) {
            const int k = (t - 6) / 8;
            pillar(BX::FIRE, px, (id == 9 ? 60 + k * 4 : 66) - (t - 6), 5, 17.0f, 96.0f);
            snd(SfxId::CLINK, SfxId::SSG_0B, 0.7f, 0.6f);
        }
        done(64); break;
    case 93:              // lines of light from his hand to the floor, twice, the second time between the first
        if (t == 6 || t == 32 || t == 58) for (int k = -2; k <= 2; ++k) {
            const float x = px + (k * 2 + (t == 32 ? 1 : 0)) * 62.0f, fl = bossExtraFloor(std::clamp(x, sx + 8.0f, sx + 632.0f), sy);
            if (fl > 0.0f && x > sx && x < sx + 640.0f) beam(BX::LIGHT, bx, by - 26.0f, x, fl, 17, 4, 3.0f);
        }
        done(60); break;
    // ---- 5: the spider on the rails
    case 51:              // balls of web, thrown high
        if (t >= 6 && t <= 46 && (t - 6) % (easy ? 11 : 8) == 0) {
            const float T = 21.0f, tx = px + (float)(std::rand() % 50 - 25);
            BX::Haz& z = shot(BX::GLOB, bx, by + 10.0f, (tx - bx) / T, 0.0f, 0, 7.0f, 7.0f);
            z.g = 0.9f; z.vy = (lowY - 6.0f - z.y - 0.5f * z.g * T * (T + 1)) / T; z.floor = true; z.y2 = lowY; z.frail = true;
            snd(SfxId::BREAK_SPLAT, SfxId::SSG_19, 1.4f, 0.6f);
        }
        done(48); break;
    case 52:              // needles of silk along the rails, low and high by turns: a jump, a crouch
        if (t >= 6 && (t - 6) % (easy ? 17 : 13) == 0 && (t - 6) / (easy ? 17 : 13) < 5) { const int k = (t - 6) / (easy ? 17 : 13); for (int m = 0; m < 2; ++m) lance(BX::STAR, k != 3, k % 2 == 0, 12 + m * 2, 17.0f); snd(SfxId::HISS, SfxId::SSG_19, 1.5f, 1.6f); }
        done(40); break;
    // ---- 6: the serpent
    case 61:              // a whirl rises and comes after her; it is slow to turn, and low enough to be jumped
        if (t == 6) { pillar(BX::WATER, px < mid ? sx + 560.0f : sx + 80.0f, 18, easy ? 50 : 66, 10.0f, 28.0f); if (!e.haz.empty()) {
            BX::Haz& z = e.haz.back(); z.speed = easy ? 6.0f : 7.5f;
            if (const float fl = findFloorY(z.x, sy + 150.0f); fl < sy + 240.0f) z.y = z.py = fl;        // on the bottom of the pool, not on a ledge over it
        } }
        done(30); break;
    case 62:              // a ring of bubbles that widens slowly
        if (t == 6 || (!easy && t == 26)) {
            const int n = easy ? 8 : 10;
            for (int k = 0; k < n; ++k) { const float a = (k + (t == 26 ? 0.5f : 0.0f)) * 6.2832f / n; BX::Haz& z = shot(BX::BUBBLE, bx, by - 12.0f, std::cos(a) * 7.0f, std::sin(a) * 5.5f, 0, 7.0f, 7.0f); z.frail = true; }
            snd(SfxId::DEATH_WATER, SfxId::SSG_1E, 1.6f, 0.7f);
        }
        done(30); break;
    // ---- 7: the five flowers
    case 71:              // (the thorns out of the floor are gone, T287: with flowers that hurt they left no place to stand)
                          // pollen sinks through the garden; a lash clears the way
        if (t >= 4 && t <= 60 && (t - 4) % (easy ? 7 : 5) == 0) { BX::Haz& z = shot(BX::POLLEN, sx + 40.0f + std::rand() % 560, sy + 10.0f, 0, 3.0f, 5, 5.0f, 5.0f); z.frail = true; z.floor = true; z.y2 = sy + 230.0f; z.live = 80; }
        done(62); break;
    // ---- 8: the Great Skeleton
    case 81: {            // ribs stand up out of the floor and run from him to the far wall
        // his hand goes up, comes down on the wall, and only then they run: one jump clears them. Back again only when he is nearly done
        const int k = t - 16;
        const bool back = !easy && boss_.hp * 5 < boss_.maxHp * 2;
        if (k == 0) { shakeTimer_ = std::max(shakeTimer_, 0.18f); snd(SfxId::BLOCK_SLAM, SfxId::SSG_25, 0.9f, 0.6f); }
        if (k >= 0 && k < 28) pillar(BX::BONE, sx + 470.0f - k * 17.0f, 14, 2, 8.0f, 18.0f);
        if (back && k >= 48 && k < 76) pillar(BX::BONE, sx + 11.0f + (k - 48) * 17.0f, 14, 2, 8.0f, 18.0f);
        done(back ? 94 : 46); break; }
    case 82:              // breath along the bridge: over her head, along the floor, over her head again
        if (t == 8 || t == 40 || (t == 72 && !easy)) {             // he draws breath for 22 ticks each time
            const float y = lowY - (t == 40 ? 6.0f : 31.0f);
            beam(BX::BREATH, bx - 18.0f, by + 22.0f, bx - 58.0f, y, 22, 3, 4.0f); beam(BX::BREATH, bx - 58.0f, y, sx - 10.0f, y, 22, 3, 4.0f);
        }
        done(easy ? 42 : 74); break;
    case 83:              // his own bones, thrown so that they come back: over her head, then along the floor
        if (t >= 6 && (t - 6) % 32 == 0 && (t - 6) / 32 < (easy ? 2 : 3)) {
            const bool far_ = (t - 6) / 32 != 1;
            const float reach = std::max(120.0f, far_ ? bx - sx - 24.0f : bx - px + 30.0f);
            BX::Haz& z = shot(BX::RIB, bx - 20.0f, lowY - 29.0f, 0, 0, 7, 8.0f, 4.0f);
            z.ax = 0.52f; z.vx = -std::sqrt(2.0f * z.ax * reach); z.y2 = lowY - 8.0f; z.x2 = bx - 10.0f; z.frail = true;
            snd(SfxId::BREAK_BONES, SfxId::SSG_19, 1.5f, 0.5f);
        }
        done(62); break;
    // ---- 10: Mary
    case 101:             // a ray of cold that leaps between the floor and the vault, each time at another slant
        if (t == 6 || t == 32 || (!easy && t == 58)) {
            float dir = px < bx ? -1.0f : 1.0f; const float d = t == 32 ? 150.0f : t == 6 ? 104.0f : 76.0f, up = sy + 12.0f, base = std::max(lowY, bossExtraFloor(mid, sy));      // the hall's floor, also when she stands on the ledge by the door
            float x = bx, y = by - 24.0f, nx = px;
            for (int k = 0; k < 7; ++k) { const float ny = k & 1 ? up : base; beam(BX::ICE, x, y, nx, ny, 18, 4, 3.0f); x = nx; y = ny; if (nx + dir * d < sx + 10.0f || nx + dir * d > sx + 630.0f) dir = -dir; nx += dir * d; }      // off the walls as well
        }
        done(60); break;
    case 102:             // the floor freezes in strips: first the even ones, then the odd ones
        for (int q = 0; q < 3; ++q) if (t == 6 + q * 26 && (q < 2 || !easy)) for (int k = 0; k < 8; ++k) if ((k + q) % 2 == 0) { const float x = sx + 40.0f + k * 80.0f; if (bossExtraFloor(x, sy) > sy + 120.0f) { pillar(BX::ICE, x - 18.0f, 17, 6, 15.0f, 44.0f); pillar(BX::ICE, x + 18.0f, 17, 6, 15.0f, 38.0f); } }
        done(60); break;
    case 103:             // snow stars leave her in a slow spiral
        if (t >= 6 && t <= (easy ? 54 : 66) && (t - 6) % 3 == 0) {
            const float an = 1.57f + (t - 6) * (easy ? 0.19f : 0.16f) * (e.atX < bx ? 1.0f : -1.0f);
            shot(BX::STAR, bx, by - 20.0f, std::cos(an) * 7.0f, std::sin(an) * 7.0f, 0, 5.0f, 5.0f).frail = true;
            if ((t - 6) % 6 == 0) snd(SfxId::ICE, SfxId::SSG_19, 1.6f, 0.35f);
        }
        done(40); break;
    // ---- 11: the Marquis
    case 111: {           // lightning closes in from both walls, then strikes the middle
        const int gap = easy ? 10 : 8;                      // three on each side with room to stand between them, then two beside the middle: the walls are safe again by then
        for (int k = 0; k < 3; ++k) if (t == 6 + k * gap) { pillar(BX::BOLT, sx + 30.0f + k * 80.0f, 22, 5, 10.0f, 190.0f); pillar(BX::BOLT, sx + 610.0f - k * 80.0f, 22, 5, 10.0f, 190.0f); }
        if (t == 6 + 4 * gap) for (int k = -1; k <= 1; k += 2) pillar(BX::BOLT, mid + k * 48.0f, 24, 5, 10.0f, 190.0f);
        done(40); break; }
    case 112:             // the souls he keeps cross the hall as a wall; there is one way through: under it or over the lowest one
        for (int q = 0; q < 3; ++q) if (t == 6 + q * (easy ? 40 : 32)) {
            const bool right = q == 1, under = (q + e.count) % 2 == 0;
            for (int k = 0; k < 8; ++k) {
                const float y = lowY - 9.0f - k * 20.0f;
                if (under ? k < 3 : k > 0 && k < 6) continue;
                BX::Haz& z = shot(BX::SOUL, right ? sx + 624.0f : sx + 16.0f, y, right ? -8.0f : 8.0f, 0.0f, 20, 6.0f, 6.0f); z.frail = true;
            }
            snd(SfxId::GIANT_SOUL, SfxId::SSG_28, 1.1f, 0.6f);
        }
        done(20); break;
    case 113:             // a net of dark light across the hall
        for (int q = 0; q < 3; ++q) if (t == 6 + q * 25 && (q < 2 || !easy)) for (int k = 0; k < 5; ++k) {
            const float a = sx + 40.0f + k * 140.0f + q * 45.0f, b = a + (q & 1 ? 90.0f : -90.0f);
            if (b < sx + 6.0f || b > sx + 634.0f) continue;
            beam(BX::DARK, a, sy + 6.0f, b, lowY, 18, 4, 3.0f);
        }
        done(60); break;
    default: e.act = 0; e.clock = 0; break;
    }
    if (e.act && t > 220) { e.haz.clear(); e.act = 0; e.clock = 0; }
}

// ---- drawing
void Game::renderBossExtras() {
    const BX& e = boss_.ex;
    const bool old = marquisBoss() && !boss_.b3Objs.empty();             // his lightning of 1993 gets the floor signs and the sparks too
    if (!bossExtrasOn() || (e.haz.empty() && e.bits.empty() && e.glow < 0.02f && !old)) return;
    const float a = std::clamp(e.acc / kBxTick, 0.0f, 1.0f), top = (float)(HUD_H - viewY_);
    const float now = (float)globalTime_;
    const GiantShow::Pen pen(r_, uhr::on);
    using P2 = GiantShow::P2;
    auto X = [&](float x) { return x - viewX_; };
    auto Y = [&](float y) { return (y + top) * 2.0f; };
    auto tri = [&](const uint8_t* c, P2 p, P2 q, P2 r) { pen.colour(c); GiantShow::fill(pen, p, q, r); };
    auto ring = [&](float cx, float cy, float r, const uint8_t (*c)[3], int seed) {      // a flat ring on the floor, eight dashes that run round
        P2 was{};
        for (int k = 0; k <= 48; ++k) {
            const float q = k * 0.1309f; const P2 p{ cx + std::cos(q) * r, cy + std::sin(q) * r * 0.30f };
            if (k && (k + (int)(now * 24.0f) + seed) % 6 < 4) { pen.colour(c[std::sin(q) > 0.2f ? 3 : std::sin(q) > -0.5f ? 2 : 1]); pen.thick(was.x, was.y, p.x, p.y, 1); }
            was = p;
        }
    };
    // the foot of his lightning: sparks that jump off the floor
    auto foot = [&](float x, float y, int seed, const uint8_t (*c)[3]) {
        for (int k = 0; k < 7; ++k) { const float an = 3.14159f * (k + 0.5f) / 7.0f, l = 16.0f + 16.0f * bxHash(seed + k); pen.colour(c[2 + (k & 1)]); pen.line(x, y, x + std::cos(an) * l, y - std::sin(an) * l * 0.8f); }
    };
    // lightning and the white pillar as drawn in 1993, by its row of pieces
    auto mqRow = [&](float x, float floorY, int row) {
        float ox = 1.0f, oy = 1.0f; SDL_RenderGetScale(r_, &ox, &oy); SDL_RenderSetScale(r_, pen.sx, pen.sy);      // sprites are placed in the game's own lines
        const SpriteBank& bk = assets_.boss1M;
        for (int i = 0; i < kMqPillarN[row]; ++i) {
            const MqPart& p = kMqPillar[row][i]; if (p.f >= (int)bk.frames.size()) continue;
            const SpriteRect& sr = bk.frames[p.f];
            bk.draw(r_, westernMode_, p.f, (int)std::lround(x) - viewX_ - sr.ax, HUD_H + (int)std::lround(floorY) - 64 + p.dy - viewY_ - sr.h + 1, false, 255, 255, 255, 255);
        }
        SDL_RenderSetScale(r_, ox, oy);
    };
    if (old) for (const Boss1::B3Obj& o : boss_.b3Objs) if (o.tid == 0x35) {
        const uint8_t (*c)[3] = bxRamp(BX::BOLT); const float x = X(o.x), y = Y(o.y + 64.0f);
        if (o.t < 8) ring(x, y - 3.0f, 14.0f + 18.0f * (1.0f - o.t / 8.0f), c, (int)o.x);
        if (o.t >= 5 && o.t <= 16) foot(x, y, (int)o.x + o.t * 5, c);
    }
    if (e.glow > 0.02f && (!marquisBoss() || e.act)) {        // the sign: two hoops that shut round the boss
        const float bx = wyvernOn() ? wf_.rx : boss_.x + (marquisBoss() ? 26.0f : 0.0f), by = (wyvernOn() ? wf_.ry - 16.0f : currentStage_ == 8 ? boss_.y - 24.0f : boss_.y - 28.0f);
        if (boss_.bossId != 7) {
            const uint8_t (*c)[3] = bxRamp(bxSign(gateauCodeBoss() ? 4 : maryBoss() ? 10 : marquisBoss() ? 11 : boss_.bossId));
            static const uint8_t size[13] = { 40, 84, 46, 54, 38, 70, 44, 40, 78, 38, 52, 40, 40 };
            const float r = size[std::clamp(boss_.bossId, 0, 12)] + 100.0f * (1.0f - e.glow);
            for (int k = 0; k < 2; ++k) GiantShow::hoop(pen, X(bx) + k, Y(by), r, 0.35f, now * 16.0f, now * 1.1f, c, 0);
            GiantShow::hoop(pen, X(bx), Y(by), r * 1.25f, 1.05f, -now * 13.0f, 0.6f - now * 0.8f, c, 0);
        }
    }
    for (const BX::Bit& b : e.bits) {
        const int k = std::clamp((int)((1.0f - b.t / b.life) * 4.0f), 0, 3);
        pen.colour(bxRamp(b.look)[k]); pen.line(X(b.x), Y(b.y), X(b.x) + (k > 1 ? 2.0f : 1.0f), Y(b.y)); pen.line(X(b.x), Y(b.y) + 1.0f, X(b.x) + (k > 1 ? 2.0f : 1.0f), Y(b.y) + 1.0f);
    }
    for (const BX::Haz& h : e.haz) {
        const uint8_t (*c)[3] = bxRamp(h.look);
        const float q = h.t + a, x = X(h.px + (h.x - h.px) * a), y = Y(h.py + (h.y - h.py) * a);
        const float warn = h.warn > 0 ? std::clamp(q / h.warn, 0.0f, 1.0f) : 1.0f;
        const bool hot = h.t >= h.warn;
        if (h.kind == BX::PILLAR) {
            const float in = q - h.warn, up = hot ? GiantShow::smooth(std::min(1.0f, in / 1.2f)) * std::clamp((h.live + 0.6f - in) / 1.6f, 0.0f, 1.0f) : 0.0f;
            const float H = h.h * 2.0f;
            if (!hot && (h.look == BX::SHADE || h.look == BX::BONE) && h.w < 10.0f) {      // one of a row: the floor stirs, higher and higher
                const float l = h.w + 4.0f;
                for (int w = 0; w < 3; ++w) { const float hh = (4.0f + 9.0f * warn) * (1.0f - 0.3f * w) * (0.7f + 0.3f * std::sin(now * 19.0f + h.seed)); tri(c[w], { x + 4.0f * std::sin(now * 9.0f + h.seed), y - hh }, { x - l, y }, { x + l, y }); }
                pen.colour(c[3]); pen.line(x - l * warn, y - 1.0f, x + l * warn, y - 1.0f);
                continue;
            }
            if (!hot) {                                        // the warning: a ring on the floor that shuts, dust that jumps, a thin line
                const float r = h.w + 20.0f * (1.0f - warn);
                if (h.look == BX::SHADE) {                     // a shadow without a body, two eyes in it
                    const float rr = (h.w + 9.0f) * std::min(1.0f, q / 5.0f);
                    for (int yy = -6; yy <= 6; yy += pen.tall ? 1 : 2) { const float half = rr * std::sqrt(1.0f - yy * yy / 42.0f) + 2.0f * std::sin(now * 13.0f + yy); pen.colour(c[yy < -4 ? 1 : 0]); pen.line(x - half, y - 3.0f + yy, x + half, y - 3.0f + yy); }
                    pen.colour(c[h.t > h.warn - 8 ? 3 : 2]); pen.thick(x - 8.0f, y - 5.0f, x - 4.0f, y - 3.0f, 1); pen.thick(x + 8.0f, y - 5.0f, x + 4.0f, y - 3.0f, 1);
                    if (h.t < h.warn - 8) continue;
                }
                ring(x, y - 3.0f, r, c, h.seed);
                pen.colour(c[2 + ((h.t + h.seed) & 1)]);
                for (int k = 0; k < 4; ++k) { const float u = std::fmod(now * 2.6f + bxHash(h.seed * 7 + k), 1.0f), dx = (bxHash(h.seed * 13 + k) - 0.5f) * 2.4f * h.w; pen.line(x + dx, y - 26.0f * u * warn, x + dx + 1.0f, y - 26.0f * u * warn - 2.0f); }
                if (h.look == BX::BOLT && marquisBoss() && h.warn - h.t <= 3) mqRow(h.x, h.y, 3 - (h.warn - h.t));      // it comes down as it did in 1993
                else if ((h.look == BX::BOLT || h.look == BX::SILK) && warn > 0.35f) { pen.colour(c[1 + ((h.t & 1) && warn > 0.7f ? 1 : 0)]); for (float yy = y - H; yy < y; yy += 14.0f) pen.line(x, yy + std::fmod(now * 60.0f, 14.0f), x, yy + std::fmod(now * 60.0f, 14.0f) + 5.0f); }
                continue;
            }
            if (h.look == BX::BOLT && marquisBoss()) {          // 1993 and now in one: his own lightning with branches, then the white pillar
                static const uint8_t kRow[5] = { 5, 6, 13, 15, 14 };
                mqRow(h.x, h.y, kRow[std::clamp(h.t - h.warn, 0, 4)]);
                if (h.t - h.warn < 2) for (int i = 1; i < 6; ++i) {
                    const float d = bxHash(h.seed + h.t + i) < 0.5f ? -1.0f : 1.0f, yy = y - H + H * i / 6.5f;
                    pen.colour(c[2]); pen.line(x, yy, x + d * 22.0f, yy + 20.0f); pen.colour(c[1]); pen.line(x + d * 22.0f, yy + 20.0f, x + d * 29.0f, yy + 44.0f);
                }
                foot(x, y, h.seed * 3 + h.t * 5, c);
            } else if (h.look == BX::BOLT) {
                P2 p[12]; const int n = 11;
                for (int i = 0; i <= n; ++i) p[i] = { x + (i == 0 || i == n ? 0.0f : (bxHash(h.seed * 31 + h.t * 17 + i) - 0.5f) * 30.0f), y - H + H * i / n };
                for (int w = 1; w < 4; ++w) { pen.colour(c[w]); for (int i = 1; i <= n; ++i) pen.thick(p[i - 1].x, p[i - 1].y, p[i].x, p[i].y, 7 - 2 * w); }
                pen.colour(c[2]);
                for (int i = 3; i < n; i += 3) { const float d = bxHash(h.seed + h.t + i) < 0.5f ? -1.0f : 1.0f; pen.line(p[i].x, p[i].y, p[i].x + d * 20.0f, p[i].y + 16.0f); pen.line(p[i].x + d * 20.0f, p[i].y + 16.0f, p[i].x + d * 27.0f, p[i].y + 34.0f); }
                for (int k = 0; k < 7; ++k) { const float an = 3.14159f * (k + 0.5f) / 7.0f, l = 16.0f + 16.0f * bxHash(h.seed * 3 + h.t * 5 + k); pen.colour(c[2 + (k & 1)]); pen.line(x, y, x + std::cos(an) * l, y - std::sin(an) * l * 0.8f); }
            } else if (h.look == BX::FIRE || h.look == BX::WATER) {
                const bool fire = h.look == BX::FIRE;
                for (int w = 0; w < 4; ++w) {                  // four coats, each narrower, higher colours inside
                    const float ww = h.w * 1.15f * (1.0f - (fire ? 0.24f : 0.30f) * w), hh = H * up * (1.0f - (fire ? 0.13f : 0.10f) * w);
                    if (hh < 4.0f) break;
                    pen.colour(c[w]);
                    const int step = pen.tall ? 2 : 4;
                    for (float yy = 0.0f; yy < hh; yy += step) {
                        const float v = yy / hh, wave = std::sin(yy * 0.055f - now * 17.0f + h.seed + w) * (fire ? 5.0f * v + 1.0f : 2.5f);
                        const float half = ww * (fire ? std::sqrt(1.0f - v) * (0.75f + 0.25f * std::sin(yy * 0.13f - now * 23.0f)) : (0.72f + 0.10f * std::sin(yy * 0.19f - now * 20.0f + w)) + (v > 0.88f ? (v - 0.88f) * 5.0f : 0.0f) + 0.3f * std::max(0.0f, 0.12f - v) * 8.0f);
                        if (half < 0.6f) continue;
                        if (!fire && w == 3 && ((int)(yy + now * 260.0f) / 14) % 3 == 0) continue;      // the light on the water is broken
                        for (int s = 0; s < step; ++s) pen.line(x + wave - half, y - yy - s, x + wave + half, y - yy - s);
                    }
                }
                for (int k = 0; k < 9; ++k) {                  // sparks or drops round its head and foot
                    const float u = std::fmod(now * 1.9f + bxHash(h.seed * 5 + k), 1.0f), dx = (bxHash(h.seed * 9 + k) - 0.5f) * h.w * 5.0f * u, yy = k < 5 ? y - H * up - (fire ? 34.0f * u : 26.0f * u - 60.0f * u * u) : y - 30.0f * u + 34.0f * u * u;
                    pen.colour(c[2 + (k & 1)]); pen.line(x + dx, yy, x + dx + 1.0f, yy + 2.0f);
                }
            } else if (h.look == BX::SILK) {
                const float yy = y - H + H * std::min(1.0f, in / 1.0f);
                for (int w = 0; w < 4; ++w) { pen.colour(c[w]); pen.thick(x + std::sin(now * 30.0f) * 1.5f, y - H, x, yy, std::max(0, 5 - 2 * w)); }
                pen.colour(c[2]); for (float s = y - H + 12.0f; s < yy; s += 22.0f) { pen.line(x - 9.0f, s - 6.0f, x, s); pen.line(x + 9.0f, s - 6.0f, x, s); }
                if (yy >= y - 1.0f) for (int k = 0; k < 6; ++k) { const float an = 3.14159f * (k + 0.5f) / 6.0f; pen.colour(c[3]); pen.line(x, y, x + std::cos(an) * 22.0f, y - std::sin(an) * 12.0f); }
            } else {                                           // spikes: bone, stone, thorn, ice, shadow; a light side, a dark side, an edge
                const int n = h.look == BX::BONE ? 1 : 3;
                for (int k = 0; k < n; ++k) {
                    const float o = n == 1 ? 0.0f : (k - 1) * h.w * 0.62f, hh = H * up * (k == 1 || n == 1 ? 1.0f : 0.62f + 0.16f * bxHash(h.seed * 3 + k)), w = h.w * (n == 1 ? 0.62f : 0.46f);
                    const float lean = h.look == BX::BONE ? 9.0f : (k - 1) * 5.0f + (bxHash(h.seed + k) - 0.5f) * 6.0f;
                    const P2 tip{ x + o + lean, y - hh }, l{ x + o - w, y }, r{ x + o + w, y }, m{ x + o + w * 0.15f, y };
                    tri(c[0], { tip.x, tip.y - 3.0f }, { l.x - 2.0f, l.y }, { r.x + 2.0f, r.y });
                    tri(c[1], tip, m, r); tri(c[2], tip, l, m);
                    pen.colour(c[3]); pen.line(tip.x, tip.y, tip.x + (l.x + w * 0.5f - tip.x) * 0.6f, tip.y + hh * 0.6f);
                    if (h.look == BX::THORN) for (int b = 1; b < 4; ++b) { const float v = b * 0.24f, bx = tip.x + (x + o - tip.x) * v, d = (b + k) & 1 ? 1.0f : -1.0f; tri(c[2], { bx, tip.y + hh * v }, { bx, tip.y + hh * v + 9.0f }, { bx + d * (w + 7.0f), tip.y + hh * v - 5.0f }); }
                    if (h.look == BX::BONE) { pen.colour(c[1]); for (int b = 1; b < 4; ++b) { const float v = 0.25f * b; pen.line(tip.x + (l.x - tip.x) * v, tip.y + hh * v, tip.x + (r.x - tip.x) * v, tip.y + hh * v + 3.0f); } }
                }
                pen.colour(c[2]); for (int k = 0; k < 6; ++k) { const float dx = (bxHash(h.seed * 11 + k) - 0.5f) * 3.2f * h.w, yy = y - 12.0f * std::sin(std::min(3.14f, in * 0.7f + k * 0.2f)); pen.line(x + dx, yy, x + dx + 2.0f, yy); }
            }
            continue;
        }
        if (h.kind == BX::BEAM) {
            const float x2 = X(h.x2), y2 = Y(h.y2);
            if (!hot) {                                        // a dotted line that fills up from its source, a ring where it will land
                const float len = std::max(1.0f, std::hypot(x2 - x, y2 - y)), ux = (x2 - x) / len, uy = (y2 - y) / len;
                pen.colour(c[warn > 0.7f && (h.t & 1) ? 3 : 2]);
                for (float s = std::fmod(now * 70.0f, 16.0f); s < len * std::min(1.0f, warn * 1.8f); s += 16.0f) pen.line(x + ux * s, y + uy * s, x + ux * (s + 6.0f), y + uy * (s + 6.0f));
                if (h.look != BX::BREATH) ring(x2, y2 - 3.0f, 8.0f + 18.0f * (1.0f - warn), c, h.seed);
                continue;
            }
            const float in = q - h.warn, k = std::min(1.0f, in / 0.6f) * std::clamp((h.live + 0.5f - in) / 1.5f, 0.0f, 1.0f);
            const int fat = h.look == BX::BREATH ? 10 : 6;
            for (int w = 0; w < 4; ++w) {
                pen.colour(c[w]);
                pen.thick(x, y, x2, y2, std::max(0, (int)((fat - w * fat * 0.3f) * k) + ((int)(now * 40.0f + w) & 1 && w < 2 ? 1 : 0)));
            }
            for (int s = 0; s < 8; ++s) { const float an = 3.14159f * (s + 0.5f) / 8.0f, l = (14.0f + 22.0f * bxHash(h.seed * 3 + h.t * 7 + s)) * k; pen.colour(c[2 + (s & 1)]); pen.line(x2, y2, x2 + std::cos(an) * l, y2 - std::sin(an) * l * 0.8f); }
            GiantShow::figure(pen, x, y, (h.look == BX::BREATH ? 14.0f : 9.0f) * k + 3.0f, now * 9.0f, c);
            continue;
        }
        // ---- shots
        const bool wait = h.t < h.warn;
        const float dx = wait ? 0.0f : h.vx, dy = wait ? 0.0f : h.look == BX::EMBER ? (h.y - h.py) * 2.0f : h.vy * 2.0f, sp = std::max(0.01f, std::hypot(dx, dy)), ux = dx / sp, uy = dy / sp;
        if (h.floor && (h.look == BX::ROCK || h.look == BX::GLOB)) {     // where it will come down
            const float r = 15.0f - (h.look == BX::ROCK ? 5.0f * warn : 0.0f);
            const float fx = h.look == BX::GLOB ? x : x; (void)fx;
            if (h.look == BX::ROCK) ring(x, Y(h.y2) - 3.0f, r, kWireHot, h.seed);
        }
        if (wait && h.look == BX::ROCK) { pen.colour(c[2]); for (int k = 0; k < 4; ++k) { const float u = std::fmod(now * 1.8f + k * 0.27f, 1.0f); pen.line(x - 8.0f + k * 5.0f, Y(h.y) + 14.0f + 60.0f * u * u, x - 7.0f + k * 5.0f, Y(h.y) + 16.0f + 60.0f * u * u); } continue; }
        const float grow = wait ? std::min(1.0f, q / 5.0f) : 1.0f;
        if (!wait && h.look != BX::BUBBLE && h.look != BX::POLLEN && h.look != BX::BAT) {      // a wake of three colours
            for (int w = 0; w < 3; ++w) { pen.colour(c[w]); pen.thick(x - ux * (h.look == BX::EMBER || h.look == BX::STAR ? 40.0f : 24.0f) * (1.0f - 0.25f * w), y - uy * 26.0f * (1.0f - 0.25f * w), x, y, 2 - w); }
        }
        switch (h.look) {
        case BX::KNIFE: case BX::FEATHER: case BX::ICE: {
            float an = h.look == BX::KNIFE ? std::atan2(h.vy * 2.0f, h.vx) : 1.5708f;
            if (h.look == BX::KNIFE && wait) an += 6.2832f * (1.0f - GiantShow::smooth(q / std::min(12.0f, (float)h.warn)));      // it turns until it has found its aim
            const float shake = wait && h.warn - h.t < 5 ? ((h.t & 1) ? 1.0f : -1.0f) : 0.0f, C = std::cos(an), S = std::sin(an), l = (h.look == BX::KNIFE ? 17.0f : 21.0f) * grow, w = (h.look == BX::KNIFE ? 4.0f : 6.0f) * grow;
            const float qx = x + shake, qy = y;
            const P2 tip{ qx + C * l, qy + S * l }, tail{ qx - C * l * 0.55f, qy - S * l * 0.55f }, l1{ qx - C * l * 0.3f - S * w, qy - S * l * 0.3f + C * w }, r1{ qx - C * l * 0.3f + S * w, qy - S * l * 0.3f - C * w };
            tri(c[0], { qx + C * (l + 3.0f), qy + S * (l + 3.0f) }, { l1.x - S * 2.0f, l1.y + C * 2.0f }, { r1.x + S * 2.0f, r1.y - C * 2.0f });
            tri(c[1], tip, tail, r1); tri(c[2], tip, tail, l1); pen.colour(c[3]); pen.line(tip.x, tip.y, tail.x, tail.y);
            if (h.look == BX::KNIFE) { pen.colour(kWireHot[2]); pen.thick(tail.x, tail.y, tail.x - C * 8.0f, tail.y - S * 8.0f, 1); pen.colour(kWireHot[3]); pen.line(l1.x, l1.y, r1.x, r1.y); }
            if (h.look == BX::FEATHER) { pen.colour(c[0]); for (int k = 1; k < 4; ++k) { const float yy = y - 6.0f + k * 5.0f; pen.line(x - 4.0f, yy - 3.0f, x, yy); pen.line(x + 4.0f, yy - 3.0f, x, yy); } }
            break; }
        case BX::BAT: {
            const float f = std::sin(now * 21.0f + h.seed * 1.7f), w = 25.0f * grow, bobY = wait ? std::sin(now * 5.0f + h.seed) * 6.0f : 0.0f, yy = y + bobY;
            for (int s = -1; s <= 1; s += 2) {
                const P2 sh{ x + s * 3.0f, yy - 2.0f }, el{ x + s * w * 0.55f, yy - 9.0f - 9.0f * f }, ti{ x + s * w, yy + 2.0f + 13.0f * f }, in2{ x + s * w * 0.5f, yy + 5.0f + 3.0f * f }, bd{ x + s * 2.0f, yy + 7.0f };
                tri(c[1], sh, el, ti); tri(c[1], sh, ti, in2); tri(c[0], sh, in2, bd); pen.colour(c[3]); pen.thick(sh.x, sh.y, el.x, el.y, 0); pen.thick(el.x, el.y, ti.x, ti.y, 0); pen.colour(c[2]); pen.line(el.x, el.y, in2.x, in2.y);
            }
            tri(c[0], { x - 5.0f, yy - 5.0f }, { x + 5.0f, yy - 5.0f }, { x, yy + 11.0f }); tri(c[0], { x - 5.0f, yy - 11.0f }, { x - 5.0f, yy - 4.0f }, { x, yy - 5.0f }); tri(c[0], { x + 5.0f, yy - 11.0f }, { x + 5.0f, yy - 4.0f }, { x, yy - 5.0f });
            pen.colour(c[3]); pen.line(x - 3.0f, yy - 3.0f, x - 2.0f, yy - 3.0f); pen.line(x + 2.0f, yy - 3.0f, x + 3.0f, yy - 3.0f);
            break; }
        case BX::ROCK: {
            P2 p[7]; for (int k = 0; k < 7; ++k) { const float an = k * 0.8976f + now * 3.0f * (h.seed & 1 ? 1.0f : -1.0f), r = 11.0f + 5.0f * bxHash(h.seed * 7 + k); p[k] = { x + std::cos(an) * r, y + std::sin(an) * r }; }
            for (int k = 0; k < 7; ++k) { const P2& u = p[k]; const P2& v = p[(k + 1) % 7]; const float light = -(u.x + v.x - 2.0f * x) * 0.5f - (u.y + v.y - 2.0f * y); tri(c[light > 9.0f ? 2 : light > -8.0f ? 1 : 0], { x, y }, u, v); }
            pen.colour(c[3]); for (int k = 0; k < 7; ++k) if (p[k].y + p[(k + 1) % 7].y < 2.0f * y - 8.0f) pen.line(p[k].x, p[k].y, p[(k + 1) % 7].x, p[(k + 1) % 7].y);
            break; }
        case BX::RIB: {
            const float an = now * 11.0f * (h.seed & 1 ? 1.0f : -1.0f), C = std::cos(an) * 12.0f, S = std::sin(an) * 12.0f;
            pen.colour(c[0]); pen.thick(x - C, y - S, x + C, y + S, 3); pen.colour(c[2]); pen.thick(x - C, y - S, x + C, y + S, 2); pen.colour(c[3]); pen.line(x - C, y - S - 1.0f, x + C, y + S - 1.0f);
            for (int s = -1; s <= 1; s += 2) for (int m = -1; m <= 1; m += 2) { const float kx = x + s * C - m * S * 0.3f, ky = y + s * S + m * C * 0.3f; pen.colour(c[2]); pen.thick(kx - 2.0f, ky, kx + 2.0f, ky, 2); pen.colour(c[3]); pen.line(kx - 1.0f, ky - 1.0f, kx + 1.0f, ky - 1.0f); }
            break; }
        case BX::GLOB: case BX::BUBBLE: case BX::POLLEN: {
            const float r = (h.look == BX::POLLEN ? 6.0f : 9.0f) * grow * (1.0f + 0.08f * std::sin(now * 12.0f + h.seed));
            for (int yy = (int)-r; yy <= (int)r; yy += pen.tall ? 1 : 2) {
                const float half = std::sqrt(std::max(0.0f, r * r - yy * yy));
                if (h.look == BX::BUBBLE) { pen.colour(c[yy < -r * 0.3f ? 3 : 2]); pen.line(x - half, y + yy, x - half + 1.0f, y + yy); pen.colour(c[yy > r * 0.3f ? 1 : 2]); pen.line(x + half - 1.0f, y + yy, x + half, y + yy); continue; }
                pen.colour(c[1]); pen.line(x - half, y + yy, x + half, y + yy);
                if (yy < r * 0.45f) { pen.colour(c[2]); pen.line(x - half, y + yy, x + half * 0.35f, y + yy); }
            }
            if (h.look == BX::BUBBLE) { pen.colour(c[2]); for (int s = -1; s <= 1; s += 2) pen.line(x - 3.0f, y + s * r, x + 3.0f, y + s * r); }
            pen.colour(c[3]); pen.line(x - r * 0.45f, y - r * 0.45f, x - r * 0.1f, y - r * 0.45f); pen.line(x - r * 0.45f, y - r * 0.45f, x - r * 0.45f, y - r * 0.1f);
            if (h.look == BX::POLLEN) for (int k = 0; k < 6; ++k) { const float an = k * 1.0472f + now * 2.0f + h.seed; pen.line(x + std::cos(an) * r, y + std::sin(an) * r, x + std::cos(an) * (r + 5.0f), y + std::sin(an) * (r + 5.0f)); }
            if (h.look == BX::GLOB) { pen.colour(c[2]); pen.line(x - ux * 9.0f, y - uy * 9.0f, x - ux * 30.0f + 4.0f, y - uy * 30.0f); }
            break; }
        case BX::EMBER: {
            const float l = 19.0f + 4.0f * std::sin(now * 40.0f + h.seed);
            for (int w = 0; w < 4; ++w) tri(c[w], { x + ux * (9.0f - w * 2.0f), y }, { x - ux * l * (1.4f - 0.3f * w), y - 1.0f }, { x, y - 9.0f + w * 2.3f }), tri(c[w], { x + ux * (9.0f - w * 2.0f), y }, { x - ux * l * (1.4f - 0.3f * w), y + 1.0f }, { x, y + 9.0f - w * 2.3f });
            break; }
        default:
            if (h.look == BX::SOUL && wait) {                  // the souls are his: they circle him first, then fly to their places
                const float u = GiantShow::smooth(std::clamp((q - 7.0f) / (h.warn - 7.0f), 0.0f, 1.0f)), an = now * 5.0f + h.seed * 1.257f, bx = X(boss_.x), by = Y(boss_.y - 30.0f);
                const float ox = bx + std::cos(an) * 52.0f, oy = by + std::sin(an) * 26.0f + (h.seed % 5 - 2) * 14.0f, xx = ox + (x - ox) * u, yy = oy + (y - oy) * u;
                if (u > 0.05f) { pen.colour(c[0]); pen.thick(xx, yy, xx - (x - ox) * 0.07f, yy - (y - oy) * 0.07f, 1); pen.colour(c[1]); pen.line(x - 5.0f, y, x + 5.0f, y); pen.line(x, y - 5.0f, x, y + 5.0f); }
                GiantShow::figure(pen, xx, yy, 11.0f * grow, now * 7.0f + h.seed, h.warn - h.t < 4 ? kWireHot : c);
                GiantShow::hoop(pen, xx, yy, 14.0f * grow, 0.6f, now * 24.0f, now * 3.0f + h.seed, c, 0);
                break;
            }
            GiantShow::figure(pen, x, y, 11.0f * grow, now * 7.0f + h.seed, c);
            if (h.look == BX::SOUL) { GiantShow::hoop(pen, x, y, 14.0f * grow, 0.6f, now * 24.0f, now * 3.0f + h.seed, c, 0); if (wait && h.warn - h.t < 7) GiantShow::figure(pen, x, y, 18.0f, -now * 9.0f, kWireHot); }
            break;
        }
    }
}
