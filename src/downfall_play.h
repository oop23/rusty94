// Between the two forms of the Marquis (T300, West with the console effects): he goes down like a man, something lifts him, and the
// hall round them is torn to pieces by a whirlwind. What is left of its walls stands on the heights, and there it ends.
// 1993 fades to white instead, both ways: the PC-98 difficulty, the PC-98 physics, the Eastern edition and the game without effects.
// (part of game.cpp)
namespace {
constexpr float kFallKneel = 0.55f, kFallDrop = 1.2f, kFallDown = 1.55f, kFallLift = 3.0f, kFallBlow = 5.7f;       // the man
constexpr float kStormBlow = 4.4f, kStormEnd = 5.4f;                                                              // the hall
constexpr float kCelHalf[5] = { 22.0f, 30.75f, 27.25f, 20.25f, 12.0f };   // tools/build_marquis_fall.py: half the height of a cel, in lines of 200
float bit01(int n, int k) { uint32_t h = (uint32_t)n * 374761393u + (uint32_t)k * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return (float)((h ^ (h >> 16)) & 1023) / 1023.0f; }
}

bool Game::heightsStay() const { return useConsoleFx() && difficulty_ != 2 && !origPhysics_ && !bossTest_; }

void Game::dropHall() {
    if (hallTex_) { SDL_DestroyTexture(hallTex_); hallTex_ = nullptr; }
    hallT_ = -1.0f; hallShot_ = 0;
}

void Game::updateDownfall(float dt) {
    Boss1& b = boss_;
    const bool snd = newSfx();
    const float was = fallT_, scrX = bossLockMinX_, floorY = b.y;
    auto quiet = [&](SfxId id, float vol, float pitch = 1.0f) { if (snd) audio_.playQuiet(id, vol, pitch); };
    if (fallT_ < 0.0f) {
        fallT_ = 0.0f; fallX_ = b.x;
        b.defeated = true; b.deathTimer = 1000.0f; b.tiltDeg = 0.0f; b.scale = 1.0f; b.flashTimer = 0.0f;
        b.b3Objs.clear(); b.ex.haz.clear(); b.ex.bits.clear(); b.ex.act = 0;
        player_.score += 5000;
        spawnHitSparks(b.x, b.y - 40.0f, 10);
        audio_.playSfx(snd ? SfxId::BREAK_GHOST : SfxId::SSG_16);
        show_ = GiantShow{};
        return;
    }
    fallT_ += dt; show_.update(dt);
    auto at = [&](float x) { return was < x && fallT_ >= x; };
    auto dust = [&](int n, float wide) { for (int k = 0; k < n; ++k) { Particle p; p.kind = 1; p.x = b.x + GiantShow::rnd(-wide, wide); p.y = floorY - 2.0f; p.vx = GiantShow::rnd(-70, 70); p.vy = GiantShow::rnd(-60, -10); p.life = GiantShow::rnd(0.3f, 0.7f); particles_.push_back(p); } };
    if (at(kFallKneel)) { if (snd) quiet(SfxId::BODY_FALL, 0.5f, 1.2f); else audio_.playSfx(SfxId::SSG_12); dust(8, 26.0f); }
    if (at(kFallDown)) { if (snd) quiet(SfxId::BODY_FALL, 0.95f, 0.9f); else audio_.playSfx(SfxId::SSG_12); dust(18, 60.0f); crateShake_ = 5; }
    if (at(2.4f)) { quiet(SfxId::GIANT_WARP, 0.45f, 0.6f); crateShake_ = 3; }
    if (at(kFallLift)) { audio_.fadeOutMusic(kFallBlow - kFallLift - 0.2f); musicHush_ = true; quiet(SfxId::GIANT_INHALE, 0.8f, 0.8f); }     // the song of the hall goes with him
    for (int k = 0; k < 4; ++k) if (at(3.6f + 0.5f * k)) {                                                             // the walls give way
        if (snd) quiet(SfxId::GIANT_BOOM, 0.5f + 0.13f * k, 0.8f + 0.06f * k); else audio_.playSfx(SfxId::SSG_12);
        show_.punch(0.3f + 0.25f * k, (k & 1 ? 9.0f : -9.0f) * (1.0f + 0.5f * k)); crateShake_ = 4 + 2 * k;
        for (int q = 0; q < 6; ++q) { Particle d; d.x = scrX + GiantShow::rnd(20, 620); d.y = floorY - 172.0f; d.vx = GiantShow::rnd(-20, 20); d.vy = GiantShow::rnd(30, 140); d.life = 1.2f; d.kind = 5; d.angle = GiantShow::rnd(0, 360); d.vAngle = GiantShow::rnd(-300, 300); particles_.push_back(d); }
    }
    if (fallT_ > kFallLift) crateShake_ = std::max(crateShake_, fallT_ > 4.6f ? 2 : 1);
    b.x = b.b3PX = fallX_ + (scrX + 320.0f - fallX_) * GiantShow::smooth((fallT_ - kFallLift - 0.2f) / 2.1f);
    if (hallShot_ == 0 && fallT_ >= kFallBlow) { hallShot_ = 1; hallWait_ = 0; }                     // the picture is taken by renderHall, with two screens by renderSmall
}

// Everything goes up at once: the map changes under the picture of the hall.
void Game::enterHeights() {
    const float px = player_.x, vx = player_.vx; const bool fr = player_.facingRight; const int hp = player_.hp;
    SDL_Texture* keep = hallTex_; hallTex_ = nullptr;
    bossCheckpointReached_ = false; lastCpX_ = lastCpY_ = 0.0f;
    carryItems_ = true; carryStageFrom_ = currentStage_;
    loadStage(20, false);
    player_.hp = std::max(6, hp);
    player_.x = player_.oTickX0 = std::clamp(px, 24.0f, 616.0f); player_.vx = vx; player_.facingRight = fr;
    player_.y = player_.oTickY0 = findFloorY(player_.x, 96.0f); player_.vy = 0.0f;
    saveGameToSlot(0);
    stageBannerTimer_ = 0.0f;
    hallTex_ = keep; hallT_ = 0.0f; hallShot_ = 0;
    ecl_.aloft = true;
    show_.punch(2.6f, 46.0f); crateShake_ = 10;
    if (newSfx()) { audio_.playSfx(SfxId::GIANT_GLASS, 0.75f); audio_.playQuiet(SfxId::GIANT_BOOM, 1.0f, 0.7f); audio_.playQuiet(SfxId::BREAK_STONE, 0.55f, 0.7f); }
    else { audio_.playSfx(SfxId::LIGHTNING); audio_.playSfx(SfxId::BOSS_BLAST); }
}

void Game::updateHall(float dt) {
    if (hallShot_ == 1 && ++hallWait_ > 20) hallShot_ = 2;       // no picture is being painted
    if (hallShot_ == 2 && currentStage_ == 19) { enterHeights(); return; }
    if (hallT_ < 0.0f) return;
    const float was = hallT_; hallT_ += dt;
    auto at = [&](float x) { return was < x && hallT_ >= x; };
    if (hallT_ < kStormBlow) crateShake_ = std::max(crateShake_, hallT_ < 1.2f ? 3 : 2);
    if (newSfx()) {
        if (at(0.7f)) audio_.playQuiet(SfxId::GIANT_INHALE, 0.55f, 0.7f);
        if (at(1.5f)) audio_.playQuiet(SfxId::BREAK_STONE, 0.45f, 0.8f);
        if (at(2.3f)) audio_.playQuiet(SfxId::GIANT_INHALE, 0.6f, 0.9f);
        if (at(3.1f)) audio_.playQuiet(SfxId::BREAK_STONE, 0.4f, 0.65f);
        if (at(kStormBlow)) audio_.playQuiet(SfxId::GIANT_BOOM, 0.9f, 1.1f);
    }
    if (at(kStormBlow)) { show_.punch(2.2f, -40.0f); crateShake_ = 9; }
    if (hallT_ >= kStormEnd) dropHall();
}

// how far the picture is turned and drawn near by the wind (the whole screen, one rotation: a background of the SNES in Mode 7)
void Game::hallCamera(float& zoom, float& roll) const {
    float s = 0.0f, t = 0.0f;
    if (hallT_ >= 0.0f) { t = hallT_; s = GiantShow::smooth(t / 0.8f) * (1.0f - GiantShow::smooth((t - kStormBlow + 0.5f) / 1.2f)); }
    if (s <= 0.0f) return;
    roll += 7.0f * s * std::sin(t * 2.2f); zoom += 0.09f * s * (1.0f - std::cos(t * 2.9f));
}

// part 0: right over the map, behind everyone (cracks, the picture is taken here, ruins, what flies behind him); 1: what flies before them
void Game::renderHall(int part) {
    const bool west19 = currentStage_ == 19 && fallT_ >= 0.0f;
    const float ox = bossLockMinX_ - viewX_, floorY = (float)(HUD_H + 176 - viewY_);
    if (west19 && part == 0 && fallT_ > 3.4f) {                  // cracks run over the wall, out from the middle
        const GiantShow::Pen pen(r_, uhr::on);
        static const uint8_t dark[3] = { 8, 8, 16 }, hot[2][3] = { { 148, 24, 33 }, { 255, 165, 66 } };
        for (int k = 0; k < 11; ++k) {
            const float from = 3.5f + 0.16f * k, u = fallT_ - from; if (u <= 0.0f) continue;
            float x = ox + 320.0f + (bit01(k, 1) - 0.5f) * 120.0f, y = floorY * 2.0f - 60.0f - 150.0f * bit01(k, 2), an = k * 0.571f + bit01(k, 3) * 0.5f;
            const int n = std::min(16, 1 + (int)(u * 14.0f));
            for (int i = 0; i < n; ++i) {
                const float a = an + (bit01(k * 31 + i, 4) - 0.5f) * 1.9f, l = 14.0f + 20.0f * bit01(k * 31 + i, 5), nx = x + std::cos(a) * l, ny = std::min(floorY * 2.0f - 2.0f, y + std::sin(a) * l);
                pen.colour(dark); pen.thick(x, y, nx, ny, 1);
                if (fallT_ > 4.4f) { pen.colour(hot[fallT_ > 5.0f && i < n - 3]); pen.line(x, y, nx, ny); }
                x = nx; y = ny;
            }
        }
    }
    const int ky = uhr::on ? 2 : 1;
    const float vw = (float)curViewW();
    if (hallGrab_) return;
    if (part == 0 && currentStage_ == 19 && hallShot_ == 1 && !twoScreens()) {
        if (SDL_Texture* frame = SDL_GetRenderTarget(r_)) {
            const SDL_Rect shot{ 0, HUD_H * ky, (int)vw, VIEW_H * ky };
            hallTex_ = SDL_CreateTexture(r_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, shot.w, shot.h);
            if (hallTex_) {
                SDL_Rect clip; const bool had = SDL_RenderIsClipEnabled(r_) == SDL_TRUE; if (had) SDL_RenderGetClipRect(r_, &clip);
                float sx = 1.0f, sy = 1.0f; SDL_RenderGetScale(r_, &sx, &sy);
                SDL_BlendMode bm = SDL_BLENDMODE_NONE; SDL_GetTextureBlendMode(frame, &bm);
                SDL_SetTextureScaleMode(hallTex_, SDL_ScaleModeNearest);
                SDL_SetRenderTarget(r_, hallTex_); SDL_RenderSetScale(r_, 1.0f, 1.0f); SDL_RenderSetClipRect(r_, nullptr);
                SDL_SetTextureBlendMode(frame, SDL_BLENDMODE_NONE); SDL_RenderCopy(r_, frame, &shot, nullptr); SDL_SetTextureBlendMode(frame, bm);
                SDL_SetRenderTarget(r_, frame); SDL_RenderSetScale(r_, sx, sy); SDL_RenderSetClipRect(r_, had ? &clip : nullptr);
                SDL_SetTextureBlendMode(hallTex_, SDL_BLENDMODE_BLEND);
                hallW_ = shot.w; hallH_ = VIEW_H * 2; hallOX_ = hallOY_ = 0; hallPX_ = 1.0f; hallPY_ = ky * 0.5f;
            }
        }
        hallShot_ = 2;
    }
    if (currentStage_ != 20 || !heightsStay()) return;
    if (part == 0 && assets_.hallRuin) {                          // the foot of the walls; it takes the colours of the night over him
        const int s = eclipseOn() ? ecl_.step(4) : ecl_.calm >= 0.0f ? ecl_.step(4) : Eclipse::kSteps;
        SDL_SetTextureColorMod(assets_.hallRuin, (uint8_t)((165 + 5 * s) & 0xF8), (uint8_t)((180 - 6 * s) & 0xF8), (uint8_t)((230 - 9 * s) & 0xF8));
        const SDL_Rect to{ (int)(ox + 320.0f) - 427, (int)floorY - 48, 854, 48 };
        SDL_RenderCopy(r_, assets_.hallRuin, nullptr, &to);
    }
    if (hallT_ < 0.0f) return;
    const float cx = ox + 320.0f, base = floorY * 2.0f, t = hallT_;
    {   // the wind: hoops one over another, wider and wider
        const GiantShow::Pen pen(r_, uhr::on);
        static const uint8_t pale[4][3] = { { 33, 33, 66 }, { 74, 82, 123 }, { 140, 156, 198 }, { 222, 231, 255 } };
        const float s = GiantShow::smooth((t - 0.5f) / 0.8f) * (1.0f - GiantShow::smooth((t - kStormBlow) / 0.4f));
        for (int k = 0; k < 7 && s > 0.05f; ++k)
            GiantShow::hoop(pen, cx + 14.0f * std::sin(t * 3.0f + k * 0.8f), base - 14.0f - 52.0f * k, (46.0f + 15.0f * k + 4.0f * k * k) * s, 0.16f, t * (34.0f - 2.0f * k) + k * 5.0f, 0.10f * std::sin(t * 2.0f + k), pale, part ? 1 : -1);
    }
    if (!hallTex_) return;
    const float top = HUD_H * 2.0f;                               // square dots
    constexpr int CH = 32;
    struct Bit { float x, y, z, size, turn, flip, w, h; SDL_Rect src; };
    static std::vector<Bit> bits; bits.clear();
    const int gw = (hallW_ + CH - 1) / CH, gh = (hallH_ + CH - 1) / CH;
    for (int j = 0; j < gh; ++j) for (int i = 0; i < gw; ++i) {
        const int n = j * gw + i;
        const float hx = i * CH + CH * 0.5f, hy = top + j * CH + CH * 0.5f, dist = std::hypot(hx - cx, hy - (base - 90.0f));
        const float go = 0.12f + dist / 560.0f + 0.35f * bit01(n, 0), u = t - go;
        const int cut = u < 0.55f + 0.5f * bit01(n, 1) || (platform::traits().coarseEffects && bit01(n, 9) < 0.6f) ? 1 : 2;                                      // a slab breaks into four
        for (int q = 0; q < cut * cut; ++q) {
            const int m = n * 4 + q, sz = CH / cut, qx = (q % cut) * sz, qy = (q / cut) * sz;
            if (i * CH + qx >= hallW_ || j * CH + qy >= hallH_) continue;
            Bit b; b.src = SDL_Rect{ hallOX_ + (int)((i * CH + qx) * hallPX_), hallOY_ + (int)((j * CH + qy) * hallPY_), std::max(1, (int)(sz * hallPX_)), std::max(1, (int)(sz * hallPY_)) };
            b.w = b.h = (float)sz;
            const float mx = i * CH + qx + sz * 0.5f, my = top + j * CH + qy + sz * 0.5f;
            if (u <= 0.0f) {                                                                          // still in the wall: it rattles
                if (part) continue;
                const float r = std::max(0.0f, 1.0f + u * 3.0f) * 3.0f;
                b.x = mx + r * std::sin(t * 61.0f + m); b.y = my + r * std::cos(t * 53.0f + m * 1.7f); b.z = -1.0f; b.size = 1.0f; b.turn = 0.0f; b.flip = 1.0f;
                bits.push_back(b); continue;
            }
            // round the axis, the higher the wider; it climbs and starts again from below while the wind blows
            const float span = 400.0f, climb = 70.0f + 90.0f * bit01(m, 2), h = std::fmod(std::max(0.0f, base - my) + climb * u, span);
            const float out = std::max(0.0f, t - kStormBlow), R = 44.0f + 250.0f * std::pow(h / span, 1.25f) + 60.0f * bit01(m, 3) + out * out * 1500.0f + out * 260.0f;
            const float a0 = std::atan2(-(120.0f + 80.0f * bit01(m, 4)), mx - cx), a = a0 + u * (3.0f + 260.0f / (R * 0.6f + 60.0f)) * std::min(1.0f, 0.35f + u);
            const float s = GiantShow::smooth(u / 0.75f), X = std::cos(a) * R, Z = std::sin(a) * R, p = 560.0f / (560.0f - std::clamp(Z, -420.0f, 330.0f));
            const float wx = cx + X * p + 14.0f * std::sin(t * 3.0f + h * 0.016f), wy = base - 20.0f - h + Z * 0.16f - out * 60.0f;
            b.x = mx + (wx - mx) * s; b.y = my + (wy - my) * s; b.z = Z * s - 1.0f;
            if ((b.z > 0.0f) != (part == 1)) continue;
            const float gone = std::clamp(out / (kStormEnd - kStormBlow), 0.0f, 1.0f);
            b.size = (1.0f + (p - 1.0f) * s) * (1.0f - gone);
            if (gone > 0.0f) { const int px = std::max(1, sz >> (1 + (int)(gone * 2.9f))); b.w = b.h = (float)px; b.src.w = std::max(1, (int)(px * hallPX_)); b.src.h = std::max(1, (int)(px * hallPY_)); }     // squares, then dots
            b.flip = std::cos(u * (4.0f + 5.0f * bit01(m, 5)) * s); b.turn = 57.3f * u * (bit01(m, 6) - 0.5f) * 7.0f * s;
            bits.push_back(b);
        }
    }
    std::sort(bits.begin(), bits.end(), [](const Bit& l, const Bit& r) { return l.z < r.z; });
    for (const Bit& b : bits) {
        const float w = b.w * b.size * std::max(0.12f, std::fabs(b.flip)), h = b.h * b.size;
        if (w < 0.6f || h < 0.6f) continue;
        const int lit = b.z == -1.0f && b.size == 1.0f ? 255 : std::clamp((int)(200.0f + b.z * 0.35f) / 32 * 32 + (b.flip < 0.0f ? -48 : 24), 72, 255);       // five steps of light: the far side is dark, and so is the back of a stone
        SDL_SetTextureColorMod(hallTex_, (uint8_t)lit, (uint8_t)lit, (uint8_t)lit);
        const SDL_FRect to{ b.x - w * 0.5f, (b.y - h * 0.5f) * 0.5f, w, h * 0.5f };         // the world counts 200 lines; uhr::turned keeps a turned stone square
        SDL_RenderCopyExF(r_, hallTex_, &b.src, &to, b.turn, nullptr, SDL_FLIP_NONE);
    }
    SDL_SetTextureColorMod(hallTex_, 255, 255, 255);
}

// The palette turned over for a moment: every colour becomes its opposite. Three single beats, far apart (nothing here may flicker fast).
void Game::renderHallFlash(int vw) {
    const float t = hallT_;
    const bool now = (t >= 0.0f && t < 0.07f) || (t >= kStormBlow && t < kStormBlow + 0.07f) || (currentStage_ == 19 && fallT_ >= kFallLift && fallT_ < kFallLift + 0.05f);
    if (!now) return;
    static const SDL_BlendMode kTurn = SDL_ComposeCustomBlendMode(SDL_BLENDFACTOR_ONE_MINUS_DST_COLOR, SDL_BLENDFACTOR_ZERO, SDL_BLENDOPERATION_ADD, SDL_BLENDFACTOR_ZERO, SDL_BLENDFACTOR_ONE, SDL_BLENDOPERATION_ADD);
    const SDL_Rect all{ 0, HUD_H, vw, VIEW_H };
    if (SDL_SetRenderDrawBlendMode(r_, kTurn) == 0) { SDL_SetRenderDrawColor(r_, 255, 255, 255, 255); SDL_RenderFillRect(r_, &all); }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
}

void Game::renderDownfall() {
    const float t = fallT_, x = boss_.x - viewX_, floorY = (float)HUD_H + boss_.y + 1.0f - viewY_, up = GiantShow::smooth((t - kFallLift) / 2.3f);
    const float lift = 30.0f * up + 2.5f * std::sin(t * 2.1f) * up;
    auto cel = [&](int c, float foot) {
        if (!assets_.marquisFall) return;
        const SDL_Rect from{ c * 160, 0, 160, 80 }; const SDL_FRect to{ std::round(x) - 80.0f, std::round(foot - kCelHalf[c]) - 40.0f, 160.0f, 80.0f };
        SDL_RenderCopyF(r_, assets_.marquisFall, &from, &to);
    };
    auto hoops = [&](int part) {
        if (t < 2.4f) return;
        const GiantShow::Pen pen(r_, uhr::on);
        for (int k = 0; k < 3; ++k) {
            const float u = std::fmod(t * (0.5f + 0.25f * up) + k / 3.0f, 1.0f), r = 24.0f + 220.0f * (1.0f - u) * (1.0f - u);
            if (r < 220.0f * std::min(1.0f, (t - 2.4f) * 1.1f)) GiantShow::hoop(pen, x, (floorY - lift - 14.0f - 18.0f * up) * 2.0f, r, 0.24f + 0.10f * k, t * (k & 1 ? -20.0f : 16.0f), 0.3f * (k - 1), t > 4.6f ? kWireHot : kWireCold, part);
        }
    };
    if (up > 0.02f) {
        SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(r_, 0, 0, 0, 90);
        for (int q = -2; q <= 2; ++q) { const int hw = (int)(30.0f * std::sqrt(1.0f - q * q / 9.0f)); const SDL_Rect s{ (int)x - hw, (int)floorY + q, 2 * hw, 1 }; SDL_RenderFillRect(r_, &s); }
    }
    hoops(-1);
    const float shake = t > kFallLift ? 1.5f * std::sin((float)((int)(t * 60.0f) % 997) * 78.233f) * up : 0.0f;
    if (t < kFallKneel) bossSpr(assets_.boss1R, 0, boss_.x + ((int)(t * 28.0f) & 1 ? 2.0f : -2.0f), boss_.y, 255, 255, 255, 255, false, 0.0f);
    else if (t < kFallDrop) cel(0, floorY);
    else if (t < kFallDown) cel(1 + std::min(2, (int)((t - kFallDrop) / (kFallDown - kFallDrop) * 3.0f)), floorY);
    else if (t < 4.0f) cel(4, floorY - lift);
    else if (t < 4.3f) cel(3, floorY - lift);
    else if (t < 4.6f) cel(2, floorY - lift);
    else if (t < 4.9f) cel(1, floorY - lift);
    else {
        static const int kArm[6] = { 4, 5, 7, 8, 9, 10 }; const int k = (int)((t - 4.9f) * 9.0f), f = k < 6 ? kArm[k] : (k & 2) ? 10 : 11;
        const SpriteBank& bk = assets_.boss1R;
        if (f < (int)bk.frames.size()) { const SpriteRect& sr = bk.frames[f]; bk.draw(r_, westernMode_, f, (int)std::lround(x + shake) - sr.ax, (int)std::lround(floorY - lift) - sr.h, false, 255, 255, 255, 255); }
    }
    hoops(1);
}
