// The heroines of another game in the place of Rusty (heroine.h). Their moves are those of TM.EXE, on our smooth physics: they walk crouched
// (0x4970), cannot rise or jump under a low ceiling (0x4894, 0x4706), one of them jumps once more in the air (0x4734). (part of game.cpp)
const Heroine* Game::girl() const { return guest_.on && guest_.purse.girl >= 0 && guest_.purse.girl < (int)girls_.size() ? &girls_[guest_.purse.girl] : nullptr; }

void Game::loadGirl() {
    if (girls_.empty()) girls_ = Heroine::all();
    player_.whipDuration = 7.0f / 14.1f;
    guest_.tellGirl();
    magicT_ = -1.0f; fairy_ = Fairy{};
    const Heroine* h = girl();
    if (!h) { assets_.loadHeroine(r_, assetDir_, "ACTOR" + std::to_string(guest_.stage) + "g0"); return; }      // the fairy is on that sheet
    player_.whipDuration = h->ticks * kGuestTick;
    player_.whipLevel = 1; player_.hasOwl = false;
    if (!assets_.loadHeroine(r_, assetDir_, "ACTOR" + std::to_string(guest_.stage) + "g" + std::to_string(guest_.purse.girl))) std::printf("[Guest] no sheets for heroine %d\n", guest_.purse.girl);
}

// no room to stand up where she crouches
bool Game::lowCeiling() const {
    if (!crawls() || !player_.onGround) return false;
    for (float dx : { -10.0f, 0.0f, 10.0f }) for (float up : { 30.0f, 38.0f }) if (isWorldSolid(player_.x + dx, player_.y - up)) return true;
    return false;
}

bool Game::secondJump() {
    const Heroine* h = girl();
    if (!h || !h->twice || player_.airJumped || player_.onGround || player_.onLadder || player_.swinging || player_.dying || player_.coyoteTimer > 0.0f
        || player_.hurtTimer > 0.0f || player_.whipTimer > 0.0f) return false;
    player_.airJumped = true;
    player_.jumpBufferTimer = 0.0f;
    player_.vy = -448.0f * kModernJumpV;
    audio_.playSfx(SfxId::JUMP);
    return true;
}

int Game::girlTick() const { if (origPhysics_ && player_.whipTimer > 0.0f) return std::clamp(player_.oWhipCnt, 1, girl()->ticks - 1); return player_.whipTimer <= 0.0f ? 0 : std::clamp(1 + (int)((player_.whipDuration - player_.whipTimer) / kGuestTick), 1, girl()->ticks - 1); }

// the blow of this tick; w = 0: it strikes nothing
SDL_Rect Game::girlBlow() const {
    const Heroine& h = *girl();
    const int t = girlTick();
    const bool up = player_.whipDir == WhipDir::UP;
    if (t == 0 || t >= (int)h.hit[up].size()) return {};
    const Heroine::Hit& q = h.hit[up][t];
    if (q.hw == 255) return {};
    const int x = (int)std::lround(player_.x) + (up || player_.facingRight ? q.dx : -q.dx) * 8, low = (int)std::lround(player_.y) + q.dy + (!up && player_.crouching ? 16 : 0);
    return { x - q.hw * 8, low - q.h, q.hw * 16 + 8, q.h + 1 };
}

// cel of her sheet, TM 0x3720 and 0x312B; 0x34 more when she faces right
int Game::girlCel() const {
    const Player& p = player_;
    const int right = p.facingRight ? 0x34 : 0;
    if (p.dying) return right + (p.onGround ? 0x26 : 0x24 + (p.vy > 0.0f));
    if (p.swinging) return right + (p.swingAng < 0x70 ? (right ? 0x33 : 0x31) : p.swingAng > 0x90 ? (right ? 0x31 : 0x33) : 0x32);
    if (const int t = girlTick()) {
        const int k = std::min(t, 3) - 1;
        if (p.whipDir == WhipDir::UP) return 0x34 + 0x38 + k;
        return right + k + (p.crouching ? 0x28 : p.onGround ? 8 : 0x1e);
    }
    if (p.onLadder) return 0x68 + ((int)std::floor(p.animTimer * 0.5f) % 4 + 4) % 4;
    if (p.hurtTimer > 0.0f) return right + 0x24;
    if (p.backdashTimer > 0.0f) return right + 0x27;
    if (!p.onGround) return right + (p.vy < -75.0f ? 0x21 : p.vy <= 38.0f ? 0x22 : 0x23);
    const bool goes = std::fabs(p.vx) > 10.0f;
    const int step = goes ? (int)p.animTimer % 8 : 0;
    if (p.crouching) return right + 0x0b + step;
    if (goes) return right + (p.running ? 0x16 : 0) + step;
    // standing: a moment like the walk, then the small move of each of them; at an edge she waves her arms
    const int n = (int)(girlStill_ / kGuestTick);
    if (n < 2) return right;
    static const int kRest[4] = { 0, 1, 2, 1 };
    const auto floor = [&](float dx) { return isWorldSolid(p.x + dx, p.y + 2.0f); };
    const bool l = floor(-10.0f), r = floor(10.0f);
    const int from = floor(0.0f) || l == r || guestRide_ >= 0 ? 0x13 : l == p.facingRight ? 0x2e : 0x2b;
    return right + from + kRest[(n - 2) / 2 % 4];
}

// The magic of her first bomb, TM 0x3C48..0x3D79, moved by 0x560D and drawn by 0x53B6. She stands still and nothing touches her meanwhile.
bool Game::girlCasts() const { return magicT_ >= 0.0f; }

bool Game::castGirlMagic() {
    const Heroine* h = girl();
    if (!h || h->magic < 0) return false;
    magicT_ = 0.0f; magicTick_ = -1;
    player_.whipTimer = 0.0f; player_.vx = 0.0f; player_.backdashTimer = 0.0f;
    const float left = camX_ + (curViewW() - 640) * 0.5f;
    for (int i = 0; i < 7; ++i) magicFall_[i] = { left + 8.0f * (15 + 12 * i + softRand(8) - 4), camY_, softRand(2), softRand(8), true };
    return true;
}

void Game::updateGirlMagic(float dt) {
    if (!girlCasts()) return;
    const Heroine* h = girl();
    if (!h || player_.dying) { magicT_ = -1.0f; return; }
    magicT_ += dt;
    const int t = (int)(magicT_ / kGuestTick);
    if (h->magic == 1 && t >= 6 && t < 23 && t != magicTick_) { audio_.playOther(0x2c); shakeTimer_ = std::max(shakeTimer_, 2.0f * kGuestTick); }
    magicTick_ = t;
    if (t >= (h->magic == 0 ? 34 : 23)) magicT_ = -1.0f;
}

// What it strikes now: each ball only once, the pillar and the waves with every tick.
void Game::girlMagicBlows(std::vector<Guest::Blow>& blows) const {
    if (!girlCasts()) return;
    const Heroine& h = *girl();
    const float t = magicT_ / kGuestTick;
    const int dmg = difficulty_ == 0 ? h.magicEasy : h.magicDmg, x = (int)std::lround(player_.x), y = (int)std::lround(player_.y);
    if (h.magic == 0) {
        for (const auto& f : magicFall_) {
            const float n = t - f.wait - 6.0f;
            const bool on = f.live && n > 0.0f;
            blows.push_back({ on, (int)(f.x - 8.0f * std::max(0.0f, n)) - 48, (int)(f.y + (16 + f.wait) * std::max(0.0f, n)) - 32, 104, 33, dmg });
        }
    } else if (t >= 6.0f && h.magic == 1) blows.push_back({ true, x - 64, y - 100, 136, 101, dmg });
    else if (t >= 4.0f && h.magic == 2) for (int s = -1; s <= 1; s += 2)
        blows.push_back({ true, x + (int)(s * (t - 4.0f) * 32.0f) - 32, (int)camY_, 72, 193, dmg });
}

// The cel of herself while she casts, with the light she gathers over it; -1: she is drawn as always
bool Game::renderGirlMagic() {
    if (!girlCasts()) return false;
    const SpriteBank& bk = assets_.heroine[1];
    const Heroine& h = *girl();
    const float t = magicT_ / kGuestTick;
    const int k = (int)t, n = (int)bk.frames.size();
    const int px = (int)std::lround(player_.x) - viewX_, py = HUD_H + (int)std::lround(player_.y) - viewY_;
    const auto at = [&](int f, int x, int low) { if (f >= 0 && f < n) bk.draw(r_, westernMode_, f, x - bk.frames[f].ax, low - bk.frames[f].h); };
    static const uint8_t kLight[23][2] = { { 26, 0 }, { 26, 0 }, { 27, 0 }, { 27, 0 }, { 27, 0 }, { 28, 0 }, { 28, 0 }, { 28, 29 }, { 28, 30 }, { 28, 31 }, { 32, 0 },
        { 33, 0 }, { 32, 0 }, { 33, 0 }, { 32, 0 }, { 33, 0 }, { 32, 0 }, { 28, 31 }, { 28, 30 }, { 28, 31 }, { 28, 30 }, { 26, 29 }, { 26, 30 } };      // CS:52F0
    static const uint8_t kFire[7][2] = { { 26, 29 }, { 26, 30 }, { 26, 31 }, { 27, 32 }, { 27, 33 }, { 27, 34 }, { 27, 35 } };                         // CS:5358
    const bool casts = k < 23;
    if (casts) {
        if (h.magic == 1) { at(kLight[k][0], px, py); if (kLight[k][1]) at(kLight[k][1], px, py); }
        else {
            at(h.magic == 2 ? (k < 3 ? 26 : k < 7 ? 27 : 28) : k < 2 ? 26 : k < 5 ? 27 : 28, px, py);
            if (h.magic == 2 && k < 7) at(kFire[k][1], px, py - 48);
        }
    }
    if (h.magic == 0) for (const auto& f : magicFall_) {
        const float m = std::max(0.0f, t - f.wait - 6.0f);
        if (t > 6.0f && m > 0.0f) at(29 + 4 * f.size + (k >> 2 & 3), (int)std::lround(f.x - 8.0f * m) - viewX_, HUD_H + (int)std::lround(f.y + (16 + f.wait) * m) - viewY_);
    }
    if (h.magic == 2 && t > 6.0f) for (int s = -1; s <= 1; s += 2) {       // two bows of twelve pieces, bent away from her
        static const uint8_t kPiece[12] = { 0, 1, 2, 3, 4, 4, 4, 4, 5, 6, 7, 8 }, kIn[12] = { 2, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 2 };
        const int x = px + (int)std::lround(s * (t - 4.0f) * 32.0f);
        for (int i = 0; i < 12; ++i) at((s > 0 ? 45 : 36) + kPiece[i], x - s * 8 * kIn[i], HUD_H + (int)std::lround(camY_) - viewY_ + 16 * (i + 1));
    }
    return casts;
}

// The fourth bomb (TM 0x3DA1, 0x56E1): a fairy with a spear who flies along, half way between where she is and where she was eight ticks ago.
// At the start of a blow she goes for the first enemy in the view, for one MP, and comes back.
void Game::fairyTick(bool struck) {
    Fairy& f = fairy_;
    const bool here = (girl() ? guest_.purse.bomb == 4 : player_.hasOwl) && !player_.dying;      // for Rusty it is her owl
    f.wasX = f.x; f.wasY = f.y;
    for (int i = 0; i < 7; ++i) { f.trail[i][0] = f.trail[i + 1][0]; f.trail[i][1] = f.trail[i + 1][1]; }
    f.trail[7][0] = player_.x; f.trail[7][1] = player_.y;
    if (!here) { f.on = false; return; }
    if (!f.on || std::fabs(f.x - player_.x) > 900.0f || std::fabs(f.y - player_.y) > 500.0f) {
        f = Fairy{}; f.on = true; f.x = f.wasX = player_.x; f.y = f.wasY = player_.y - 60.0f; f.ang = player_.facingRight ? 0x40 : 0xC0;
        for (auto& t : f.trail) { t[0] = player_.x; t[1] = player_.y; }
    }
    const auto aim = [&](float x, float y) {          // 0x8710 on (4 * columns, lines): 0 up, 0x40 right
        return (int)std::lround(std::atan2((x - f.x) * 0.5f, f.y - y) * (256.0f / 6.2831853f)) & 255;
    };
    const auto fly = [&](int across, int down) {      // 0x58F5: a quarter of the sine, and three times over in lines
        const float a = f.ang * (6.2831853f / 256.0f);
        f.x += std::sin(a) * across; f.y -= std::cos(a) * down * 3.0f / 8.0f;
    };
    const float homeX = player_.x, homeY = player_.y - 60.0f;
    int px = 0, py = 0;
    if (f.state == 1) {
        if (struck || !guest_.prey(f.prey, px, py)) {
            f.state = 2; f.n = 0;
            const int home = aim(homeX, homeY);
            f.less = home >= ((f.ang + 0x80) & 255) && home <= f.ang;
        } else { f.ang = aim((float)px, (float)py); fly(0x23, 0x28); }
    } else if (f.state == 2) {
        if (std::fabs(homeX - f.x) < 16.0f && std::fabs(homeY - f.y) < 8.0f) { f.state = 0; f.n = 0; }
        const int home = aim(homeX, homeY);
        if (((home + 8) & 0xF0) != ((f.ang + 8) & 0xF0) && f.n <= 10) f.ang = (f.ang + (f.less ? -0x10 : 0x10)) & 255; else f.ang = home;
        fly(0x11, 0x14); ++f.n;
    }
    if (f.state == 0) {
        static const int8_t kLoop[32][2] = { { 0, 0 }, { 0, 1 }, { 0, 2 }, { -1, 2 }, { -1, 3 }, { -2, 3 }, { -2, 3 }, { -3, 2 }, { -3, 0 }, { -3, -1 }, { -3, -2 }, { -2, -3 }, { -1, -3 },
            { -1, -2 }, { 0, -2 }, { 0, -1 }, { 0, 0 }, { 0, 1 }, { 0, 2 }, { 1, 2 }, { 1, 3 }, { 2, 3 }, { 2, 3 }, { 3, 2 }, { 3, 0 }, { 3, -1 }, { 3, -2 }, { 2, -3 }, { 1, -3 }, { 1, -2 },
            { 0, -2 }, { 0, -1 } };                   // DS:3677, columns and lines
        if (player_.whipTimer > 0.0f && f.blow != player_.whipSerial && guest_.purse.mp > 0) {
            f.blow = player_.whipSerial;
            f.prey = guest_.firstPrey((int)camX_ + (curViewW() - 640) / 2, (int)camY_);
            if (f.prey >= 0) { --guest_.purse.mp; f.state = 1; f.n = 0; return; }
        }
        const float half = (player_.x - f.trail[0][0]) * 0.5f;
        if (std::fabs(half) >= 8.0f) f.ang = half > 0.0f ? 0x40 : 0xC0;
        f.x = f.trail[0][0] + half + 8.0f * kLoop[f.n & 31][0];
        f.y = (f.trail[0][1] + player_.y) * 0.5f - 60.0f + kLoop[f.n & 31][1];
        f.n = (f.n + 1) & 31;
    }
}

void Game::renderFairy() {
    const Fairy& f = fairy_;
    if (rustyHere() && f.on && state_ == GameState::PLAYING && assets_.page1.frames.size() > 28) {      // DS:28B7, 28CF, 28FF of Rusty
        static const int kOwl[4][2] = { { 19, 0 }, { 20, 0 }, { 17, 0 }, { 18, 9 } }, kDive[8][2] = { { 26, 3 }, { 25, 0 }, { 25, 0 }, { 25, 0 }, { 27, 3 }, { 28, 0 }, { 28, 0 }, { 28, 0 } };
        const float q = std::clamp(guestAcc_ / kGuestTick, 0.0f, 1.0f);
        const int* c = f.state == 1 ? kDive[((f.ang + 16) >> 5) & 7] : kOwl[f.n >> 1 & 3];
        const int cel = c[0] + (f.state != 1 && f.ang >= 0x80 ? 4 : 0);
        const SpriteRect& s = assets_.page1.frames[(size_t)cel];
        assets_.page1.draw(r_, true, cel, (int)std::lround(f.wasX + (f.x - f.wasX) * q) - viewX_ - s.w / 16 * 8, HUD_H + (int)std::lround(f.wasY + (f.y - f.wasY) * q) - viewY_ + c[1] - s.h + 1);
        return;
    }
    const SpriteBank& bk = assets_.heroine[1];
    if (!f.on || bk.frames.size() < 26 || state_ != GameState::PLAYING) return;
    const float k = std::clamp(guestAcc_ / kGuestTick, 0.0f, 1.0f);
    static const int kWing[4] = { 16, 17, 14, 15 }, kFly[8] = { 24, 22, 22, 22, 23, 25, 25, 25 }, kWay[16] = { 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 0 };    // DS:36F7, 370F, 373F
    const int cel = f.state == 1 ? kFly[kWay[((f.ang - 8) & 255) >> 4]] : kWing[f.n >> 1 & 3] + (f.ang >= 0x80 ? 4 : 0);
    const SpriteRect& s = bk.frames[cel];
    bk.draw(r_, westernMode_, cel, (int)std::lround(f.wasX + (f.x - f.wasX) * k) - viewX_ - s.ax, HUD_H + (int)std::lround(f.wasY + (f.y - f.wasY) * k) - viewY_ - s.h);
}

void Game::renderGirl() {
    if (renderGirlMagic()) return;
    const SpriteBank& body = assets_.heroine[0];
    if (body.frames.size() < 0x6f) return;
    const int px = (int)std::lround(player_.x) - viewX_, py = HUD_H + (int)std::lround(player_.y) - viewY_;
    const auto at = [&](int cel, int fx, int fy) {     // DS:3082: a few cels stand a little off; on a ring the raised hand is on the rope (CS:374F)
        const SpriteRect& s = body.frames[cel];
        const int c = cel % 0x34, side = cel >= 0x34 ? 1 : -1;
        static const int8_t kRing[2][3] = { { 3, 1, -3 }, { -3, -1, 3 } };
        int ox = c == 0x20 && cel < 0x68 ? 8 * side : 0, oy = cel >= 0x68 ? 0 : c == 0x1e ? -1 : c == 0x1f ? -2 : c == 0x20 ? -4 : c == 0x31 ? 1 : c == 0x32 ? 6 : 0;
        if (c >= 0x31 && c <= 0x33 && cel < 0x68) ox += 8 * kRing[side > 0][c - 0x31];
        return SDL_Point{ fx - s.ax + ox, fy - s.h + oy };
    };
    if (guestWon_ && !assets_.heroine[2].frames.empty()) {       // DS:365C: 17 ticks
        static const int kTurn[4] = { 0, 1, 2, 1 };
        const int k = kTurn[std::min(16, (int)(guestWonT_ / kGuestTick)) % 4];
        const SpriteRect& s = assets_.heroine[2].frames[k];
        assets_.heroine[2].draw(r_, westernMode_, k, px - s.ax, py - s.h);
        return;
    }
    const bool shield = player_.shieldTimer > 0.0f;
    if (useConsoleFx() && !shield) {
        static const uint8_t kTone[4] = { 240, 200, 160, 120 }, kSeen[4] = { 128, 104, 72, 36 };
        for (const Afterimage& af : afterimages_) {
            if (af.frame < 0 || af.frame >= (int)body.frames.size()) continue;
            const int k = std::clamp((int)(af.age * 15.0f), 0, 3);
            const SDL_Point q = at(af.frame, (int)std::lround(af.x) - viewX_, HUD_H + (int)std::lround(af.y) - viewY_);
            body.draw(r_, westernMode_, af.frame, q.x, q.y, false, kTone[k], kTone[k], 255, kSeen[k]);
        }
    }
    if (shield) {                                      // 0x330F: four of her, older and darker
        static const uint8_t kBlue[4][3] = { { 0, 17, 51 }, { 34, 51, 136 }, { 68, 102, 187 }, { 119, 153, 221 } };
        const int n = std::min(4, (int)(player_.shieldTimer / std::max(0.1f, player_.shieldLen) * 8.0f));
        for (int k = 4 - n; k < 4; ++k) {
            const auto& g = player_.shieldHist[2 * k];
            if (g.frame < 0 || g.frame >= (int)body.frames.size()) continue;
            const SDL_Point q = at(g.frame, (int)std::lround(g.x) - viewX_, HUD_H + (int)std::lround(g.y) - viewY_);
            body.drawSilhouette(r_, westernMode_, g.frame, q.x, q.y, kBlue[k][0], kBlue[k][1], kBlue[k][2]);
        }
    }
    if (blinkHidden()) return;
    if (player_.swinging) {
        const int rx = (int)std::lround(player_.swingPivotX) - viewX_, ry = HUD_H + (int)std::lround(player_.swingPivotY) - viewY_;
        SDL_SetRenderDrawColor(r_, 238, 85, 187, 255); SDL_RenderDrawLine(r_, px, py - 44, rx, ry);
        SDL_SetRenderDrawColor(r_, 238, 238, 255, 255); SDL_RenderDrawLine(r_, px + 1, py - 44, rx + 1, ry);
    }
    const int cel = girlCel();
    const SDL_Point q = at(cel, px, py);
    if (whiteFlash()) body.drawSilhouette(r_, westernMode_, cel, q.x, q.y, 238, 238, 255); else body.draw(r_, westernMode_, cel, q.x, q.y);
    if (const int t = girlTick()) {
        const bool up = player_.whipDir == WhipDir::UP;
        const auto& arm = girl()->arm[up ? 2 : player_.crouching ? 1 : 0][player_.facingRight];
        if (t > (int)arm.size() || arm[t - 1].cel < 0) return;
        const Heroine::Arm& a = arm[t - 1];
        const int f = a.cel + (up ? 10 : player_.facingRight ? 0 : 5);
        if (f >= (int)assets_.heroine[1].frames.size()) return;
        const SpriteRect& s = assets_.heroine[1].frames[f];
        assets_.heroine[1].draw(r_, westernMode_, f, px - 32 + 8 * a.dx - s.ax, py - 47 + a.dy - s.h);
    }
}

namespace {
struct Land { int file = 0, cel = 0, x = 0, y = 0; };
Land landAt(int n) { Land l; if (std::sscanf(gamedir::line("land" + std::to_string(n)).c_str(), "%d,%d,%d,%d", &l.file, &l.cel, &l.x, &l.y) != 4) l = {}; return l; }
}

// With every key three more lands, at last the castle (TM 0x7644). One may go back to those already won.
bool Game::landOpen(int n) const {
    int from[4] = {};
    std::sscanf(gamedir::line("landopen").c_str(), "%d,%d,%d,%d", &from[0], &from[1], &from[2], &from[3]);
    return n >= from[std::clamp(guest_.purse.keys, 0, 3)] && landAt(n).file > 0;
}

// Where the cursor waits: the first land not yet won, and if all of them are, one whose treasure she has missed.
int Game::likelyLand() const {
    const Guest::Purse& g = guest_.purse;
    for (int n = 9; n >= 0; --n) if (landOpen(n) && !(g.done >> n & 1)) return n;
    for (int n = 9; n >= 0; --n) if (landOpen(n) && !(g.loot >> n & 1)) return n;
    return 9;
}

// The land she is going to: its first map, with everything full, as at the beginning of every stage (TM 0x5CB7)
bool Game::readyLand() {
    Guest::Purse& g = guest_.purse;
    const int file = landAt(landPick_).file;
    for (int map = 101; file && !gamedir::line("map" + gamedir::mapFile(map)).empty(); ++map) {
        int s = 0, p = 1;
        if (std::sscanf(gamedir::line("map" + gamedir::mapFile(map)).c_str(), "%d,%d", &s, &p) != 2 || s != file || p != 0) continue;
        currentStage_ = map;
        g.stage = file; g.life = g.lifeMax; g.mp = g.mpMax; dropBombs(); g.time = Guest::FULL_TIME;
        player_.hearts = g.mp;
        return true;
    }
    return false;
}

// The choice of a heroine (TM 0x75D7): the picture and the three portraits of 1994, hers in colour, the others blue. Rusty waits behind DOWN.
// Then the choice of a land, on the map below them.
void Game::chooseHeroine() {
    landChoice_ = false;
    if (const char* t = std::getenv("RUSTY_LANDS")) std::sscanf(t, "%d,%d,%d", &guest_.purse.keys, &guest_.purse.loot, &guest_.purse.done);      // test
    state_ = GameState::HEROINE;
    syncMusic();
}

void Game::heroineKey(SDL_Keycode key, bool confirm) {
    int& g = guest_.purse.girl;
    if (landChoice_) {
        const Land from = landAt(landPick_);
        const int dx = key == SDLK_RIGHT ? 1 : key == SDLK_LEFT ? -1 : 0, dy = key == SDLK_DOWN ? 1 : key == SDLK_UP ? -1 : 0;
        if (key == SDLK_ESCAPE) { landChoice_ = false; audio_.playSfx(SfxId::MENU_MOVE); return; }
        if (confirm) {
            if (!readyLand()) return;
            audio_.playSfx(SfxId::MENU_OK);
            saveGameToSlot(0);
            loadStage(currentStage_); state_ = GameState::PLAYING; syncMusic();
            return;
        }
        if (!dx && !dy) return;
        int best = -1; float near = 1e9f;
        for (int n = 0; n < 10; ++n) {
            if (n == landPick_ || !landOpen(n)) continue;
            const Land l = landAt(n);
            const float along = (float)((l.x - from.x) * dx + (l.y - from.y) * 2 * dy), aside = std::fabs((float)((l.x - from.x) * dy + (l.y - from.y) * 2 * dx));
            if (along <= 0.0f || along + aside * 2.0f >= near) continue;
            near = along + aside * 2.0f; best = n;
        }
        if (best >= 0) { landPick_ = best; audio_.playOther(0x35); }
        return;
    }
    const int was = g, last = std::max(1, std::atoi(gamedir::line("girls").c_str())) - 1;
    if (key == SDLK_LEFT) g = g > last ? last : std::max(0, g - 1);
    else if (key == SDLK_RIGHT) g = std::min(last, g + 1);
    else if (key == SDLK_DOWN || key == SDLK_UP) { if (g > last) g = girlWas_; else { girlWas_ = g; g = last + 1; } }
    else if (key == SDLK_ESCAPE) { state_ = GameState::TITLE; syncMusic(); return; }
    else if (confirm) { audio_.playOther(0x27); landChoice_ = true; landPick_ = likelyLand(); return; }
    if (g != was) audio_.playOther(0x35);
}

void Game::renderHeroines() {
    const bool pl = lang_ == Lang::PL;
    const SDL_Rect all{ 0, 0, SCREEN_W, SCREEN_H };
    if (!selectArt_) {
        selectArt_ = assets_.loadPicture(r_, assetDir_ + "/orig/SELECT_BG.rgba");
        assets_.loadSheet(r_, selectBank_, assetDir_, "SELECT");
    }
    SDL_SetRenderDrawColor(r_, 0, 0, 0, 255); SDL_RenderClear(r_);
    if (selectArt_) SDL_RenderCopy(r_, selectArt_, nullptr, &all);
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    const int g = guest_.purse.girl, last = (int)std::max(1, std::atoi(gamedir::line("girls").c_str())) - 1;
    const bool rusty = g > last;
    if (lang_ != Lang::JA || !landChoice_) {           // over the Japanese heading, so that the map below stays free
        const SDL_Rect head{ 184, 0, 272, 27 };
        SDL_SetRenderDrawColor(r_, 0, 0, 0, 255); SDL_RenderFillRect(r_, &head);
        const std::string one = landChoice_ ? (pl ? "DOKĄD?" : "WHERE TO?") : rusty ? "RUSTY" : gamedir::word("girlname" + std::to_string(g), pl, "");
        const std::string two = landChoice_ ? gamedir::word("landname" + std::to_string(landPick_), pl, "") : rusty ? (pl ? "GOŚCINNIE, Z WŁASNYM BICZEM" : "A GUEST WITH HER OWN WHIP")
                              : gamedir::word("girlword" + std::to_string(g), pl, "");
        assets_.font.drawText(r_, one, SCREEN_W / 2, 0, { 255, 218, 108, 255 }, 1, true);
        assets_.font.drawText(r_, two, SCREEN_W / 2, 12, { 214, 214, 230, 255 }, 1, true);
    }
    if (selectBank_.frames.size() < 34) return;
    auto put = [&](int f, int x, int y) { const SpriteRect& s = selectBank_.frames[f]; selectBank_.draw(r_, false, f, (float)(x - s.ax), (float)(y - s.h)); };
    for (int k = 0; k < 3; ++k) put(15 + k + (k == g ? 0 : 16), 176 + 144 * k, 152);
    for (int k = 0; k < std::min(3, guest_.purse.keys); ++k) put(2 + k, 480 + 32 * k, 184);         // the keys, below the portraits
    for (int n = 0; n < 10; ++n) {
        if (!landOpen(n)) continue;
        const Land l = landAt(n);
        put(l.cel + (landChoice_ && n == landPick_ ? 0 : 16), l.x, l.y);
        const int marks = (guest_.purse.done >> n & 1) + (guest_.purse.loot >> n & 1);              // TM 0x78BE: won or the treasure found; both
        if (marks) put(marks == 2 ? 0 : 1, l.x, l.y + 8);
    }
    if (landChoice_) return;
    // Rusty has no portrait on the sheet of 1994: down brings in a fourth frame for the guest, up sends it away
    if (guestCard_ > 0.0f) if (DualTexture* face = assets_.getCutsceneTex(r_, assetDir_, "VS1_04")) {
        const float rest = 1.0f - guestCard_;
        const int x = SCREEN_W / 2, y = 284 + (int)std::lround(rest * rest * (SCREEN_H - 284 + 128));
        put(16, x, y);                                 // the golden frame of Midia, with the other face in it
        const SDL_Rect in{ x - 56, y - 120, 112, 112 }, head{ 29, 0, 112, 112 };   // dot for dot from her picture of the first scene
        SDL_SetRenderDrawColor(r_, 0, 0, 0, 255); SDL_RenderFillRect(r_, &in);
        if (SDL_Texture* t = face->tex(true)) { SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255); SDL_RenderCopy(r_, t, &head, &in); }
    }
    assets_.font.drawText(r_, rusty ? (pl ? "W GÓRĘ: WRÓĆ" : "UP: BACK") : (pl ? "W DÓŁ: RUSTY" : "DOWN: RUSTY"), 176, 155, { 190, 176, 204, 255 }, 1, true);
}

// A title of its own, with the menu in the frame that the picture of 1994 has for it
bool Game::renderGuestTitle() {
    if (gamedir::line("titlepic").empty()) return false;
    if (!titleArt_) titleArt_ = assets_.loadPicture(r_, assetDir_ + "/orig/" + gamedir::line("titlepic") + ".rgba");
    if (!titleArt_) return false;
    const SDL_Rect all{ 0, 0, SCREEN_W, SCREEN_H };
    SDL_RenderCopy(r_, titleArt_, nullptr, &all);
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    menuOpenFor(GameState::TITLE);
    if (menu_.size() > 1) {
        SDL_SetRenderDrawColor(r_, 4, 2, 10, 150); SDL_RenderFillRect(r_, &all);
        renderMenu(SCREEN_W / 2, SCREEN_H - 2, 420, true);
        return true;
    }
    renderMenu(SCREEN_W / 2, SCREEN_H - 6, 430, true);
    int y = 206;
    for (int k = 1; k < 9; ++k) {
        std::string s = gamedir::line("own" + std::to_string(k));
        if (s.empty()) break;
        if (s.compare(0, 2, "W,") == 0) { if (!westernMode_) continue; s.erase(0, 2); }       // the publishers of the Western story
        for (int d = 1; d >= 0; --d) assets_.font.drawText(r_, s, 320 + d, y + d, d ? SDL_Color{ 4, 4, 24, 255 } : SDL_Color{ 224, 224, 248, 255 }, 1, true);
        y += 13;
    }
    return true;
}
