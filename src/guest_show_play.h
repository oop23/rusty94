// The scenes of guest_show.h. (part of game.cpp)
namespace {
constexpr float kShowTick = 5.0f / 56.4f;              // TM 0x173: five pictures of the screen, slower than the game
}

bool Game::startShow(const std::string& name) {
    if (gamedir::line("scripts") != "totsugeki" || twoScreens()) return false;
    scene94_.purse.girl = guest_.purse.girl;
    if (!scene94_.openShow(assetDir_, name)) return false;
    if (showTalk_.empty()) {
        std::ifstream f(gamedir::at(assetDir_ + "/prog/TALK.tsv"), std::ios::binary);
        for (std::string l; std::getline(f, l); ) {
            std::array<std::string, 8> c;
            size_t at = 0;
            for (auto& x : c) { const size_t t = l.find('\t', at); x = l.substr(at, t == std::string::npos ? t : t - at); if (t == std::string::npos) break; at = t + 1; }
            showTalk_[c[0]] = { c[1], { c[2], c[4], c[6] }, { c[3], c[5], c[7] } };
        }
    }
    showPlates_.clear(); showPlate_ = 0; showEnds_ = name == "ED";
    showAcc_ = showTextT_ = 0.0f; showDark_ = 1.0f; showFading_ = showLeaving_ = false; showPage_ = 0; showChars_ = 0.0f;
    state_ = GameState::SHOW;
    scene94_.tickShow();
    showArtNow();
    return true;
}

// what the script has asked for: tiles, sheets, a tune, sounds
void Game::showArtNow() {
    auto& s = scene94_.show;
    if (s.art != showArt_) {
        if (showTiles_) SDL_DestroyTexture(showTiles_);
        showTiles_ = assets_.loadPicture(r_, assetDir_ + "/orig/SHOW_" + s.art + ".rgba");
        showArt_ = s.art;
        for (auto& n : showSheets_) n.clear();         // the colours are those of the place
    }
    for (int i = 0; i < 4; ++i) {
        const std::string n = s.sheets[i].empty() ? "" : "SHOW_" + s.art + "_" + s.sheets[i];
        if (n == showSheets_[i]) continue;
        showSheets_[i] = n;
        showBanks_[i].destroy();
        if (!n.empty()) assets_.loadSheet(r_, showBanks_[i], assetDir_, n);
    }
    static const std::pair<const char*, TrackId> kTunes[] = { { "op1.m", TrackId::TITLE }, { "op2.m", TrackId::VISUAL1 }, { "clear.m", TrackId::STAGE_CLEAR }, { "ending1.m", TrackId::ENDING1 }, { "ending2.m", TrackId::ENDING2 } };
    if (!s.tune.empty()) { for (const auto& t : kTunes) if (s.tune == t.first) audio_.playTrack(t.second); }
    else if (s.quiet) audio_.fadeOutMusic(1.5f);
    s.tune.clear(); s.quiet = 0;
    for (int n : scene94_.sounds) audio_.playOther(n);
    scene94_.sounds.clear();
    if (s.fadeIn) { showFading_ = false; s.fadeIn = false; }
}

const Game::ShowLine* Game::showLine() const {
    if (scene94_.show.talk.empty()) return nullptr;
    char key[24];
    std::snprintf(key, sizeof key, "%s%04x.%d", scene94_.sceneName().c_str(), scene94_.show.talk[0].at, showPage_);
    const auto it = showTalk_.find(key);
    return it == showTalk_.end() ? nullptr : &it->second;
}

void Game::showKey(bool confirm, bool away) {
    if (showLeaving_) return;
    if (!showPlates_.empty()) { if (confirm || away) showPlateT_ = std::max(showPlateT_, 999.0f); return; }
    if (const ShowLine* t = showLine(); t && confirm) {      // the whole page, then the next one
        const int all = BitmapFont::utf8Length(t->text[(int)lang_]);
        if ((int)showChars_ < all) showChars_ = (float)all; else { ++showPage_; showChars_ = 0.0f; }
        showTextT_ = 0.0f;
        return;
    }
    if (confirm || away) { audio_.playSfx(SfxId::MENU_OK); audio_.fadeOutMusic(0.8f); showLeaving_ = true; }
}

void Game::leaveShow() {
    const bool end = scene94_.show.on && showEnds_;
    scene94_.drop();
    for (auto& w : showWords_) if (w.second) SDL_DestroyTexture(w.second);
    showWords_.clear();
    for (auto& b : showBanks_) b.destroy();
    for (auto& n : showSheets_) n.clear();
    if (end && showPlates_.empty()) {                  // TM 0x251: her wish, then those who made the game
        static const char* const kWish[3] = { "ED_3", "ED_1", "ED_2" };
        const int g = guest_.purse.girl;
        if (g >= 0 && g < 3) showPlates_.push_back(kWish[g]);
        for (int i = 1; i <= 10; ++i) { char n[16]; std::snprintf(n, sizeof n, "STAFF_%02d", i); showPlates_.push_back(n); }
        showPlate_ = 0; showPlateT_ = 0.0f; showDark_ = 1.0f; showFading_ = showLeaving_ = false;
        if (showTiles_) SDL_DestroyTexture(showTiles_);
        showArt_.clear();
        showPlate_ = (size_t)-1; plateNext();
        if (g < 0 || g > 2) audio_.playTrack(TrackId::ENDING2);
        return;
    }
    if (showTiles_) SDL_DestroyTexture(showTiles_);
    showTiles_ = nullptr; showArt_.clear(); showPlates_.clear();
    showEnds_ = false; showLeaving_ = false;
    dawn_ = pageDark();
    state_ = GameState::TITLE;
    syncMusic();
}

void Game::plateNext() {
    if (++showPlate_ >= showPlates_.size()) { leaveShow(); return; }
    if (showPlates_[showPlate_] == "STAFF_01") audio_.playTrack(TrackId::ENDING2);
    if (showTiles_) SDL_DestroyTexture(showTiles_);
    const std::string& n = showPlates_[showPlate_];
    showTiles_ = lang_ == Lang::JA ? nullptr : assets_.loadPicture(r_, assetDir_ + "/orig/" + n + "_" + std::to_string((int)lang_) + ".rgba");     // with our words, if it has any
    if (!showTiles_) showTiles_ = assets_.loadPicture(r_, assetDir_ + "/orig/" + n + ".rgba");
    showPlateT_ = 0.0f;
}

void Game::updateShow(float dt) {
    const bool dark = showLeaving_ || showFading_;
    showDark_ = std::clamp(showDark_ + (dark ? dt : -dt) * 2.0f, 0.0f, 1.0f);
    if (!showPlates_.empty()) {
        showPlateT_ += dt;
        const bool last = showPlate_ + 1 == showPlates_.size();
        const float stay = showPlates_[showPlate_][0] == 'E' ? 16.0f : last ? 1e9f : 1080.0f / 56.4f;      // TM 0x283, 0x380; "The end" waits for a key
        showFading_ = showPlateT_ >= stay || (last && showPlateT_ >= 999.0f);
        if (showFading_ && showDark_ >= 1.0f) { showFading_ = false; plateNext(); }
        return;
    }
    if (showLeaving_) { if (showDark_ >= 1.0f) leaveShow(); return; }
    if (showFading_) {
        if (showDark_ < 1.0f) return;
        scene94_.tickShow(); showArtNow(); showAcc_ = 0.0f;
        if (scene94_.show.over) { leaveShow(); return; }
        showFading_ = false;
        return;
    }
    if (!scene94_.show.talk.empty()) {
        const ShowLine* t = showLine();
        if (!t) { scene94_.show.talk.erase(scene94_.show.talk.begin()); showPage_ = 0; showChars_ = showTextT_ = 0.0f; if (scene94_.show.talk.empty()) scene94_.pictureShow(); return; }
        const std::string& s = t->text[(int)lang_];
        const int all = BitmapFont::utf8Length(s), was = (int)showChars_;
        if (was < all) { showChars_ += dt * 28.2f; letterSound(s, was, (int)showChars_); showTextT_ = 0.0f; }
        else if ((showTextT_ += dt) >= std::max(180.0f / 56.4f, 1.0f + 0.045f * all)) { ++showPage_; showChars_ = showTextT_ = 0.0f; }      // TM 0x7A89: 180 pictures
        return;
    }
    showAcc_ += dt;
    while (showAcc_ >= kShowTick) {
        showAcc_ -= kShowTick;
        if (scene94_.cutNext()) { showFading_ = true; showAcc_ = 0.0f; return; }
        scene94_.tickShow(); showArtNow();
        if (scene94_.show.over) { showLeaving_ = true; return; }
        if (!scene94_.show.talk.empty()) { showAcc_ = 0.0f; showPage_ = 0; showChars_ = showTextT_ = 0.0f; return; }
    }
}

void Game::renderShow() {
    SDL_SetRenderDrawColor(r_, 0, 0, 0, 255); SDL_RenderClear(r_);
    const SDL_Rect all{ 0, 0, SCREEN_W, SCREEN_H };
    if (!showPlates_.empty() && showPlate_ < showPlates_.size()) {
        if (showTiles_) SDL_RenderCopy(r_, showTiles_, nullptr, &all);
    }
    else if (scene94_.on && showTiles_) {
        const float a = !scene94_.show.talk.empty() ? 1.0f : std::clamp(showAcc_ / kShowTick, 0.0f, 1.0f);
        float cx, cy;
        scene94_.shift(Guest::VIEW, 1, a, cx, cy);
        const int vx = scene94_.viewX() + (int)std::lround(cx), vy = scene94_.viewY() + (int)std::lround(cy);
        const SDL_Rect area{ 0, 4, SCREEN_W, 192 };
        SDL_RenderSetScale(r_, 1.0f, 2.0f);
        SDL_RenderSetClipRect(r_, &area);
        auto tiles = [&](bool front) {
            for (int ty = vy / TILE_H; ty * TILE_H < vy + 192 && ty < scene94_.mapH(); ++ty)
                for (int tx = std::max(0, vx / TILE_W); tx * TILE_W < vx + SCREEN_W && tx < scene94_.mapW(); ++tx) {
                    if (((scene94_.flagAt(tx, ty) & 0x40) != 0) != front) { if (front) continue; }
                    const int t = scene94_.tileAt(tx, ty);
                    if (const int art = scene94_.tileArt[t & 255])                      // (sheet 5 lies second of the four)
                        if (const SpriteBank& b = showBanks_[art >> 8 & 3]; (art & 255) < (int)b.frames.size() && b.tex(westernMode_)) {
                            b.draw(r_, westernMode_, art & 255, tx * TILE_W - vx, 4 + ty * TILE_H - vy);
                            continue;
                        }
                    const SDL_Rect from{ t % 16 * TILE_W, t / 16 * TILE_H, TILE_W, TILE_H }, to{ tx * TILE_W - vx, 4 + ty * TILE_H - vy, TILE_W, TILE_H };
                    SDL_RenderCopy(r_, showTiles_, &from, &to);
                }
        };
        tiles(false);
        drawPieces(scene94_, showBanks_, 0, 4, a, 0, vx, vy - 4, true);
        drawPieces(scene94_, showBanks_, 0, 4, a, 5, vx, vy - 4, true);
        tiles(true);
        drawPieces(scene94_, showBanks_, 0, 4, a, 3, vx, vy - 4, true);
        drawShowWords(a, vx, vy - 4);
        SDL_RenderSetClipRect(r_, nullptr);
        SDL_RenderSetScale(r_, 1.0f, 1.0f);
        if (const ShowLine* l = showLine()) {
            DualTexture* face = l->face.empty() ? nullptr : assets_.getCutsceneTex(r_, assetDir_, "portraits/" + l->face);
            drawWords(0, HUD_H + 44, l->text[(int)lang_], l->name[(int)lang_], face, nullptr, 1, (int)showChars_);
        }
    }
    if (showDark_ > 0.0f) fadePalette(r_, nullptr, westernMode_, showDark_);
}

// The opening writes with single letters in English of its own ("THE PRESENTS"). Each line is read back from them; if the data has a picture
// of that line in the language of the player, that one stands in its place. All of them get a shadow.
void Game::drawShowWords(float a, int vx, int vy) {
    struct Ink { int y, x, frame, low; };      // by the lower edge: the letters of one line differ in height
    std::vector<Ink> ink;
    const SpriteBank& b = showBanks_[1];
    for (const auto& p : scene94_.now) if (isLetter(p) && p.frame < (int)b.frames.size()) {
        float x, y;
        piecePlace(scene94_, p, a, x, y);
        const SpriteRect& s = b.frames[p.frame];
        ink.push_back({ (int)std::lround(y) - vy - s.h, (int)std::lround(x) - vx - s.ax, p.frame, ((int)std::lround(y) - vy) / 2 });
    }
    std::sort(ink.begin(), ink.end(), [](const Ink& p, const Ink& q) { return p.low != q.low ? p.low < q.low : p.x < q.x; });
    static const SDL_Color kShade{ 16, 16, 68, 255 };
    for (size_t i = 0, k; i < ink.size(); i = k) {
        std::string word; int right = ink[i].x;
        for (k = i; k < ink.size() && ink[k].low == ink[i].low && (ink[k].frame < 32) == (ink[i].frame < 32) && (ink[i].frame != 32 || k == i); ++k) {
            const int f = ink[k].frame;
            word += f < 32 ? std::string(1, (char)('A' + f - 6)) : f == 32 ? "LOGO" : f == 33 ? "FIRM" : "";
            right = std::max(right, ink[k].x + b.frames[f].w);
        }
        SDL_Texture* art = nullptr;
        if (lang_ != Lang::JA && word != "LOGO") {
            const std::string name = "WORD_" + word + "_" + std::to_string((int)lang_);
            auto it = std::find_if(showWords_.begin(), showWords_.end(), [&](const auto& w) { return w.first == name; });
            if (it == showWords_.end()) { showWords_.push_back({ name, assets_.loadPicture(r_, assetDir_ + "/orig/" + name + ".rgba") }); it = showWords_.end() - 1; }
            art = it->second;
        }
        if (art) {
            int w = 0, h = 0; SDL_QueryTexture(art, nullptr, nullptr, &w, &h);
            const int x = std::clamp((ink[i].x + right - w) / 2, 4, std::max(4, SCREEN_W - w - 4)), y = ink[i].y - (word == "FIRM" ? 0 : 5);
            const SDL_Rect dark{ x + 3, y + 2, w, h }, to{ x, y, w, h };
            SDL_SetTextureColorMod(art, kShade.r, kShade.g, kShade.b); SDL_RenderCopy(r_, art, nullptr, &dark);
            SDL_SetTextureColorMod(art, 255, 255, 255); SDL_RenderCopy(r_, art, nullptr, &to);
            continue;
        }
        SDL_Texture* const sheet = b.tex(westernMode_);
        SDL_SetTextureColorMod(sheet, kShade.r, kShade.g, kShade.b);
        for (size_t n = i; n < k; ++n) b.draw(r_, westernMode_, ink[n].frame, ink[n].x + 3, ink[n].y + 2);
        SDL_SetTextureColorMod(sheet, 255, 255, 255);
        for (size_t n = i; n < k; ++n) b.draw(r_, westernMode_, ink[n].frame, ink[n].x, ink[n].y);
    }
}

SDL_Texture* Game::plate(const std::string& name) {
    if (plateOf_ != name) {
        if (plateArt_) SDL_DestroyTexture(plateArt_);
        plateArt_ = assets_.loadPicture(r_, assetDir_ + "/orig/PLATE_" + name + ".rgba");
        plateOf_ = name;
    }
    return plateArt_;
}

// TM 0x1893 and 0x1961, a step a tick: the letters come from far too wide, a triangle turns in behind them; they stand for 30 ticks, then the
// lines of the letters part from each other and the triangle goes to both sides in stripes. The steps are those of 1994, between them ours.
void Game::renderAreaPlate(int vw) {
    static const int kWide[16] = { 0x73, 0x65, 0x58, 0x4c, 0x41, 0x37, 0x2e, 0x26, 0x1f, 0x19, 0x13, 0x0e, 0x0a, 7, 5, 4 };
    static const int kApart[13] = { 0, 1, 2, 3, 5, 8, 12, 17, 23, 30, 38, 47, 57 };
    constexpr float kStay = 30.0f;
    const float t = areaT_;
    if (t < 0.0f || t >= 16.0f + kStay + 12.0f) return;
    SDL_Texture* art = plate(std::to_string(guest_.stage) + "_" + std::to_string((int)lang_));
    if (!art) return;
    const float in = std::min(t, 15.0f), out = std::max(0.0f, t - 16.0f - kStay);
    const int i = (int)in, o = std::min(11, (int)out);
    const float wide = (i >= 15 ? 4.0f : kWide[i] + (kWide[i + 1] - kWide[i]) * (in - i)) / 4.0f;
    const float apart = out >= 12.0f ? 57.0f : kApart[o] + (kApart[o + 1] - kApart[o]) * (out - o);
    const float mid = vw * 0.5f, top = HUD_H + 2.0f;
    // the triangle: three corners at 0, 80 and 160 of 240 steps of a turn
    const float size = std::max(1.0f, 16.0f - in), turn = 25.0f + 20.0f * in, part = 4.0f * out * (out + 1.0f);
    SDL_FPoint c[3];
    static const float kFar[3][2] = { { 250, 125 }, { 300, 150 }, { 100, 50 } };
    for (int k = 0; k < 3; ++k) {
        const float a = (turn + 80.0f * k) * 6.2831853f / 240.0f;
        c[k] = { mid + std::cos(a) * kFar[k][0] * size * 0.5f, 40.0f + std::sin(a) * kFar[k][1] * size * 0.5f };
    }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r_, 170, 204, 255, westernMode_ ? 208 : 255);
    const int lines = VIEW_H_FULL / 2;
    for (int y = 0; y < lines; ++y) {
        float lo = 1e9f, hi = -1e9f;
        for (int k = 0; k < 3; ++k) {
            const SDL_FPoint p = c[k], q = c[(k + 1) % 3];
            if ((p.y <= y) == (q.y <= y)) continue;
            const float x = p.x + (q.x - p.x) * (y - p.y) / (q.y - p.y);
            lo = std::min(lo, x); hi = std::max(hi, x);
        }
        if (hi <= lo) continue;
        const float by = part > 0.0f ? (y & 1 ? part : -part) : 0.0f;
        const float l = std::max(lo + by, 0.0f), h = std::min(hi + by, (float)vw);
        if (h <= l) continue;
        const SDL_FRect row{ std::floor(l), top + y * 2, std::ceil(h - l), 2 };
        SDL_RenderFillRectF(r_, &row);
    }
    for (int lay = 0; lay < 2; ++lay) for (int y = 0; y < 79; ++y) {      // first the shadow, then the letters; 24 lines down, the 43rd stays where it is
        if (!y) { const bool d = lay == 0; SDL_SetTextureColorMod(art, d ? 16 : 255, d ? 16 : 255, d ? 68 : 255); }
        const float at = (24 + y) * (apart + 1.0f) - 43.0f * apart + (lay ? 0.0f : 2.0f);
        if (at < 0.0f || at >= lines) continue;
        const SDL_Rect from{ 0, y, 640, 1 };
        const SDL_FRect to{ mid - (lay ? 320.0f : 317.0f) * wide, top + std::floor(at) * 2, 640.0f * wide, 2 };
        SDL_RenderCopyF(r_, art, &from, &to);
    }
}

void Game::renderWordPlate(const char* name, int vw, int line, int shade) {
    SDL_Texture* art = plate(std::string(name) + "_" + std::to_string((int)lang_));
    if (!art) return;
    const int x = (vw - 640) / 2;
    const SDL_Rect dark{ x + 4, line * 2 - 6, 640, 40 }, to{ x, line * 2 - 10, 640, 40 };
    SDL_SetTextureColorMod(art, (Uint8)(shade * 24 / 255), (Uint8)(shade * 32 / 255), (Uint8)(shade * 112 / 255)); SDL_RenderCopy(r_, art, nullptr, &dark);
    SDL_SetTextureColorMod(art, (Uint8)shade, (Uint8)shade, (Uint8)shade); SDL_RenderCopy(r_, art, nullptr, &to);
}

// DEBUG of another game: who plays, every screen there is, the treasures, what she needs on the way and the boss of this land.
void Game::addGuestDebug(MenuPage& pg) {
    const auto say = [this](const char* pl, const char* en) { return std::string(lang_ == Lang::PL ? pl : en); };
    MenuItem who;
    who.label = [say] { return say("BOHATERKA", "HEROINE"); };
    who.value = [this] {
        const std::string n = gamedir::word("girlname" + std::to_string(guest_.purse.girl), lang_ == Lang::PL, "");
        return n.empty() ? std::string("RUSTY") : n;
    };
    who.change = [this](int d) { guest_.purse.girl = (guest_.purse.girl + d + 4) % 4; if (menuOwner_ == GameState::PAUSED) loadGirl(); };
    pg.items.push_back(who);
    MenuItem sc;
    sc.label = [say] { return say("EKRAN", "SCREEN"); };
    sc.value = [this] {
        static const char* kPl[6] = { "INTRO", "WYBÓR BOHATERKI", "KRAINY: WSZYSTKIE", "KONIEC GRY", "ZAKOŃCZENIE", "NAPISY" };
        static const char* kEn[6] = { "OPENING", "CHOICE OF A HEROINE", "LANDS: ALL", "GAME OVER", "ENDING", "STAFF" };
        return std::string((lang_ == Lang::PL ? kPl : kEn)[guestScene_]);
    };
    sc.change = [this](int d) { guestScene_ = (guestScene_ + d + 6) % 6; };
    sc.activate = [this] {
        menu_.clear(); audio_.stopVoice(); carryFromRound_ = false;
        switch (guestScene_) {
            case 0: startShow("OP"); break;
            case 2: guest_.purse.keys = 2; guest_.purse.done = 0x3fe; [[fallthrough]];
            case 1: chooseHeroine(); landChoice_ = guestScene_ == 2; break;
            case 3: loadStage(selectedStage_ > 100 ? selectedStage_ : 101, false); areaT_ = -1.0f; overFrom_ = -1.0f; state_ = GameState::GAME_OVER; syncMusic(); break;
            default: if (startShow("ED") && guestScene_ == 5) { leaveShow(); if (showPlates_[0][0] == 'E') plateNext(); } break;      // past the hall and her wish
        }
    };
    pg.items.push_back(sc);
    MenuItem loot;
    loot.label = [say] { return say("WSZYSTKIE SKARBY", "ALL TREASURES"); };
    loot.value = [this] { return std::to_string(__builtin_popcount((unsigned)guest_.purse.loot & 0x3ff)) + "/9"; };
    loot.activate = [this] {
        Guest::Purse& g = guest_.purse;
        g.loot = 0x3fe; g.keys = 2; g.lifeMax = guest_.heartsNow(); g.life = g.lifeMax; player_.maxHp = player_.hp = g.life;
        audio_.playSfx(SfxId::MENU_OK);
    };
    loot.help = [say] { return say("OTWIERA TEŻ WSZYSTKIE KRAINY", "OPENS ALL THE LANDS AS WELL"); };
    pg.items.push_back(loot);
    MenuItem all;
    all.label = [this, say] { return guest_.purse.girl > 2 ? say("WSZYSTKIE BRONIE", "ALL WEAPONS") : say("WSZYSTKIE BOMBY", "ALL BOMBS"); };
    all.value = [this] { return guest_.purse.girl > 2 ? std::to_string(__builtin_popcount(player_.unlockedSubs & 0x3e)) + "/5" : std::to_string(__builtin_popcount((unsigned)guest_.purse.bombs & 0x1e)) + "/4"; };
    all.activate = [this] { Guest::Purse& g = guest_.purse; g.bombs = 0x1e; if (!g.bomb) g.bomb = 1; g.mp = g.mpMax; player_.hearts = g.mp;
        if (g.girl > 2) { player_.unlockedSubs = 0x3e; player_.hasOwl = true; player_.whipLevel = 3; if (player_.sub == SubWeapon::NONE) player_.sub = SubWeapon::FIRE; } audio_.playSfx(SfxId::MENU_OK); };
    pg.items.push_back(all);
    if (menuOwner_ != GameState::PAUSED) return;
    MenuItem full;
    full.label = [say] { return say("PEŁNE ŻYCIE, MP I CZAS", "FULL LIFE, MP AND TIME"); };
    full.activate = [this] {
        Guest::Purse& g = guest_.purse;
        g.life = g.lifeMax; g.mp = g.mpMax; g.time = Guest::FULL_TIME; player_.hp = g.life; player_.hearts = g.mp; stageTimer_ = g.time / 14.1f;
        menu_.clear(); state_ = GameState::PLAYING;
    };
    pg.items.push_back(full);
    MenuItem boss;
    boss.label = [say] { return say("OSTATNIA MAPA KRAINY (BOSS)", "LAST MAP OF THE LAND (BOSS)"); };
    boss.activate = [this] {
        int to = currentStage_;
        for (int p = 0; p < 16; ++p) if (const int m = guestMap(guest_.stage, p)) to = m;
        menu_.clear(); carryFromRound_ = false; loadStage(to, false); state_ = GameState::PLAYING; syncMusic();
    };
    pg.items.push_back(boss);
}
