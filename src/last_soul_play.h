// The last thing the Marquis does (T310): see last_soul.h. Runs between the end of the last fight and the orb, only where the finale
// stays on the heights (Game::heightsStay). (part of game.cpp)

void Game::startLastSoul() {
    soul_ = LastSoul{};
    LastSoul& s = soul_;
    const float scrX = bossLockMinX_, mid = scrX + 320.0f;
    s.side = player_.x < mid ? 1.0f : -1.0f;
    s.x0 = std::clamp(player_.x + s.side * 215.0f, scrX + 90.0f, scrX + 550.0f);
    s.floorY = ((bossTrigger_.active ? bossTrigger_.lockY : 0.0f) + 176.0f) * 2.0f;
    s.t = 0.0f;
    player_.vx = 0.0f;
}

void Game::updateLastSoul(float dt) {
    LastSoul& s = soul_;
    const bool snd = newSfx();
    auto quiet = [&](SfxId id, float vol, float pitch = 1.0f) { if (snd) audio_.playQuiet(id, vol, pitch); };
    show_.update(dt);
    if (s.hold > 0.0f) {                                                 // the lash has met him: both stand still
        s.hold -= dt; player_.whipTimer = std::max(player_.whipTimer, player_.whipDuration * 0.42f);
        return;
    }
    const float was = s.t; s.t += dt;
    auto at = [&](float x) { return was < x && s.t >= x; };
    if (s.t < LastSoul::kLash) player_.facingRight = s.side > 0.0f;
    auto dust = [&](float x, float y, int n, float v) {
        for (int k = 0; k < n; ++k) { Particle p; p.kind = 1; p.x = x + GiantShow::rnd(-22, 22); p.y = y; p.vx = GiantShow::rnd(-v, v); p.vy = GiantShow::rnd(-v, -0.15f * v); p.life = GiantShow::rnd(0.4f, 1.1f); particles_.push_back(p); }
    };
    if (at(0.05f)) { if (snd) quiet(SfxId::GIANT_BOOM, 0.40f, 0.8f); else audio_.playSfx(SfxId::SSG_12); crateShake_ = std::max(crateShake_, 4); show_.punch(0.3f, 0.0f); }
    if (at(LastSoul::kRise)) { quiet(SfxId::SOUL_RISE, 0.42f); dust(s.x0, s.floorY * 0.5f - 2.0f, 26, 90.0f); }
    for (int k = 0; k < 9; ++k) if (at(LastSoul::kDots + 0.14f * k)) {          // the dots ring as they find their places
        static const float n[9] = { 0.5f, 0.595f, 0.707f, 0.841f, 1.0f, 1.189f, 1.414f, 1.682f, 2.0f };
        quiet(SfxId::GIANT_SOUL, 0.16f + 0.015f * k, n[k]);
    }
    if (at(LastSoul::kShape)) quiet(SfxId::ICE, 0.30f, 0.8f);
    if (at(LastSoul::kCall)) { if (snd) audio_.playSfx(SfxId::SOUL_CALL); else audio_.playSfx(SfxId::SSG_16); crateShake_ = std::max(crateShake_, 6); show_.punch(0.8f, s.side * 9.0f); }
    if (at(LastSoul::kDive - 0.06f)) { if (snd) audio_.playSfx(SfxId::SOUL_DIVE); else audio_.playSfx(SfxId::SSG_12); }
    // where he will be met: as far as her lash reaches, at the height of her hands; she may still have been falling when it began
    if (s.t < LastSoul::kDive) { s.hitX = player_.x + s.side * 126.0f; s.hitY = player_.y * 2.0f - 106.0f; }
    if (at(LastSoul::kLash)) {
        player_.whipTimer = 0.0f; player_.hurtTimer = 0.0f; player_.crouching = false; player_.facingRight = s.side > 0.0f;
        actionWhip();
        player_.facingRight = s.side > 0.0f; player_.whipDir = WhipDir::HORIZ;
    }
    if (at(LastSoul::kHit)) {
        s.shatter(); s.hold = 0.11f;
        spawnHitSparks(s.hitX - s.side * 44.0f, player_.y - 32.0f, 16); dust(s.hitX - s.side * 44.0f, player_.y - 32.0f, 30, 170.0f);
        for (int k = 0; k < 24; ++k) show_.shards.push_back({ s.hitX - viewX_ + GiantShow::rnd(-60, 60), s.hitY + (HUD_H - viewY_) * 2.0f + GiantShow::rnd(-90, 90), s.side * GiantShow::rnd(-60, 420), GiantShow::rnd(-420, 60), GiantShow::rnd(0, 6), GiantShow::rnd(-9, 9), GiantShow::rnd(5, 18) });
        show_.punch(2.6f, -s.side * 42.0f); crateShake_ = 9;
        if (snd) audio_.playSfx(SfxId::SOUL_BREAK); else audio_.playSfx(SfxId::SSG_2C);
        audio_.playSfx(SfxId::BOSS_BLAST);
    }
    if (s.t > LastSoul::kHit) s.movePieces(dt);
    if (at(LastSoul::kHit + 0.75f)) quiet(SfxId::BREAK_GHOST, 0.34f, 0.8f);
    if (at(LastSoul::kOrb)) { quiet(SfxId::GIANT_SOUL, 0.34f, 0.5f); quiet(SfxId::GIANT_SOUL, 0.28f, 0.749f); }
    if (at(LastSoul::kFire)) { if (snd) audio_.playSfx(SfxId::ORB_FIRE); else audio_.playSfx(SfxId::EXPLODE); show_.punch(0.7f, 0.0f); const SDL_FPoint o = soulOrb(); dust(o.x, o.y * 0.5f, 26, 120.0f); }
    if (s.t > LastSoul::kFire - 0.25f) s.burnCells(dt, GiantShow::smooth((s.t - LastSoul::kFire + 0.25f) / 0.6f));
    if (s.t > LastSoul::kFire && snd && std::rand() % 1000 < (int)(dt * 5200.0f)) audio_.playQuiet((SfxId)((int)SfxId::FIRE_POP_1 + std::rand() % 4), 0.30f, GiantShow::rnd(0.85f, 1.2f));
    if (at(LastSoul::kBurn)) {                                            // the fire goes over to the picture itself, from the orb outwards
        const SDL_FPoint o = soulOrb();
        resetFinaleBurn();
        burnT_ = 0.0f; burnFromX_ = std::clamp((o.x - viewX_) / (float)curViewW(), 0.1f, 0.9f); burnFromY_ = std::clamp(twoScreens() ? (o.y * 0.5f - viewY_) / 240.0f : (o.y - viewY_ * 2.0f) / (float)VIEW_H_FULL, 0.1f, 0.9f);
    }
    if (s.t >= LastSoul::kBurn + 3.95f) {                              // and out of the dark comes the same place, without him
        resetFinaleBurn(); soul_ = LastSoul{};
        show_.shards.clear(); show_.zoom = 1.0f; show_.roll = show_.vRoll = show_.vZoom = 0.0f;
        submapFade_.phase = 2; submapFade_.t = 0.0f; submapFade_.white = false;
        boss_.active = true; boss_.defeated = true; boss_.bossId = 12;
        startPostBossOrb(10);
        wf_.orbT = 32;
    }
}

// where the orb hangs: freed where he was struck, it rises out of the splinters. World; y in square dots
SDL_FPoint Game::soulOrb() const {
    const float u = soul_.t - LastSoul::kOrb, k = GiantShow::smooth(u / 0.9f);
    return { soul_.hitX + soul_.side * 20.0f * k, soul_.hitY - 50.0f * k + 4.0f * std::sin(soul_.t * 3.1f) * k };
}

// the ghost itself, his cel of the third round of the castle, every line on a wave of its own. amp: dots; tear: 0 whole .. 1 gone to the sides
void Game::soulGhost(int f, float x, float feet, float amp, float tear, float size, uint8_t alpha) {
    const SpriteBank& bk = assets_.boss1R;
    SDL_Texture* tex = bk.tex(westernMode_);
    if (!tex || f >= (int)bk.frames.size()) return;
    const SpriteRect& sr = bk.frames[f];
    const float floorLine = soul_.floorY + (HUD_H - viewY_) * 2.0f, top = feet - sr.h * 2.0f * size;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    for (int row = 0; row < sr.h; ++row) {
        const float y = top + row * 2.0f * size;
        if (y > floorLine) break;
        float dx = amp * std::sin(soul_.t * 6.3f + row * 0.21f) + 0.4f * amp * std::sin(soul_.t * 11.0f - row * 0.37f);
        if (tear > 0.0f) {
            if (bit01(row, 31) < (tear - 0.35f) * 1.6f) continue;
            dx += (row & 1 ? 1.0f : -1.0f) * tear * tear * (70.0f + 90.0f * bit01(row, 30));
        }
        const int l = (row + (int)(soul_.t * 26.0f)) % 12 < 2 ? 1 : 0;                        // a lighter band climbs down him
        SDL_SetTextureColorMod(tex, l ? 206 : 115, l ? 239 : 165, 255); SDL_SetTextureAlphaMod(tex, l ? alpha : (uint8_t)(alpha * 4 / 5));
        const SDL_Rect from{ sr.x, sr.y + row, sr.w, 1 };
        const SDL_FRect to{ std::round(x - (float)sr.ax * size + dx), y * 0.5f, sr.w * size, size };
        SDL_RenderCopyF(r_, tex, &from, &to);
    }
    SDL_SetTextureColorMod(tex, 255, 255, 255); SDL_SetTextureAlphaMod(tex, 255);
}

void Game::renderLastSoul() {
    const LastSoul& s = soul_;
    const float t = s.t, oy = (HUD_H - viewY_) * 2.0f, floorLine = s.floorY + oy, x0 = s.x0 - viewX_;
    const bool few = coarse();
    static std::vector<LastSoul::Tri> mesh;
    if (t < LastSoul::kShape + 0.3f) {                                     // the floor opens in rings of light
        const GiantShow::Pen pen(r_, uhr::on);
        for (int k = 0; k < 3; ++k) {
            const float u = std::fmod(t * 0.9f + k / 3.0f, 1.0f), on = GiantShow::smooth(t / 0.4f) * (1.0f - GiantShow::smooth((t - LastSoul::kDots) / 1.2f));
            if (on > 0.05f) GiantShow::hoop(pen, x0, floorLine - 3.0f, (14.0f + 74.0f * u) * on, 0.20f, t * 16.0f, 0.0f, kWireCold, 0);
        }
    }
    const LastSoul::Pose q = s.pose(std::min(t, LastSoul::kHit));
    const float px = q.x - viewX_, py = q.y + oy;
    // his own shape: out of the floor, arm up while the dots gather, then the core of the glass
    if (t > LastSoul::kRise && t < LastSoul::kHit) {
        const float up = GiantShow::smooth((t - LastSoul::kRise) / 1.4f), in = GiantShow::smooth((t - LastSoul::kShape) / 0.6f);
        const float feet = floorLine + 126.0f * (1.0f - up) - 44.0f * up, mid = py + 62.0f;
        static const int kArm[5] = { 5, 7, 8, 9, 10 }, kFly[4] = { 10, 11, 10, 9 };
        const int k = (int)((t - LastSoul::kDots) * 7.0f), f = t < LastSoul::kDots ? (int)(t * 6.0f) % 5 : k < 5 ? kArm[k] : kFly[(int)(t * 7.0f) & 3];
        soulGhost(f, x0 + (px - x0) * in, feet + (mid - feet) * in, 26.0f * (1.0f - up) + 2.5f + 9.0f * std::max(0.0f, 1.0f - std::fabs(t - LastSoul::kCall) * 3.0f), 0.0f, 1.0f, (uint8_t)(230 - (int)(90 * in)));
    }
    struct Cut { SDL_Renderer* r; SDL_Rect was; bool had; ~Cut() { SDL_RenderSetClipRect(r, had ? &was : nullptr); } } cut{ r_, {}, SDL_RenderIsClipEnabled(r_) == SDL_TRUE };
    SDL_RenderGetClipRect(r_, &cut.was);
    {   // nothing of him reaches below the floor
        const int edge = (int)(floorLine * 0.5f) + 1;
        SDL_Rect above = cut.had ? cut.was : SDL_Rect{ 0, 0, curViewW(), edge };
        above.h = std::max(1, std::min(above.h, edge - above.y));
        SDL_RenderSetClipRect(r_, &above);
    }
    if (t > LastSoul::kDots - 0.5f && t < LastSoul::kShape + 0.25f) {     // the dots: a ball that turns, a ring, then his outline
        const GiantShow::Pen pen(r_, uhr::on);
        LastSoul::build(mesh, t, q.open, q.reach);
        const float u = t - LastSoul::kDots, in = GiantShow::smooth((u + 0.5f) / 0.5f), ring = GiantShow::smooth((u - 0.15f) / 0.45f), take = GiantShow::smooth((u - 0.65f) / 0.6f), by = floorLine - 120.0f;
        struct Dot { float x, y, z; }; static std::vector<Dot> dots; dots.clear();
        const int n = few ? LastSoul::kDotsN / 2 : LastSoul::kDotsN;
        for (int i = 0; i < n; ++i) {
            const float v = 1.0f - 2.0f * (i + 0.5f) / n, r = std::sqrt(1.0f - v * v), a = i * 2.39996f, b = i * 6.2832f / n;
            GiantShow::V3 ball{ std::cos(a) * r * 104.0f, v * 104.0f, std::sin(a) * r * 104.0f };
            const float w = 104.0f + 26.0f * std::cos(b * 9.0f); const GiantShow::V3 knot{ std::cos(b) * w, 26.0f * std::sin(b * 9.0f), std::sin(b) * w };
            ball = { ball.x + (knot.x - ball.x) * ring, ball.y + (knot.y - ball.y) * ring, ball.z + (knot.z - ball.z) * ring };
            ball = GiantShow::turn(ball, t * 2.6f, 0.5f * std::sin(t * 1.9f), 0.35f * ring);
            const LastSoul::Tri& m = mesh[(size_t)i * mesh.size() / n]; const int e = i % 3; const float h = bit01(i, 7);
            GiantShow::V3 to{ m.p[e].x + (m.p[(e + 1) % 3].x - m.p[e].x) * h, m.p[e].y + (m.p[(e + 1) % 3].y - m.p[e].y) * h, m.p[e].z + (m.p[(e + 1) % 3].z - m.p[e].z) * h };
            to = LastSoul::lean(to, q.yaw, q.pitch);
            const LastSoul::P2 f0 = LastSoul::flat(ball, x0, by, in), f1 = LastSoul::flat(to, px, py, q.size);
            dots.push_back({ f0.x + (f1.x - f0.x) * take, f0.y + (f1.y - f0.y) * take, ball.z + (to.z - ball.z) * take });
        }
        std::sort(dots.begin(), dots.end(), [](const Dot& l, const Dot& r) { return l.z < r.z; });
        for (const Dot& d : dots) {                                       // little balls: a dark rim, a body, a light
            const int z = d.z > 40.0f ? 2 : d.z > -25.0f ? 1 : 0, w = 1 + z;
            pen.colour(kWireCold[z]); pen.thick(d.x - w, d.y, d.x + w, d.y, w);
            pen.colour(kWireCold[z + 1]); if (z) pen.thick(d.x - w + 1, d.y - 1, d.x + w - 1, d.y - 1, w - 1); else pen.line(d.x, d.y, d.x, d.y);
        }
    }
    if (t > LastSoul::kShape - 0.1f && t < LastSoul::kHit) {              // the glass; while he throws himself forward older pictures of it hang behind
        const GiantShow::Pen pen(r_, uhr::on);
        const float solid = GiantShow::smooth((t - LastSoul::kShape + 0.1f) / 0.5f);
        struct Face { LastSoul::P2 p[3]; LastSoul::V3 n; float z; int ink; }; static std::vector<Face> faces;
        for (int ghost = t > LastSoul::kDive ? 2 : 0; ghost >= 0; --ghost) {
            const LastSoul::Pose g = s.pose(t - ghost * 0.055f);
            LastSoul::build(mesh, t - ghost * 0.055f, g.open, g.reach); faces.clear();
            for (const LastSoul::Tri& m : mesh) {
                LastSoul::V3 w[3]; Face f; for (int k = 0; k < 3; ++k) { w[k] = LastSoul::lean(m.p[k], g.yaw, g.pitch); f.p[k] = LastSoul::flat(w[k], g.x - viewX_, g.y + oy, g.size); }
                f.n = LastSoul::normal(w); f.z = (w[0].z + w[1].z + w[2].z) / 3.0f; f.ink = m.ink; faces.push_back(f);
            }
            std::sort(faces.begin(), faces.end(), [](const Face& l, const Face& r) { return l.z < r.z; });
            for (const Face& f : faces) {
                if (ghost) { pen.colour(kWireCold[2 - ghost]); for (int k = 0; k < 3; ++k) pen.line(f.p[k].x, f.p[k].y, f.p[(k + 1) % 3].x, f.p[(k + 1) % 3].y); continue; }
                if (f.ink == 2) {                                         // the eyes
                    static const uint8_t eye[2][3] = { { 231, 99, 41 }, { 255, 231, 148 } };
                    pen.colour(eye[t > LastSoul::kCall]); GiantShow::fill(pen, f.p[0], f.p[1], f.p[2]); continue;
                }
                LastSoul::glass(pen, f.p[0], f.p[1], f.p[2], f.n, f.ink, solid, 0, few);
                LastSoul::rim(pen, f.p[0], f.p[1], f.p[2], f.z, 0);
            }
        }
        if (t > LastSoul::kCall && t < LastSoul::kCall + 0.7f) for (int k = 0; k < 3; ++k) {       // the cry, in rings from his mouth
            const float u = (t - LastSoul::kCall) / 0.7f - 0.13f * k;
            if (u > 0.0f && u < 0.9f) GiantShow::hoop(pen, px - s.side * 12.0f, py - 52.0f, 24.0f + 300.0f * u, 1.2f, t * 20.0f, 0.25f * k, kWireCold, 0);
        }
    }
    if (t >= LastSoul::kHit) {
        const float u = t - LastSoul::kHit;
        if (u < 1.35f) soulGhost(11, px, py + 62.0f, 3.0f + 10.0f * u, std::clamp(u / 1.3f, 0.0f, 1.0f), 1.0f, 210);   // the man in it goes last, line after line
        const GiantShow::Pen pen(r_, uhr::on);
        for (const LastSoul::Piece& c : s.pieces) {
            LastSoul::V3 w[3]; LastSoul::P2 f[3]; const float k = std::min(1.0f, 0.3f + c.life);
            for (int i = 0; i < 3; ++i) { w[i] = GiantShow::turn(c.p[i], c.a, c.b, 0.0f); f[i] = LastSoul::flat(w[i], c.x - viewX_, c.y + oy, k); }
            const int heat = u < 0.10f ? 0 : c.life > 0.9f ? 1 : c.life > 0.45f ? 2 : 3;              // white-hot where it broke, then embers
            LastSoul::glass(pen, f[0], f[1], f[2], LastSoul::normal(w), c.ink, 1.0f, c.ink == 3 ? 0 : heat, few);
            LastSoul::rim(pen, f[0], f[1], f[2], 30.0f, heat);
        }
        for (int k = 0; k < 3; ++k) {
            const float r = (u - 0.07f * k) * (620.0f - 110.0f * k);
            if (r > 8.0f && r < 420.0f) GiantShow::hoop(pen, s.hitX - s.side * 44.0f - viewX_, s.hitY + oy, r, 0.5f + 0.4f * k, t * 12.0f, 0.5f * k, k & 1 ? kWireHot : kWireCold, 0);
        }
    }
    if (t >= LastSoul::kOrb) {
        const SDL_FPoint o = soulOrb(); const float ox = o.x - viewX_, y = o.y + oy;
        if (t < LastSoul::kOrb + 0.5f) {                                  // it is born in a star
            const GiantShow::Pen pen(r_, uhr::on); const float l = 120.0f * (1.0f - (t - LastSoul::kOrb) / 0.5f);
            for (int w = 1; w < 4; ++w) { pen.colour(kWireHot[w]); pen.thick(ox - l, y, ox + l, y, 3 - w); pen.thick(ox, y - l, ox, y + l, 3 - w); }
        }
        if (t > LastSoul::kFire - 0.25f) s.drawFire(GiantShow::Pen(r_, uhr::on), ox, y, 4);
        static const int kOrb[6] = { 52, 53, 54, 55, 54, 53 };
        const int f = kOrb[(int)(t * 7.05f) % 6]; const SpriteBank& bk = assets_.page2;
        if (f < (int)bk.frames.size()) { const SpriteRect& sr = bk.frames[f]; bk.draw(r_, westernMode_, f, (int)std::lround(ox) - sr.ax, (int)std::lround(y * 0.5f - sr.h * 0.5f)); }
    }
}
