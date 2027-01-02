// The enemies of another game on this engine: guest.h runs their own programs, here they meet Rusty. (part of game.cpp)
namespace {
constexpr float kGuestTick = 3.0f / 56.4f;
}

void Game::loadGuest() {
    guest_.drop();
    guestUp_ = false; gateUp_ = true;
    guestWon_ = false; guestWonT_ = guestWonAcc_ = 0.0f; guestCamX_ = guestCamY_ = -1.0f;
    guestAcc_ = 0.0f; guestBlow_ = {}; guestSolids_.clear(); guestRide_ = -1;
    if (gamedir::line("scripts") != "totsugeki") return;
    int stage = 0, phase = 0;
    if (std::sscanf(gamedir::line("map" + gamedir::mapFile(currentStage_)).c_str(), "%d,%d", &stage, &phase) != 2) return;
    const StageMap& m = assets_.bg1Map;
    std::vector<uint8_t> map = { (uint8_t)m.width, (uint8_t)(m.width >> 8), (uint8_t)m.height, (uint8_t)(m.height >> 8) };
    map.insert(map.end(), m.tiles.begin(), m.tiles.end());
    map.insert(map.end(), m.flags.begin(), m.flags.end());
    // A new stage gives back hearts, MP and the clock and takes the bomb; so does a lost life (TM 0x5CB7, 0x4E14). Between two maps of a
    // stage nothing changes.
    Guest::Purse& g = guest_.purse;
    guest_.hearts = difficulty_ == 0 ? 6 : difficulty_ == 1 ? 5 : 3;             // the levels of 1994 are hard with three
    const bool full = g.life >= g.lifeMax;
    g.lifeMax = guest_.heartsNow();
    g.life = full ? g.lifeMax : std::min(g.life, g.lifeMax);
    if (g.stage != stage || g.life <= 0) { g.stage = stage; g.life = g.lifeMax; g.mp = g.mpMax; dropBombs(); g.time = Guest::FULL_TIME; }
    if (const char* t = std::getenv("RUSTY_PURSE")) std::sscanf(t, "%d,%d,%d,%d,%d,%d", &g.life, &g.lifeMax, &g.mp, &g.mpMax, &g.bomb, &g.bombs);   // test
    if (const char* t = std::getenv("RUSTY_ARMS")) { int o = 0; std::sscanf(t, "%u,%d,%d", &player_.unlockedSubs, &o, &player_.whipLevel); player_.hasOwl = o != 0; }      // test: weapons (a bit each), owl, whip
    player_.maxHp = g.lifeMax; player_.hp = g.life; player_.hearts = g.mp;
    stageTimer_ = g.time / 14.1f;
    if (const char* t = std::getenv("RUSTY_GIRL")) g.girl = std::atoi(t);          // test
    guest_.land = 0;
    for (int n = 0, file = 0; std::sscanf(gamedir::line("land" + std::to_string(n)).c_str(), "%d", &file) == 1; ++n) if (file == stage) guest_.land = n;
    if (!guest_.load(assetDir_, stage, phase, map)) std::printf("[Guest] no enemies for map %d\n", currentStage_);
    if (std::getenv("RUSTY_LOG_HURT")) std::printf("[Guest] map %d: tune '%s' -> %d\n", currentStage_, guest_.tune.c_str(), (int)guestTrack());
    loadGirl();
}

// What the script of the stage has put on, else the tune of the round: that of its first map (map1=stage,phase,tune)
TrackId Game::guestTrack() const {
    static const std::pair<const char*, TrackId> kTunes[] = { { "ROUND1", TrackId::STAGE1 }, { "ROUND2", TrackId::STAGE2 }, { "ROUND3", TrackId::STAGE3 },
        { "ROUND4", TrackId::STAGE4 }, { "BOSS2", TrackId::BOSS2 }, { "BOSS", TrackId::BOSS1 }, { "BOSS3", TrackId::STAGE5_1 }, { "FEVER", TrackId::STAGE6 }, { "LASTBOSS", TrackId::LASTBOSS } };
    const int first = guestMap(guest_.stage, 0);
    const std::string l = gamedir::line("map" + gamedir::mapFile(first ? first : currentStage_)), name = guest_.tune.empty() ? l.substr(l.rfind(',') + 1) : guest_.tune;
    if (name == "-") return TrackId::NONE;
    for (const auto& t : kTunes) if (name == t.first) return t.second;
    return TrackId::STAGE1;
}

void Game::updateGuest(float dt) {
    if (!guest_.on) return;
    const bool still = player_.onGround && std::fabs(player_.vx) <= 10.0f && player_.whipTimer <= 0.0f && !player_.crouching;
    girlStill_ = still ? girlStill_ + dt : 0.0f;
    if (player_.onGround || player_.onLadder || player_.swinging) player_.airJumped = false;
    updateGirlMagic(dt);
    Guest::Purse& g = guest_.purse;
    g.life = std::min(player_.hp, g.lifeMax);                                    // what hurt her meanwhile
    // a lash is noted whenever it is out, so that none falls between two ticks
    if (whipHitLive()) {
        const SDL_Rect w = origPhysics_ ? getWhipHitbox() : getWhipHitboxLoose();
        guestBlow_ = { true, w.x, w.y, w.w, w.h, girl() ? (difficulty_ == 0 ? girl()->dmgEasy : girl()->dmg) : 2 + std::clamp(player_.whipLevel, 1, 3) };
    }
    if (freezeTimer_ <= 0.0f) guestAcc_ += dt;
    const bool up = held(Act::UP) || (testHold_ & 4);
    if (up && !gateUp_) guestUp_ = true;
    gateUp_ = up;
    while (guestAcc_ >= kGuestTick && guest_.on) {
        guestAcc_ -= kGuestTick;
        int row = joPlayerRow();
        for (const auto& s : guest_.solids) if (s.obj == guestRide_) row = s.y - s.hh - 1;     // what carries her has to feel her exactly on top
        const Guest::Player p = { joPlayerCol(), row, player_.facingRight, player_.crouching, !player_.dying, guestUp_, !player_.onGround };
        guestUp_ = false;
        // the original sees 80 columns; on a wide picture its window lies in the middle of ours, and who lives beyond it waits
        const int sx = std::max(0, (int)std::lround((camX_ + (curViewW() - 640) * 0.5f) / 8.0f)), sy = std::max(0, (int)std::lround(camY_));
        std::vector<Guest::Blow> blows{ guestBlow_ };
        if (!guestBlow_.live) blows.clear();
        static const char* beat = std::getenv("RUSTY_GUEST_BEAT");                 // test: everything in the view is struck, every other tick
        static int beats = 0;
        if (beat && ++beats > std::atoi(beat) && beats % 2) blows.push_back({ true, sx * 8, sy, 640, 192, 4 });
        const int whip = beat ? 0 : (int)blows.size();
        for (const auto& pr : projectiles_)                                      // the stars of her magic (TM 0x30CF: 12 each)
            if (pr.alive && pr.fromPlayer && pr.kind == 3 && blows.size() < 9) blows.push_back({ true, (int)pr.x - 32, (int)pr.y - 32, 64, 32, 12 });
        int thrown[9]; std::fill_n(thrown, 9, -1);
        for (size_t i = 0; i < projectiles_.size() && blows.size() < 9; ++i) {    // her holy water and her cross: a blow every fifth tick, as strong as a lash
            const auto& pr = projectiles_[i];
            if (!pr.alive || !pr.fromPlayer || (pr.kind != 1 && pr.kind != 2) || (int)(pr.age / kGuestTick) % 5) continue;
            thrown[blows.size()] = (int)i;
            if (pr.burning) blows.push_back({ true, (int)pr.x - 20, (int)pr.y - 30, 40, 30, 4 }); else blows.push_back({ true, (int)pr.x - 20, (int)pr.y - 14, 40, 28, 4 });
        }
        const int spell = (int)blows.size();
        girlMagicBlows(blows);
        const int spear = fairy_.on && fairy_.state == 1 && blows.size() < 9 ? (int)blows.size() : -1;
        if (spear >= 0) blows.push_back({ true, (int)fairy_.x - 24, (int)fairy_.y - 16, 56, 17, 5 });
        const int clock = (int)std::lround(stageTimer_ * 14.1f);
        g.time = clock; g.lives = std::clamp(player_.lives, 0, 99); g.score = player_.score / 100;
        if (rustyHere()) { g.mp = std::clamp(player_.hearts, 0, g.mpMax); g.bomb = 0; }      // her weapons and her owl draw on the same store
        const int keys = g.keys, loot = g.loot, had = g.bomb;
        const std::string tune = guest_.tune;
        guest_.tick(p, blows, sx, sy);
        if (guest_.tune != tune && std::getenv("RUSTY_LOG_HURT")) std::printf("[Guest] tune '%s'\n", guest_.tune.c_str());
        if (guest_.tune != tune && !guest_.won) audio_.changeTrack(guestTrack(), guest_.tune == "-" ? 1.0f : 0.0f);
        if (static const bool tr = std::getenv("RUSTY_LOG_TICK") != nullptr; tr) for (const auto& s : guest_.solids) std::printf("[tick] %d %02x %d %d act %02x.%02x layer %d solid %d/%d hp %d ride %d\n", s.obj, s.kind, s.x, s.y - s.hh, guest_.raw(s.obj, 0x10), guest_.raw(s.obj, 0x11), guest_.raw(s.obj, 1), guest_.raw(s.obj, 0), guest_.raw(s.obj, 0x19), guest_.raw(s.obj, 3), guestRide_);   // test: where the program puts them
        if (static const bool tr = std::getenv("RUSTY_LOG_TICK") != nullptr; tr) for (const auto& q : guest_.now) if (!q.part) std::printf("[tick] %d %02x %d %d\n", 100 + q.obj, q.kind, q.ox, q.oy);
        if (rustyHere()) { if (g.bomb) rustyFinds(g.bomb); }
        else { if (g.bomb) g.bombs |= 1 << g.bomb; if (g.bomb != had && g.bomb) bombToast(); }
        for (int i = 0; i < 9; ++i) if (thrown[i] >= 0 && guest_.landed >> i & 1) {
            auto& pr = projectiles_[(size_t)thrown[i]];
            if (pr.kind == 1 && !pr.burning) { pr.burning = true; pr.vx = pr.vy = 0.0f; pr.life = 0.95f; }
        }
        guestBlow_ = {};
        fairyTick(spear >= 0 && (guest_.landed >> spear & 1));
        if (rustyHere()) player_.hearts = g.mp;
        if (girl() && girl()->magic == 0) for (int i = 0; i < 7; ++i) if (spell + i < 9 && guest_.landed >> (spell + i) & 1) magicFall_[i].live = false;
        if (whip && (guest_.landed & 1)) player_.whipHitDealt = true;            // (the sound of it is the program's own)
        player_.maxHp = g.lifeMax; player_.hp = player_.dying ? player_.hp : g.life;
        player_.lives = g.lives; player_.score = g.score * 100;
        if (g.time != clock) stageTimer_ = g.time / 14.1f;                       // an hourglass
        guestCells();
        if (guest_.quake) shakeTimer_ = std::max(shakeTimer_, guest_.quake * kGuestTick);      // TM 0x6DCF
        if (g.loot != loot && std::getenv("RUSTY_LOG_HURT")) std::printf("[Guest] treasure of land %d, keys %d, hearts %d, MP %d\n", guest_.land, g.keys, g.lifeMax, g.mpMax);
        if (g.keys > keys) showToast(lang_ == Lang::PL ? "NOWE KRAINY STOJĄ OTWOREM!" : "NEW LANDS ARE OPEN!");
        for (int n : guest_.sounds) audio_.playOther(n);
        guest_.sounds.clear();
        if (guest_.way.go) { guestGoes(); return; }
        if (guest_.won && !player_.dying) {                                      // TM 0x423
            guestWon_ = true;
            if (std::getenv("RUSTY_LOG_HURT")) std::printf("[Guest] stage won on map %d\n", currentStage_);
            player_.hearts = g.mp;                                               // (the count of the end of a round takes them from there)
            player_.vx = player_.vy = 0.0f; player_.whipTimer = 0.0f; player_.swinging = false; player_.crouching = false; player_.onLadder = false;
            player_.y = findFloorY(player_.x, std::max(0.0f, player_.y - 24.0f)); player_.onGround = true;
            projectiles_.clear();
            startClearTally();
            audio_.playTrack(clearTrack());
            return;
        }
        static const char* hang = std::getenv("RUSTY_GUEST_RING");                 // test: "x,y", a ring there that the next blow catches
        if (hang && guestBlow_.live && std::sscanf(hang, "%d,%d", &guest_.ringX, &guest_.ringY) == 2) guest_.ring = true;
        if (guest_.ring) { if ((!girl() || girl()->rings) && !player_.swinging && player_.swingCooldown <= 0.0f && !player_.dying) attachWhipRing((float)guest_.ringX, (float)guest_.ringY); guest_.ring = false; }
        if (guest_.thrown) {                                                     // TM 0x46A0: a jump nobody pressed
            guest_.thrown = false;
            if (!player_.dying && !player_.swinging) {
                springBoost_ = guestSpring(); player_.onGround = true; player_.crouching = false;
                actionJump();
                if (guest_.throwX && !origPhysics_) { player_.facingRight = guest_.throwX > 0; player_.vx = (float)guest_.throwX * 2.0f * 8.0f / kGuestTick; }
            }
        }
    }
    moveGuestSolids();
    if (player_.dying) return;
    const SDL_Rect me = getPlayerHitbox();
    for (const auto& b : guest_.bodies)
        if (rectOverlap(me, SDL_Rect{ b.x, b.y, b.w, b.h })) { damagePlayer(b.dmg, player_.x < (float)(b.x + b.w / 2) ? -1.0f : 1.0f); break; }
}

// What the programs wrote into their map goes into ours: what one can climb, stand on and see.
void Game::guestCells() {
    StageMap& m = assets_.bg1Map;
    for (const auto& c : guest_.cells) {
        if (c.at < 0 || c.at >= (int)m.tiles.size() || c.at >= (int)m.flags.size()) continue;
        if (static const bool log = std::getenv("RUSTY_LOG_GUEST") != nullptr; log) std::printf("[guest] cell %d,%d: %02x/%02x -> %02x/%02x\n", c.at % m.width, c.at / m.width, m.tiles[c.at], m.flags[c.at], c.tile, c.flag);
        if (m.tiles[c.at] != c.tile && c.at < (int)assets_.bg1SkyMask.size()) {
            uint16_t sky = 0;                          // the sky in it is that of the same picture elsewhere
            for (size_t i = 0; i < assets_.pristineMap_.tiles.size() && i < assets_.pristineSky_.size(); ++i) if (assets_.pristineMap_.tiles[i] == c.tile && assets_.pristineSky_[i]) { sky = assets_.pristineSky_[i]; break; }
            assets_.bg1SkyMask[c.at] = sky;
        }
        m.tiles[c.at] = c.tile; m.flags[c.at] = c.flag;
    }
    guest_.cells.clear();
}

int Game::guestMap(int stage, int phase) const {
    for (int n = 1; n < 100; ++n) {
        const std::string l = gamedir::line("map" + std::to_string(n));
        int s = 0, p = 0;
        if (l.empty()) return 0;
        if (std::sscanf(l.c_str(), "%d,%d", &s, &p) == 2 && s == stage && p == phase) return 100 + n;
    }
    return 0;
}

void Game::guestGoes() {
    const Guest::Way w = guest_.way;
    guest_.way.go = false;
    const int map = guestMap(guest_.stage, w.phase);
    if (!map || submapFade_.phase) return;
    if (std::getenv("RUSTY_LOG_HURT")) std::printf("[Guest] goes to map %d at %d,%d view %d,%d\n", map, w.x, w.y, w.camX, w.camY);
    submapFade_.phase = 1; submapFade_.t = 0.0f; submapFade_.dst = map; submapFade_.keepHp = player_.hp; submapFade_.white = false;
    submapFade_.gate = MapGate{ 0, 0, 0, 0, false, map, (float)w.x, (float)w.y, (float)w.camX, (float)w.camY };
}

// The stage is won: the count of time, MP and hearts (TM 0x5BF8), then the next one.
void Game::updateGuestWon(float dt) {
    guestWonT_ += dt; guestWonAcc_ += dt;
    updateParticles(dt);
    while (guestWonAcc_ >= 1.0f / 14.1f) {
        guestWonAcc_ -= 1.0f / 14.1f;
        const bool over = clearTallyTick();
        guest_.purse.mp = player_.hearts; guest_.purse.life = player_.hp;
        if (!over) continue;
        guest_.purse.done |= 1 << guest_.land;                                   // TM 0x5C9C
        if (guest_.land == 0) { if (!startShow("ED")) { state_ = GameState::TITLE; syncMusic(); } return; }          // the castle is the last
        landPick_ = likelyLand();
        readyLand();
        saveGameToSlot(0);                                                       // who leaves now goes on from the next land
        chooseHeroine();
        return;
    }
}

// The view a script holds (STORYn, calls 9 and 32): the original moves it there by a column and a line a tick.
void Game::holdGuestView(float dt) {
    if (!guest_.on) return;
    const float side = (curViewW() - 640) * 0.5f, lastX = (float)(assets_.bg1Map.width * TILE_W - curViewW()), lastY = (float)(assets_.bg1Map.height * TILE_H - VIEW_H);
    const int x = guest_.lockX(), y = guest_.lockY();
    auto hold = [&](float& cam, float& was, float to, float speed) {
        cam = camSnap_ || was < 0.0f ? to : was + std::clamp(to - was, -speed * dt, speed * dt);
        was = cam;
    };
    if (x >= 0) hold(camX_, guestCamX_, std::clamp((float)x - side, 0.0f, std::max(0.0f, lastX)), 8.0f / kGuestTick); else guestCamX_ = -1.0f;
    if (y >= 0) hold(camY_, guestCamY_, std::clamp((float)y + 192.0f - VIEW_H, 0.0f, std::max(0.0f, lastY)), 1.0f / kGuestTick); else guestCamY_ = -1.0f;
}

// The bombs of TM 0x3BEC, each for its MP. Rusty as a guest has her own ring of stars for the first.
void Game::guestBomb() {
    Guest::Purse& g = guest_.purse;
    const bool pl = lang_ == Lang::PL;
    const int cost = guestBombCost();
    const char* no = g.bomb == 0 ? (pl ? "BRAK BOMBY!" : "NO BOMB!") : g.mp < cost ? (pl ? "ZA MAŁO MP!" : "NOT ENOUGH MP!") : nullptr;
    if (player_.dying || player_.subCooldown > 0.0f || (cost == 0 && g.bomb) || (g.bomb == 2 && player_.shieldTimer > 0.0f) || (g.bomb == 3 && freezeTimer_ > 0.0f)) return;
    if (no) { audio_.playSfx(SfxId::MENU_MOVE); showToast(no); return; }
    g.mp -= cost;
    if (girl()) { static const int kSays[5] = { 0, 0, 1, 2, 1 }; audio_.playOther(0x100 + g.girl * 4 + kSays[std::clamp(g.bomb, 0, 4)]); }   // TM 0x3C3A, 0x3C02, 0x3D9B
    player_.subCooldown = 0.35f;
    if (g.bomb == 1) {
        player_.subCooldown = 0x17 * kGuestTick;
        if (castGirlMagic()) return;
        for (auto& old : projectiles_) if (old.fromPlayer && old.kind == 3) old.alive = false;
        for (int i = 0; i < 8; ++i) {
            Projectile pr; pr.fromPlayer = true; pr.kind = 3; pr.subParam = i;
            pr.x = player_.x; pr.y = player_.y - 10.0f; pr.life = 51.0f / 14.1f;
            projectiles_.push_back(pr);
        }
    } else if (g.bomb == 2) {
        player_.shieldTimer = player_.shieldLen = 0xc8 * kGuestTick;
        player_.shieldTickAcc = 0.0f;
        for (auto& s : player_.shieldHist) s = Player::ShieldGhost{};
    } else freezeTimer_ = 0x64 * kGuestTick;
}
// Rusty finds weapons of her own where the girls find bombs: for the magic one holy water, then the cross, then the Mind Slasher (on the PC-98
// level, which has the weapons of 1993 alone, the last at once), for the others the Shadow Dance, Time Slow and the owl. What she has
// already makes her whip stronger.
SubWeapon Game::rustyNext() const {
    if (difficulty_ != 2) for (SubWeapon w : { SubWeapon::FIRE, SubWeapon::CROSS }) if (!(player_.unlockedSubs >> (int)w & 1)) return w;
    return SubWeapon::STAR_RING;
}
void Game::rustyFinds(int bomb) {
    const bool pl = lang_ == Lang::PL;
    const SubWeapon w = bomb == 1 ? rustyNext() : bomb == 2 ? SubWeapon::SHIELD : SubWeapon::STOPWATCH;
    guest_.purse.bomb = 0;
    const bool owl = bomb == 4;
    if (owl ? player_.hasOwl : player_.unlockedSubs >> (int)w & 1) {
        if (!owl) player_.sub = w;
        if (player_.whipLevel < 3) {
            ++player_.whipLevel;
            showToast(player_.whipLevel == 2 ? (pl ? "SREBRNY ŁAŃCUCH (LV2)!" : "SILVER CHAIN (LV2)!") : (pl ? "OGNISTY BICZ (LV3)!" : "FLAME WHIP (LV3)!"));
        } else {
            guest_.purse.mp = std::min(guest_.purse.mpMax, guest_.purse.mp + 10);
            showToast(pl ? "MP +10!" : "+10 MP!");
        }
        return;
    }
    if (owl) { player_.hasOwl = true; showToast(pl ? "SOWA HUKUŚ!" : "CHAPPY THE OWL!"); return; }
    if (difficulty_ == 2) player_.unlockedSubs = 0;
    player_.unlockedSubs |= 1u << (int)w;
    player_.sub = w;
    const char* name = w == SubWeapon::FIRE ? (pl ? "ZDOBYTO: WODĘ ŚWIĘCONĄ!" : "GOT: HOLY WATER!") : w == SubWeapon::CROSS ? (pl ? "ZDOBYTO: KRZYŻ!" : "GOT: CROSS!")
        : w == SubWeapon::STAR_RING ? (pl ? "ZDOBYTO: MYŚLOSIECZ!" : "GOT: MIND SLASHER!") : w == SubWeapon::SHIELD ? (pl ? "ZDOBYTO: TANIEC CIENI!" : "GOT: SHADOW DANCE!")
        : (pl ? "ZDOBYTO: KLEPSYDRĘ ZWŁOKI!" : "GOT: TIME SLOW!");
    showToast(std::string(name) + actHint(Act::SUB));
}

// 1994 gives one bomb at a time and takes it with every life and stage. Except on the PC-98 level she keeps what she has found, as Rusty her weapons.
void Game::dropBombs() { if (difficulty_ == 2) guest_.purse.bomb = guest_.purse.bombs = 0; }
void Game::nextBomb() {
    Guest::Purse& g = guest_.purse;
    if (difficulty_ == 2) g.bombs = g.bomb ? 1 << g.bomb : 0;
    if (!g.bombs) { audio_.playSfx(SfxId::MENU_MOVE); showToast(lang_ == Lang::PL ? "BRAK BOMBY!" : "NO BOMB!"); return; }
    for (int k = 1; k <= 4; ++k) if (const int n = (g.bomb + k - 1) % 4 + 1; g.bombs >> n & 1) { g.bomb = n; break; }
    audio_.playSfx(SfxId::MENU_MOVE);
    bombToast();
}
void Game::bombToast() {
    const int n = std::clamp(guest_.purse.bomb, 0, 4);
    static const char* kPl[5] = { "", "MAGIA", "NIETYKALNOŚĆ", "STOP CZASU", "WRÓŻKA Z WŁÓCZNIĄ" };
    static const char* kEn[5] = { "", "MAGIC", "NOTHING HURTS HER", "TIME STANDS STILL", "FAIRY WITH A SPEAR" };
    const int cost = guestBombCost();
    showToast(std::string(lang_ == Lang::PL ? "BOMBA: " : "BOMB: ") + (lang_ == Lang::PL ? kPl : kEn)[n] + (cost ? " (" + std::to_string(cost) + " MP)" : ""));
}
int Game::guestBombCost() const { static const int kMp[5] = { 0, 5, 10, 5, 0 }; return kMp[std::clamp(guest_.purse.bomb, 0, 4)]; }

// The bar of Totsugeki! Mix in the place and manner of the West one: what the line under the picture of 1994 told, on top.
void Game::renderGuestHud() {
    const int vw = curViewW(), hx = (vw - SCREEN_W) / 2;
    const Guest::Purse& g = guest_.purse;
    const bool pl = lang_ == Lang::PL, west = westernMode_;
    auto fill = [&](int x, int y, int w, int h, SDL_Color c) { SDL_SetRenderDrawColor(r_, c.r, c.g, c.b, 255); const SDL_Rect q{ x, y, w, h }; SDL_RenderFillRect(r_, &q); };
    auto text = [&](const std::string& s, int x, int y, SDL_Color c) { assets_.font.drawText(r_, s.c_str(), hx + x, y, c, 1, false); };
    const SDL_Color word{ 245, 216, 148, 255 }, value{ 245, 240, 228, 255 }, dark = west ? SDL_Color{ 12, 8, 22, 255 } : SDL_Color{ 0, 0, 0, 255 };
    fill(0, 0, vw, HUD_H, dark);
    fill(0, HUD_H - 2, vw, 1, west ? SDL_Color{ 188, 144, 66, 255 } : SDL_Color{ 238, 170, 0, 255 });
    fill(0, HUD_H - 1, vw, 1, west ? SDL_Color{ 112, 24, 40, 255 } : SDL_Color{ 34, 68, 204, 255 });
    char b[48];
    // hearts: full ones in the red of the game, the lost ones dark
    static const char* const kHeart[13] = { "..ooo...ooo..", ".orrro.orrro.", "orwwrrorrrrro", "orwrrrrrrrrdo", "orrrrrrrrrrdo", "orrrrrrrrrrdo", ".orrrrrrrrdo.", "..orrrrrrdo..", "...orrrrdo...",
                                            "....orrdo....", ".....odo.....", "......o......", "............." };
    text(pl ? "ŻYCIE" : "LIFE", 12, 8, word);
    const int apart = std::min(18, 136 / std::max(1, g.lifeMax));                // nine still end before the box
    for (int i = 0; i < g.lifeMax; ++i) {
        const bool on = i < player_.hp;
        for (int y = 0; y < 13; ++y) for (int x = 0; x < 13; ++x) {
            const char c = kHeart[y][x];
            if (c == '.') continue;
            fill(hx + 60 + i * apart + x, 7 + y, 1, 1, c == 'o' ? (on ? SDL_Color{ 85, 0, 34, 255 } : SDL_Color{ 68, 51, 68, 255 }) : !on ? SDL_Color{ 34, 17, 34, 255 }
                 : c == 'w' ? SDL_Color{ 255, 204, 221, 255 } : c == 'd' ? SDL_Color{ 187, 17, 68, 255 } : SDL_Color{ 238, 51, 102, 255 });
        }
    }
    text("BOSS", 12, 28, { 212, 178, 242, 255 });
    const int boss = guest_.bossFull ? (guest_.bossLife * 16 + guest_.bossFull - 1) / guest_.bossFull : 0;
    for (int i = 0; i < 16; ++i) fill(hx + 60 + i * 7, 31, 5, 10, i < boss ? SDL_Color{ 218, 168, 52, 255 } : SDL_Color{ 44, 34, 62, 255 });
    // the bomb in its box, dimmed while there is not enough MP for it
    fill(hx + 200, 5, 46, 36, west ? SDL_Color{ 214, 56, 68, 255 } : SDL_Color{ 238, 170, 0, 255 });
    fill(hx + 201, 6, 44, 34, west ? SDL_Color{ 24, 12, 30, 255 } : SDL_Color{ 17, 17, 51, 255 });
    static const int kCel[5] = { -1, 0x0d, 0x10, 0x12, 0x11 };                    // the picture of the item that gives it, sheet PAGE2
    const SpriteBank& items = assets_.actors[2];
    if (rustyHere()) {                                                           // her own weapon, and which of them she has
        struct Look { bool& w; bool was; ~Look() { w = was; } } look{ westernMode_, westernMode_ };
        westernMode_ = true;
        const int n = (int)player_.sub;
        if (player_.sub != SubWeapon::NONE) {
            const int col = player_.sub == SubWeapon::FIRE ? 4 : player_.sub == SubWeapon::CROSS ? 5 : player_.sub == SubWeapon::STAR_RING ? 0 : player_.sub == SubWeapon::SHIELD ? 1 : 2;
            if (assets_.hudIcons) {
                const SDL_Rect src{ col * 32, 64, 32, 32 }, dst{ hx + 207, 4, 32, 32 };
                SDL_SetTextureAlphaMod(assets_.hudIcons, player_.hearts >= subCost() ? 255 : 110);
                SDL_RenderCopy(r_, assets_.hudIcons, &src, &dst);
                SDL_SetTextureAlphaMod(assets_.hudIcons, 255);
            } else rustyItem(player_.sub, hx + 223.0f, 20.0f);
        }
        if (player_.unlockedSubs) for (int i = 1; i <= 5; ++i)
            fill(hx + 203 + (i - 1) * 9, 36, 5, 3, i == n ? SDL_Color{ 255, 238, 170, 255 } : player_.unlockedSubs >> i & 1 ? SDL_Color{ 204, 119, 34, 255 } : SDL_Color{ 51, 51, 85, 255 });
    } else if (const int f = kCel[std::clamp(g.bomb, 0, 4)]; f >= 0 && f < (int)items.frames.size()) {
        const SpriteRect& s = items.frames[f];
        items.draw(r_, west, f, hx + 223 - s.w / 2, 23 - s.h / 2, false, 255, 255, 255, g.mp >= guestBombCost() ? 255 : 110);
    }
    if (g.bombs && girl()) for (int i = 1; i <= 4; ++i)                                    // which of the four she has; the one in her hand is the bright one
        fill(hx + 207 + (i - 1) * 9, 35, 5, 3, i == g.bomb ? SDL_Color{ 255, 238, 170, 255 } : g.bombs >> i & 1 ? SDL_Color{ 204, 119, 34, 255 } : SDL_Color{ 51, 51, 85, 255 });
    text("MP", 258, 8, word);
    std::snprintf(b, sizeof(b), "%02d/%02d", g.mp, g.mpMax);
    text(b, 284, 8, value);
    const int full = 100, have = g.mpMax ? g.mp * full / g.mpMax : 0;
    fill(hx + 258, 30, full + 2, 9, west ? SDL_Color{ 92, 72, 120, 255 } : SDL_Color{ 85, 85, 136, 255 });
    fill(hx + 259, 31, full, 7, { 24, 16, 48, 255 });
    fill(hx + 259, 31, have, 7, { 51, 102, 221, 255 }); fill(hx + 259, 32, have, 2, { 136, 187, 255, 255 });
    std::snprintf(b, sizeof(b), "%07d", player_.score);
    text(pl ? "WYNIK" : "SCORE", 384, 8, word); text(b, 432, 8, value);
    text(pl ? "POZOSTAŁO" : "LIVES", 384, 26, word);
    if (difficulty_ == 2) { std::snprintf(b, sizeof(b), "%d", player_.lives); text(b, pl ? 462 : 432, 26, value); }
    else renderEndless(hx + (pl ? 462 : 432), 30);
    const int ticks = std::max(0, (int)(stageTimer_ * 14.1f));
    std::snprintf(b, sizeof(b), "%03d", ticks ? (ticks >> 4) + 1 : 0);
    text(pl ? "CZAS" : "TIME", 522, 8, word); text(b, 566, 8, ticks > 0x320 || ((int)(globalTime_ * 4.0f) & 1) ? value : SDL_Color{ 255, 102, 85, 255 });
    text((pl ? "STREFA " : "AREA ") + EntityRegistry::mapLabel(currentStage_), 522, 26, { 255, 210, 108, 255 });
}

// A spring of TM.EXE takes her so many lines up as it did there: 11 + bonus in the first tick, one more in the next two while the key is
// held, then two less in each. Our own jump is 96 lines; the answer is in the units of Rusty's springs (speed 13 + bonus for 13).
int Game::guestSpring() const {
    if (!guest_.on || !guest_.spring) return 0;
    const int v = 11 + guest_.spring;
    const float high = 2.0f * v + 1.0f + (v + 2) + (v & 1 ? (v + 1) * (v + 1) / 4 : v * (v + 2) / 4);
    return std::max(0, (int)std::lround(13.0f * (std::sqrt(high / 96.0f) - 1.0f)));
}

// What one can stand on goes as smoothly as its picture, and whoever stands on it goes along
void Game::moveGuestSolids() {
    const float a = std::clamp(guestAcc_ / kGuestTick, 0.0f, 1.0f);
    std::vector<GuestSolid> next;
    for (const auto& n : guest_.solids) {
        float dx, dy, h = (float)n.hh;
        guest_.shift(n.obj, n.kind, a, dx, dy);
        const float x = n.x + dx, y = n.y + dy;
        for (const auto& q : guest_.solidWas) if (q.obj == n.obj && q.kind == n.kind) h = q.hh + (n.hh - q.hh) * a;
        next.push_back({ n.obj, x, y, (float)n.hw, h, n.hh <= 16 });
    }
    if (guestRide_ >= 0 && player_.onGround && !player_.dying) {
        const auto by = [&](const GuestSolid& s) { return s.obj == guestRide_; };
        const auto was = std::find_if(guestSolids_.begin(), guestSolids_.end(), by), is = std::find_if(next.begin(), next.end(), by);
        if (was != guestSolids_.end() && is != next.end()) {
            const float dx = is->x - was->x, top = is->y - is->h;
            guestSolids_ = next;                                                // the walls are where they are now
            if (!isWorldSolid(player_.x + dx + (dx >= 0.0f ? 10.0f : -10.0f), player_.y - 18.0f)) player_.x += dx;
            const float head = top - (player_.crouching ? 24.0f : 38.0f);
            if (top >= player_.y || (!isWorldSolid(player_.x - 8.0f, head) && !isWorldSolid(player_.x + 8.0f, head))) player_.y = top;
        }
    }
    guestSolids_ = std::move(next);
    static const bool log = std::getenv("RUSTY_LOG_SOLID") != nullptr;
    if (log) for (const auto& s : guestSolids_) std::printf("[solid] %d x %.1f top %.1f w %.0f h %.0f%s, she %.1f,%.1f\n", s.obj, s.x, s.y - s.h, s.hw, s.h, s.obj == guestRide_ ? " RIDE" : "", player_.x, player_.y);
}

// layers as in the original: 5 over the player, 3 over everything, the rest behind her
void Game::renderGuest(int pass) {
    if (!guest_.on) return;
    const float a = std::clamp(guestAcc_ / kGuestTick, 0.0f, 1.0f);
    static const bool log = std::getenv("RUSTY_LOG_GUEST") != nullptr;                    // test: every piece that is drawn
    if (log && pass == 0) for (const auto& p : guest_.now) std::printf("[guest] kind %02x sheet %d cel %d at %d,%d layer %d\n", p.kind, p.bank, p.frame, p.x, p.y, p.layer);
    drawPieces(guest_, assets_.actors, 2, 6, a, pass, viewX_, viewY_ - HUD_H);
}

// where a piece is between two ticks
void Game::piecePlace(const Guest& who, const Guest::Piece& p, float a, float& x, float& y) {
    x = (float)p.x; y = (float)p.y;
    // A piece goes with its object; a jump is no movement. By itself it goes only when it is surely the same one: the puffs of a cloud
    // come in another order each tick, and taken for each other they flew all over the place.
    const Guest::Piece* old = nullptr;
    for (const auto& q : who.was) if (q.obj == p.obj && q.kind == p.kind) { if (!old) old = &q; if (q.part == p.part) { old = &q; break; } }
    float sx, sy;
    who.shift(p.obj, p.kind, a, sx, sy);
    if (p.stillX) sx = 0.0f;
    if (p.stillY) sy = 0.0f;
    x += sx; y += sy;
    if (old && old->part == p.part && old->frame == p.frame) {             // and what the piece does within it
        const int mx = (p.x - p.ox) - (old->x - old->ox), my = (p.y - p.oy) - (old->y - old->oy);
        if (std::abs(mx) <= 12 && std::abs(my) <= 12) { if (!p.stillX) x -= mx * (1.0f - a); if (!p.stillY) y -= my * (1.0f - a); }
    }
}

// the picture of one of her weapons; NONE: the feather of the owl
void Game::rustyItem(SubWeapon w, float cx, float cy) {
    struct Look { bool& w; bool was; ~Look() { w = was; } } look{ westernMode_, westernMode_ };
    westernMode_ = true;
    float k = 1.0f;
    const int kind = w == SubWeapon::FIRE ? 21 : w == SubWeapon::CROSS ? 20 : w == SubWeapon::STAR_RING ? 4 : w == SubWeapon::SHIELD ? 3 : w == SubWeapon::STOPWATCH ? 5 : 11;
    drawItem(pickupFrame(kind, k), cx, cy, 1.0f, 1.0f, 0.0);
}

void Game::drawPieces(const Guest& who, const SpriteBank* banks, int from, int to, float a, int pass, int vx, int vy, bool words) {
    static const bool log = std::getenv("RUSTY_LOG_DRAW") != nullptr;
    for (const auto& p : who.now) {
        if ((p.layer == 3 || p.layer == 5 ? p.layer : 0) != pass || p.bank < from || p.bank >= to || (words && isLetter(p))) continue;
        const SpriteBank& b = banks[p.bank];
        if (p.frame >= (int)b.frames.size()) continue;
        float x, y;
        piecePlace(who, p, a, x, y);
        if (&who == &guest_ && p.obj == guestRide_) { x += guestHoldX_; y += guestHoldY_; }
        if (log) std::printf("[piece] %d part %d at %ld,%ld\n", p.obj, p.part, std::lround(x) - vx, std::lround(y) - vy);
        const SpriteRect& s = b.frames[p.frame];
        if (&who == &guest_ && p.bank == 2 && rustyHere() && (p.frame == 0x0d || (p.frame >= 0x10 && p.frame <= 0x12))) {      // for her there lies a weapon of hers
            const SubWeapon w = p.frame == 0x0d ? rustyNext() : p.frame == 0x10 ? SubWeapon::SHIELD : p.frame == 0x12 ? SubWeapon::STOPWATCH : SubWeapon::NONE;
            rustyItem(w, (float)(std::lround(x) - vx), (float)(std::lround(y) - vy) - s.h * 0.5f);
            continue;
        }
        const int dx = (int)std::lround(x) - vx - s.ax, dy = (int)std::lround(y) - vy - s.h;
        const uint8_t* lit = p.flash == 15 ? hitColour(5) : p.flash ? hitColour(4) : nullptr;
        if (lit) b.drawSilhouette(r_, westernMode_, p.frame, dx, dy, lit[0], lit[1], lit[2]); else b.draw(r_, westernMode_, p.frame, dx, dy);
    }
}
