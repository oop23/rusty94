// A machine with a small wide screen (400 x 240 true dots, 800 half as wide in the game) and a glass panel (320 x 240) under it.
// Only its pages live here; what they show and do is the game's own. Included at the end of game.cpp (platform::traits().twoScreens).
namespace small { constexpr int W = 400, H = 240, PW = 320; }

static std::string cutTo(const std::string& en, int letters, const char* end) {
    const std::string& s = ja::say(en);
    if (ja::written(s)) letters = letters * 2 / 3;       // its letters are 12 dots wide, not 8
    if (BitmapFont::utf8Length(s) <= letters) return s;
    size_t at = 0;
    for (int k = 1; k < letters; ++k) { ++at; while (at < s.size() && ((unsigned char)s[at] & 0xC0) == 0x80) ++at; }
    return s.substr(0, at) + end;
}

void Game::renderTwoScreens() {
    const bool play = state_ == GameState::PLAYING || state_ == GameState::PAUSED;
    if (state_ != GameState::GAME_OVER) overFrom_ = -1.0f;
    // little memory: what this page does not need goes
    if (ghostCape_.size() > 192) { for (auto& g : ghostCape_) if (g.second) SDL_DestroyTexture(g.second); ghostCape_.clear(); }
    if (!play && (burnTex_ || burnComp_)) resetFinaleBurn();
    if (state_ != GameState::VISUAL && state_ != GameState::CUTSCENE && state_ != GameState::SCENE) VisualScene::release();
    if (state_ != GameState::CUTSCENE && staffPicNo_ >= 0) { staffPic_.destroy(); staffPicNo_ = -1; }
    if (state_ != GameState::JOURNAL && (jLeaf_ || jBook_)) { journalFree(); jCompose_ = true; }
    if (state_ != GameState::SCENE && state_ != GameState::JOURNAL && !scTitle_ && !scTex_.empty()) closeScene();

    if (play) {
        VIEW_H = VIEW_H_FULL;
        // new places to paint into are made before anything is painted
        int step = 0;
        if (submapFade_.phase != 0 && useConsoleFx()) {
            float lvl = std::clamp(submapFade_.t / (16.0f / 56.42f), 0.0f, 1.0f);
            if (submapFade_.phase == 2) lvl = 1.0f - lvl;
            step = std::clamp((int)(lvl * 16.0f), 0, 16);
        }
        if (step > 1 && !mosaicTex_ && (mosaicTex_ = platform::smallTarget(r_, small::W, small::H))) {
            SDL_SetTextureScaleMode(mosaicTex_, SDL_ScaleModeNearest);
            SDL_SetTextureBlendMode(mosaicTex_, SDL_BLENDMODE_NONE);
        }
        const bool mosaic = step > 1 && mosaicTex_, burns = burnT_ >= 0.0f;
        bool capture = false;
        if (burns && !burnTex_ && burnThr_.empty()) {
            burnW_ = small::W; burnH_ = small::H;
            burnTex_ = platform::smallTarget(r_, burnW_, burnH_);
            burnComp_ = burnTex_ ? platform::smallTarget(r_, burnW_, burnH_) : nullptr;
            if (burnComp_) {
                SDL_SetTextureBlendMode(burnTex_, SDL_BLENDMODE_NONE); SDL_SetTextureScaleMode(burnTex_, SDL_ScaleModeLinear);
                SDL_SetTextureBlendMode(burnComp_, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(burnComp_, SDL_ScaleModeLinear);
                capture = true;
            } else if (burnTex_) { SDL_DestroyTexture(burnTex_); burnTex_ = nullptr; }      // no room: the picture darkens under the embers
            burnOrder();
        }
        const bool narrow = curViewW() == 640;             // a map one screen wide: pillars at its sides
        const float k = mosaic && !capture ? 1.0f / (float)step : 1.0f, ox = narrow ? 40.0f : 0.0f;
        const SDL_Color wall = westernMode_ ? SDL_Color{ 14, 8, 24, 255 } : SDL_Color{ 6, 10, 20, 255 };
        if (hallShot_ == 1 && currentStage_ == 19 && state_ == GameState::PLAYING) {      // the hall of the Marquis is photographed for the whirlwind (downfall_play.h)
            if (hallTex_) SDL_DestroyTexture(hallTex_);
            if ((hallTex_ = platform::smallTarget(r_, small::W, small::H))) {
                SDL_SetTextureBlendMode(hallTex_, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(hallTex_, SDL_ScaleModeNearest);
                platform::upper(r_, ox, 0.0f, 0.5f, 1.0f, hallTex_);
                SDL_SetRenderDrawColor(r_, wall.r, wall.g, wall.b, 255); SDL_RenderClear(r_);
                hallGrab_ = true; tweenBegin(); renderPlaying(); tweenEnd(); hallGrab_ = false;
                hallW_ = curViewW(); hallH_ = VIEW_H * 2; hallOX_ = (int)ox; hallOY_ = HUD_H; hallPX_ = hallPY_ = 0.5f;
            }
            hallShot_ = 2;
        }
        if (!(burns && burnTex_ && !capture)) {
            platform::upper(r_, ox * k, 0.0f, 0.5f * k, k, capture ? burnTex_ : mosaic ? mosaicTex_ : nullptr);
            SDL_SetRenderDrawColor(r_, wall.r, wall.g, wall.b, 255);
            SDL_RenderClear(r_);
            if (state_ == GameState::PLAYING) { tweenBegin(); renderPlaying(); tweenEnd(); } else renderPlaying();
        }
        platform::upper(r_);
        const SDL_Rect all{ 0, 0, small::W, small::H };
        if (burns) renderFinaleBurn(small::W);
        if (mosaic && !capture) {
            const SDL_Rect part{ 0, 0, small::W / step, small::H / step };
            SDL_RenderCopy(r_, mosaicTex_, &part, &all);
        }
        if (narrow && !burns) {
            const SDL_Rect side[2] = { { 0, 0, 40, small::H }, { 360, 0, 40, small::H } };
            SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_NONE);
            SDL_SetRenderDrawColor(r_, wall.r, wall.g, wall.b, 255);
            SDL_RenderFillRects(r_, side, 2);
            const SDL_Rect edge[2] = { { 39, 0, 1, small::H }, { 360, 0, 1, small::H } };
            SDL_SetRenderDrawColor(r_, westernMode_ ? 188 : 80, westernMode_ ? 144 : 120, westernMode_ ? 64 : 190, 255);
            SDL_RenderFillRects(r_, edge, 2);
        }
        SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
        if (submapFade_.phase != 0 || r10Flash_ > 0) renderSubmapFade(nullptr, small::W);
        if (stageBannerTimer_ > 0.0f) {
            const SDL_Rect b{ 12, 54, small::W - 24, 28 };
            SDL_SetRenderDrawColor(r_, 10, 6, 22, 220); SDL_RenderFillRect(r_, &b);
            SDL_SetRenderDrawColor(r_, 208, 166, 84, 255); SDL_RenderDrawRect(r_, &b);
            assets_.font.drawText(r_, EntityRegistry::mapTitle(currentStage_, lang_ == Lang::PL), small::W / 2, 62, { 255, 222, 120, 255 }, 1, true);
        }
        if (wyvernOn()) renderWyvernOverlay();
        if (state_ == GameState::PAUSED) renderPauseOverlay();
    } else {
        // menus are drawn for this screen; pages of 640 x 400 are made smaller, but their words lie dot for dot (TrueDots)
        const bool own = state_ == GameState::BOOT_SETUP || state_ == GameState::TITLE || state_ == GameState::BOOT_DISCLAIMER || state_ == GameState::BOOT_COPYRIGHT || state_ == GameState::GAME_OVER || state_ == GameState::SOUND_TEST;
        if (own) platform::upper(r_); else platform::upper(r_, 8.0f, 0.0f, 0.6f, 0.6f);
        assets_.font.shrunk = !own;
        SDL_SetRenderDrawColor(r_, westernMode_ ? 12 : 6, 8, westernMode_ ? 20 : 18, 255);
        SDL_RenderClear(r_);
        renderState();
        assets_.font.shrunk = false;
    }
    if (dusk_ >= 0.0f || dawn_ > 0.0f) { platform::upper(r_); renderDusk(); }
    if (debugOverlay_) { platform::upper(r_); renderDebugOverlay(); }

    // The panel keeps its picture: 600 pieces, more than the whole game above. Eight times a second is enough for the clock and the
    // score; what is done there or lost in health shows at once.
    unsigned key = (unsigned)state_ * 31u + (unsigned)player_.hp;
    for (int v : { player_.lives, player_.hearts, (int)player_.sub, currentStage_, (int)westernMode_, (int)lang_, audio_.musicMode(), (int)(panelFlash_ > globalTime_), (int)(toastTimer_ > 0.0f),
                   player_.keysByColor[0], player_.keysByColor[1], player_.keysByColor[2], player_.keysByColor[3], player_.whipLevel, (int)player_.hasOwl, (int)player_.unlockedSubs, (int)(boss_.active || wyvernOn()) })
        key = key * 31u + (unsigned)v;
    if (--panelIn_ <= 0 || key != panelKey_ || state_ != GameState::PLAYING) {
        panelIn_ = 7; panelKey_ = key;
        platform::panel(r_);
        renderPanel();
    }
    platform::screensDone(r_);
}

// ------------------------------------------------------------------------------------------------ pages of the upper screen
void Game::renderDisclaimerSmall() {
    using namespace small;
    // two screens of whole lines; the button turns the page, then goes on
    static std::vector<std::string> lines; static Lang of = Lang::EN; static int turn = 0;
    if (lines.empty() || of != lang_) {
        lines.clear(); of = lang_; turn = 0;
        const std::string body = Loc::FAN_DISC_BODY.get(lang_);
        const long half = (long)body.size() / 2;
        std::string cur;
        size_t cut = body.size();                          // the first screen ends with the sentence nearest to the middle
        for (size_t i = 1; i < body.size(); ++i)
            if (((body[i] == ' ' && body[i - 1] == '.') || body[i] == '\n') && std::abs((long)i - half) < std::abs((long)cut - half)) cut = i;
        if (lang_ == Lang::JA) {
            std::istringstream pars(body);
            std::vector<std::string> said(1);                  // its sentences
            size_t all = 0, shown = 0;
            for (std::string par; std::getline(pars, par); said.back() += '\n') {
                const std::string& j = ja::say(par);
                for (size_t p = 0; p < j.size();) {
                    size_t e = j.find("\xE3\x80\x82", p); e = e == std::string::npos ? j.size() : e + 3;
                    said.back() += j.substr(p, e - p); all += e - p; said.emplace_back(); p = e;
                }
            }
            std::string part[2];
            for (const std::string& s : said) { part[shown * 2 >= all] += s; shown += s.size(); }
            for (int k = 0; k < 2; ++k) {
                std::istringstream rows(part[k]);
                for (std::string row; std::getline(rows, row);) if (!row.empty()) for (std::string& s : assets_.font.wrap(row, W - 24)) lines.push_back(std::move(s));
                if (k == 0) turn = (int)lines.size();
            }
        }
        for (size_t p0 = lang_ == Lang::JA ? body.size() : 0; p0 < body.size();) {
            size_t p1 = body.find_first_of(" \n", p0);
            if (p1 == std::string::npos) p1 = body.size();
            const std::string word = body.substr(p0, p1 - p0), longer = cur.empty() ? word : cur + " " + word;
            if (!cur.empty() && assets_.font.measureWidth(longer) > W - 24) { lines.push_back(cur); cur = word; } else cur = longer;
            if (p1 >= body.size() || body[p1] == '\n' || p1 == cut) { lines.push_back(cur); cur.clear(); if (p1 == cut) turn = (int)lines.size(); }
            p0 = p1 + 1;
        }
    }
    const float total = disclaimerSecs(lang_) * 0.5f;
    const int page = bootTimer_ >= total ? 1 : 0, first = page ? turn : 0, n = page ? (int)lines.size() - turn : turn;
    const float t = bootTimer_ - total * (float)page, a = std::clamp(std::min(t / 0.6f, (total - t) / 0.6f), 0.0f, 1.0f);
    const uint8_t al = (uint8_t)(a * 255.0f);
    SDL_SetRenderDrawColor(r_, 0, 0, 0, 255);
    SDL_RenderClear(r_);
    assets_.font.drawText(r_, std::string(Loc::FAN_DISC_TITLE.get(lang_)) + (page ? "  2/2" : "  1/2"), W / 2, 8, { 255, 218, 108, al }, 1, true);
    const SDL_Color rule = inkFade({ 150, 112, 56, 255 }, inkStep(a), westernMode_);
    SDL_SetRenderDrawColor(r_, rule.r, rule.g, rule.b, 255);
    if (inkStep(a)) SDL_RenderDrawLine(r_, W / 2 - 110, 26, W / 2 + 110, 26);
    for (int i = 0, y = 34 + (184 - n * 14) / 2; i < n; ++i, y += 14) assets_.font.drawText(r_, lines[(size_t)(first + i)], W / 2, y, { 226, 226, 240, al }, 1, true);
    if (t > 1.0f) assets_.font.drawText(r_, hintFor(Loc::FAN_DISC_HINT.get(lang_)), W / 2, H - 18, { 105, 98, 119, al }, 1, true);
}

void Game::renderTitleSmall() {
    using namespace small;
    SDL_SetRenderDrawColor(r_, 8, 5, 18, 255);
    SDL_RenderClear(r_);
    const SDL_Rect at{ 8, 0, 384, H }, all{ 0, 0, W, H };
    menuOpenFor(GameState::TITLE);
    if (westernMode_ && titleScene()) {
        platform::upper(r_, 8.0f, 0.0f, 0.6f, 0.6f);
        drawTitleScene();
        platform::upper(r_);
        if (menu_.size() <= 1) {
            renderMenu(88, H - 3, 152, true);
            int y = H - 58;
            for (const char* s : { "© 1993 C-LAB", "© 1994 WESTGATE", "2026-2027", "ILIDANS01" }) { assets_.font.drawText(r_, s, 232, y, { 224, 212, 236, 255 }, 1, true); y += 14; }
            return;
        }
    } else if (SDL_Texture* tt = assets_.title.tex(westernMode_)) SDL_RenderCopy(r_, tt, nullptr, &at);
    if (menu_.size() <= 1) { renderMenu(W / 2, H - 3, 250, true); return; }
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r_, 4, 2, 10, 175);
    SDL_RenderFillRect(r_, &all);
    renderMenu(W / 2, H / 2, W - 14, false, true);
}

void Game::renderSoundTestSmall() {
    using namespace small;
    const bool pl = lang_ == Lang::PL;
    const SDL_Color gold{ 255, 216, 128, 255 }, foot{ 176, 150, 110, 255 };
    const SDL_Rect all{ 0, 0, W, H }, box{ 4, 2, W - 8, 236 };
    SDL_SetRenderDrawColor(r_, 10, 8, 22, 255); SDL_RenderFillRect(r_, &all);
    SDL_SetRenderDrawColor(r_, 196, 152, 74, 255); SDL_RenderDrawRect(r_, &box);
    assets_.font.drawText(r_, pl ? "TEST DŹWIĘKU" : "SOUND TEST", 12, 6, gold, 1, false);
    const std::string md = std::string("◄ ") + audio_.musicModeShort() + " ►";
    assets_.font.drawText(r_, md, W - 12 - assets_.font.measureWidth(md), 6, { 168, 222, 255, 255 }, 1, false);
    SDL_SetRenderDrawColor(r_, 92, 66, 34, 255);
    for (int y : { 23, 123, 219 }) SDL_RenderDrawLine(r_, 8, y, W - 9, y);
    constexpr int SHOWN = 6;
    const int N = AudioEngine::albumSize();
    const int from = std::clamp(soundTestCursor_ - SHOWN / 2, 0, std::max(0, N - SHOWN));
    for (int row = 0; row < SHOWN && from + row < N; ++row) {
        const int i = from + row, y = 27 + row * 16;
        const TrackId tid = AudioEngine::albumTrack(i);
        const bool sel = i == soundTestCursor_, playing = audio_.currentTrack() == tid;
        if (sel) { const SDL_Rect hl{ 8, y - 1, W - 16, 16 }; SDL_SetRenderDrawColor(r_, 60, 40, 24, 255); SDL_RenderFillRect(r_, &hl); }
        const SDL_Color col = playing ? SDL_Color{ 120, 255, 160, 255 } : sel ? SDL_Color{ 255, 224, 98, 255 } : SDL_Color{ 214, 214, 230, 255 };
        char num[16]; std::snprintf(num, sizeof(num), "%02d", i + 1);
        if (sel) assets_.font.drawText(r_, "►", 12, y, col, 1, false);
        assets_.font.drawText(r_, num, 26, y, col, 1, false);
        assets_.font.drawText(r_, audio_.trackName(tid), 52, y, col, 1, false);
        if (playing) assets_.font.drawText(r_, "♪", W - 24, y, col, 1, false);
    }
    assets_.font.drawText(r_, okKey() + (pl ? ": ODTWÓRZ  ◄ ►: MUZYKA  " : ": PLAY   ◄ ►: MUSIC   ") + backKey() + (pl ? ": WSTECZ" : ": BACK"), W / 2, 221, foot, 1, true);
    platform::upper(r_, 8.0f, 0.0f, 0.6f, 1.0f);           // the bars have narrower dots
    renderChannelBars(8, 127, 624, 5);
    platform::upper(r_);
}

void Game::renderMenuSmall(int centreX, int y0, int width, bool anchorBottom, bool centreV) {
    using namespace small;
    const MenuPage& pg = menu_.back();
    width = std::min(width, W - 12);
    const int rowH = pg.drawRow ? 38 : 16, n = (int)pg.items.size();
    const std::string title = pg.title ? pg.title() : "";
    const int head = title.empty() ? 8 : 28;
    bool anyHelp = false, anyAction = false;
    for (const auto& it : pg.items) { anyHelp |= (bool)it.help; anyAction |= it.activate || it.change; }
    const bool canBack = menu_.size() > 1 || (bool)pg.onBack, showBar = anyHelp || canBack;
    const int footH = anyHelp ? 38 : showBar ? 24 : 6;
    const int shown = std::min(n, std::max(1, (H - 8 - head - footH) / rowH));       // the page scrolls with the cursor
    const int first = n > shown ? std::clamp(pg.cursor - shown / 2, 0, n - shown) : 0;
    const int h = std::min(H - 4, head + shown * rowH + footH);
    const int top = std::clamp(anchorBottom ? y0 - h : centreV ? y0 - h / 2 : y0, 2, H - h - 2), x0 = centreX - width / 2, x1 = centreX + width / 2;
    const SDL_Color gold{ 255, 224, 98, 255 };
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    const SDL_Rect box{ x0, top, width, h }, inner{ x0 + 3, top + 3, width - 6, h - 6 };
    SDL_SetRenderDrawColor(r_, 10, 8, 22, 248); SDL_RenderFillRect(r_, &box);
    SDL_SetRenderDrawColor(r_, 196, 152, 74, 255); SDL_RenderDrawRect(r_, &box);
    SDL_SetRenderDrawColor(r_, 92, 66, 34, 255); SDL_RenderDrawRect(r_, &inner);
    if (!title.empty()) {
        assets_.font.drawText(r_, title, centreX, top + 7, { 255, 216, 128, 255 }, 1, true);
        if (first > 0) assets_.font.drawText(r_, "▲", x1 - 18, top + 7, gold, 1, false);
        if (first + shown < n) assets_.font.drawText(r_, "▼", x1 - 30, top + 7, gold, 1, false);
        SDL_SetRenderDrawColor(r_, 92, 66, 34, 255);
        SDL_RenderDrawLine(r_, x0 + 12, top + 23, x1 - 12, top + 23);
    }
    int y = top + head + 1;
    for (int i = first; i < first + shown; ++i, y += rowH) {
        const MenuItem& it = pg.items[(size_t)i];
        const bool sel = i == pg.cursor;
        if (sel) { const SDL_Rect hl{ x0 + 8, y - 2, width - 16, rowH - 1 }; SDL_SetRenderDrawColor(r_, 60, 40, 24, 255); SDL_RenderFillRect(r_, &hl); }
        if (pg.drawRow) { pg.drawRow(i, x0 + 8, y - 2, width - 16, sel); continue; }
        const SDL_Color col = sel ? gold : SDL_Color{ 214, 214, 230, 255 };
        if (sel) assets_.font.drawText(r_, "►", x0 + 12, y, col, 1, false);
        assets_.font.drawText(r_, it.label ? it.label() : "", x0 + 24, y, col, 1, false);
        if (!it.value) continue;
        std::string v = it.value();
        if (sel && it.change) v = "◄ " + v + " ►";
        if (it.bar) {
            const int bw = 56, bx = x1 - 76 - bw, by = y + 4, on = (int)std::lround(std::clamp(it.bar(), 0.0f, 1.0f) * bw);
            const SDL_Rect all{ bx, by, bw, 5 }, lit{ bx, by, on, 5 }, knob{ bx + on - 2, by - 2, 4, 9 };
            SDL_SetRenderDrawColor(r_, 58, 48, 58, 255); SDL_RenderFillRect(r_, &all);
            if (sel) SDL_SetRenderDrawColor(r_, 206, 148, 58, 255); else SDL_SetRenderDrawColor(r_, 128, 104, 82, 255);
            SDL_RenderFillRect(r_, &lit);
            SDL_SetRenderDrawColor(r_, col.r, col.g, col.b, 255); SDL_RenderFillRect(r_, &knob);
        }
        assets_.font.drawText(r_, v, x1 - 12 - assets_.font.measureWidth(v), y, col, 1, false);
    }
    if (!showBar || n == 0) return;
    SDL_SetRenderDrawColor(r_, 92, 66, 34, 255);
    SDL_RenderDrawLine(r_, x0 + 12, y + 2, x1 - 12, y + 2);
    const MenuItem& cur = pg.items[(size_t)std::clamp(pg.cursor, 0, n - 1)];
    if (cur.help) assets_.font.drawText(r_, cutTo(cur.help(), (width - 16) / 8, "."), centreX, y + 6, { 150, 172, 214, 255 }, 1, true);
    if (anyHelp) y += 16;
    assets_.font.drawText(r_, buttonBar(canBack, anyAction), centreX, y + 6, { 176, 150, 110, 255 }, 1, true);
}

// Lines in the middle of a plate at the foot of a picture; the one with this number is the title
void Game::renderFootSmall(const std::vector<std::string>& lines, int gold) {
    using namespace small;
    const BitmapFont& f = assets_.font;
    struct Row { std::string s; bool gold; };
    std::vector<Row> rows;
    for (size_t i = 0; i < lines.size(); ++i) for (const std::string& s : f.wrap(lines[i], W - 20)) rows.push_back({ s, (int)i == gold });
    const int h = (int)rows.size() * 15 + 8;
    int y = H - 3 - h;
    const SDL_Rect box{ 4, y, W - 8, h };
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r_, 12, 8, 24, 228); SDL_RenderFillRect(r_, &box);
    SDL_SetRenderDrawColor(r_, 208, 166, 82, 255); SDL_RenderDrawRect(r_, &box);
    for (const Row& r : rows) { f.drawText(r_, r.s, W / 2, y + 5, r.gold ? SDL_Color{ 255, 224, 110, 255 } : SDL_Color{ 226, 222, 236, 255 }, 1, true); y += 15; }
}

// The menu of the camp, low under her and the fire: two columns, the buttons over the box
void Game::renderCampMenuSmall() {
    using namespace small;
    const BitmapFont& f = assets_.font;
    const MenuPage& pg = menu_.back();
    const int n = (int)pg.items.size(), cols = campCols(n), cw = (W - 12) / cols, rows = (n + cols - 1) / cols;
    const MenuItem& cur = pg.items[std::clamp(pg.cursor, 0, n - 1)];
    const std::string help = cur.help ? cur.help() : "", bar = buttonBar(menu_.size() > 1, cur.activate != nullptr), title = pg.title ? pg.title() : "";
    const int h = rows * 16 + (help.empty() ? 4 : 20), y0 = H - 5 - h;
    VisualScene::drawFrame(r_, 5, y0, W - 10, h, westernMode_, 255);
    auto plate = [&](int x, const std::string& s, SDL_Color c) {
        const SDL_Rect b{ x, y0 - 23, f.measureWidth(s) + 12, 18 };
        SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(r_, 10, 6, 20, 225); SDL_RenderFillRect(r_, &b);
        f.drawText(r_, s, x + 6, b.y + 2, c);
    };
    plate(1, title, { 255, 216, 128, 255 });
    plate(W - 13 - f.measureWidth(bar), bar, { 196, 170, 130, 255 });
    menuHits_.clear();
    for (int i = 0; i < n; ++i) {
        const MenuItem& it = pg.items[i];
        const bool sel = i == pg.cursor;
        const SDL_Rect cell{ 7 + i % cols * cw, y0 + 2 + i / cols * 16, cw - 2, 16 };
        if (sel) { SDL_SetRenderDrawColor(r_, 60, 40, 24, 255); SDL_RenderFillRect(r_, &cell); }
        const SDL_Color col = sel ? SDL_Color{ 255, 224, 98, 255 } : SDL_Color{ 214, 214, 230, 255 };
        f.drawText(r_, it.label ? it.label() : "", cell.x + 5, cell.y + 1, col);
        if (it.value) {
            const std::string v = sel && it.change ? "\u25C4 " + it.value() + " \u25BA" : it.value();
            f.drawText(r_, v, cell.x + cell.w - 3 - f.measureWidth(v), cell.y + 1, col);
        }
    }
    if (!help.empty()) f.drawText(r_, cutTo(help, 47, "."), 12, y0 + 4 + rows * 16, { 150, 172, 214, 255 });
}

// The words over the game: letters dot for dot, the faces at half their size
void Game::renderWordsSmall(const std::string& txt, const std::string& name, DualTexture* left, DualTexture* right, bool rusty, bool narration) {
    using namespace small;
    const bool faces = left && left->tex(westernMode_);
    const int lx = faces ? 60 : 12, lw = W - lx - (faces && right ? 60 : 12), lines = assets_.font.wrapLineCount(txt, lw), y0 = 6, h = std::max(62, 26 + lines * 15);
    VisualScene::drawFrame(r_, 4, y0, W - 8, h, westernMode_, 238);
    auto face = [&](DualTexture* d, bool atRight, bool speaks) {
        SDL_Texture* t = d ? d->tex(westernMode_) : nullptr;
        if (!t) return;
        const uint8_t m = speaks ? 255 : 120;
        const SDL_Rect dst{ atRight ? W - 8 - d->w / 2 : 8, y0 + 6, d->w / 2, d->h / 2 };
        SDL_SetTextureColorMod(t, m, m, m);
        SDL_RenderCopy(r_, t, nullptr, &dst);
        SDL_SetTextureColorMod(t, 255, 255, 255);
    };
    if (faces) { face(left, false, rusty && !narration); face(right, true, !rusty && !narration); }
    assets_.font.drawText(r_, name, lx, y0 + 5, { 255, 208, 92, 255 }, 1, false);
    assets_.font.drawWrapped(r_, txt, lx, y0 + 21, lw, { 242, 240, 250, 255 }, 1, 15, (int)wf_.dlgChars);
    if ((int)wf_.dlgChars >= BitmapFont::utf8Length(txt)) VisualScene::drawNextIcon(r_, W - 22, y0 + h - 12, westernMode_);
}

// ------------------------------------------------------------------------------------------------ the panel
static constexpr int kPanelSub[5] = { (int)SubWeapon::FIRE, (int)SubWeapon::CROSS, (int)SubWeapon::STAR_RING, (int)SubWeapon::SHIELD, (int)SubWeapon::STOPWATCH };
static SDL_Rect panelButton(int i, bool play) {
    static constexpr SDL_Rect kPlay[3] = { { 8, 211, 92, 24 }, { 104, 211, 116, 24 }, { 224, 211, 88, 24 } }, kElse[2] = { { 8, 160, 148, 48 }, { 164, 160, 148, 48 } };
    return play ? kPlay[i] : kElse[i];
}

void Game::panelTap(int x, int y) {
    const bool play = state_ == GameState::PLAYING || state_ == GameState::PAUSED;
    if (state_ == GameState::PLAYING && y >= 60 && y < 102) {      // a tap on a weapon that was found takes it in hand
        const int c = x >= 8 ? (x - 8) / 44 : 0, kind = c >= 1 && c <= 5 ? kPanelSub[c - 1] : 0;
        if (kind && (player_.unlockedSubs & (1u << kind)) && (int)player_.sub != kind) { player_.sub = static_cast<SubWeapon>(kind); audio_.playSfx(SfxId::MENU_MOVE); }
        return;
    }
    for (int i = 0; i < (play ? 3 : 2); ++i) {
        const SDL_Point at{ x, y };
        const SDL_Rect b = panelButton(i, play);
        if (!(at.x >= b.x && at.x < b.x + b.w && at.y >= b.y && at.y < b.y + b.h)) continue;
        panelTapped_ = i;
        panelFlash_ = globalTime_ + 0.16f;
        if (i == 2) {
            menu_.clear(); pauseCursor_ = 0;
            state_ = state_ == GameState::PLAYING ? GameState::PAUSED : GameState::PLAYING;
            audio_.playSfx(SfxId::MENU_OK);
            return;
        }
        if (i == 0) toggleEdition(); else { audio_.cycleMusicMode(); syncMusic(); audio_.playSfx(SfxId::MENU_MOVE); }
        writeVideoCfg();
        return;
    }
    if (play || y >= 130) return;
    SDL_Event ok{};                                        // elsewhere a tap turns the page
    ok.type = SDL_KEYDOWN; ok.key.keysym.sym = SDLK_RETURN; ok.key.keysym.scancode = SDL_SCANCODE_RETURN;
    handleEvent(ok);
}

void Game::renderPanel() {
    using namespace small;
    const BitmapFont& fnt = assets_.font;
    const bool west = westernMode_, pl = lang_ == Lang::PL, play = state_ == GameState::PLAYING || state_ == GameState::PAUSED;
    const SDL_Color back = west ? SDL_Color{ 14, 9, 24, 255 } : SDL_Color{ 6, 10, 22, 255 }, well = west ? SDL_Color{ 26, 16, 36, 255 } : SDL_Color{ 12, 20, 42, 255 },
                    dim = west ? SDL_Color{ 96, 68, 36, 255 } : SDL_Color{ 42, 68, 128, 255 }, rim = west ? SDL_Color{ 194, 150, 72, 255 } : SDL_Color{ 90, 140, 225, 255 },
                    name = west ? SDL_Color{ 186, 176, 206, 255 } : SDL_Color{ 156, 190, 236, 255 }, lit = west ? SDL_Color{ 74, 30, 44, 255 } : SDL_Color{ 30, 52, 104, 255 },
                    value{ 245, 240, 228, 255 }, gold{ 255, 218, 112, 255 };
    auto fill = [&](int x, int y, int w, int h, SDL_Color c) { const SDL_Rect r{ x, y, w, h }; SDL_SetRenderDrawColor(r_, c.r, c.g, c.b, c.a); SDL_RenderFillRect(r_, &r); };
    auto box = [&](int x, int y, int w, int h, SDL_Color line, SDL_Color in) { fill(x, y, w, h, line); fill(x + 1, y + 1, w - 2, h - 2, in); };
    auto text = [&](const std::string& s, int x, int y, SDL_Color c, bool mid = false) { fnt.drawText(r_, s, x, y, c, 1, mid); };
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r_, back.r, back.g, back.b, 255);
    SDL_RenderClear(r_);
    char buf[96];
    const bool toast = toastTimer_ > 0.0f && !toastText_.empty();
    const std::string told = cutTo(toastText_, 38, ".");

    if (play) {
        // the place; a message of the game stands there while it lasts
        fill(0, 0, PW, 20, toast ? lit : well);
        fill(0, 20, PW, 1, rim);
        std::string place = EntityRegistry::mapTitle(currentStage_, pl);
        if (const size_t b = place.find(" ("); b != std::string::npos) place.resize(b);
        text(toast ? told : place, PW / 2, 3, toast ? gold : value, true);

        auto bar = [&](int y, int n, int of, SDL_Color on, SDL_Color off) { for (int i = 0; i < of; ++i) fill(62 + i * 6, y + 3, 5, 9, i < n ? on : off); };
        text("RUSTY", 8, 24, name);
        bar(24, player_.hp, player_.maxHp, west ? SDL_Color{ 222, 38, 56, 255 } : SDL_Color{ 240, 96, 64, 255 }, { 56, 34, 46, 255 });
        std::snprintf(buf, sizeof(buf), "%s %06d", pl ? "WYNIK" : "SCORE", player_.score);
        text(buf, PW - 8 - fnt.measureWidth(buf), 24, value);
        const int bossOf = std::max(1, boss_.maxHp), bossHp = wyvernOn() ? wf_.hp : boss_.active ? boss_.hp : 0;   // always there, empty until the fight
        text("BOSS", 8, 41, name);
        bar(41, std::clamp((bossHp * 16 + bossOf - 1) / bossOf, 0, 16), 16, { 226, 174, 56, 255 }, { 44, 34, 58, 255 });
        const char* const lives = pl ? "ŻYCIA" : "LIVES";          // only PC-98 counts them, EASY / NORMAL go on for ever
        text(lives, 170, 41, name);
        const int lx = 170 + fnt.measureWidth(lives) + 6;
        if (difficulty_ == 2) { std::snprintf(buf, sizeof(buf), "%d", player_.lives); text(buf, lx, 41, value); }
        else {
            static const char* const kInf[6] = { ".###...###.", "##.##.##.##", "#....#....#", "#....#....#", "##.##.##.##", ".###...###." };
            for (int y = 0; y < 6; ++y) for (int x = 0; x < 11; ++x) if (kInf[y][x] == '#') fill(lx + x, 45 + y, 1, 1, value);
        }
        const int ticks = std::max(0, (int)(stageTimer_ * 14.1f)), left = ticks ? (ticks >> 4) + 1 : 0;
        std::snprintf(buf, sizeof(buf), "%s %03d", pl ? "CZAS" : "TIME", left);
        text(buf, PW - 8 - fnt.measureWidth(buf), 41, value);

        // whip, the weapons that were found, the owl
        auto icon = [&](int col, int row, int w, int x, int y) { const SDL_Rect src{ col * w, row * 32, w, 32 }, dst{ x, y, w, 32 }; SDL_RenderCopy(r_, assets_.hudIcons, &src, &dst); };
        auto cel = [&](const SpriteBank& b, bool w, int k, int cx, int cy) { const SpriteRect& o = b.frames[(size_t)k]; b.draw(r_, w, k, cx - o.w / 2, cy - o.h / 2); };
        const bool icons = west && assets_.hudIcons;
        for (int c = 0; c < 7; ++c) {
            const int x = 8 + c * 44, y = 60, kind = c >= 1 && c <= 5 ? kPanelSub[c - 1] : 0, whip = std::clamp(player_.whipLevel, 1, 3);
            const bool held = kind && (int)player_.sub == kind, own = c == 0 || held || (c == 6 ? player_.hasOwl : (player_.unlockedSubs >> kind & 1u) != 0);
            box(x, y, 40, 40, held ? gold : own ? rim : dim, held ? gold : well);
            if (held) fill(x + 2, y + 2, 36, 36, lit);
            if (!own) { fill(x + 18, y + 19, 4, 2, dim); continue; }
            if (c == 6) cel(assets_.page1, west, 17, x + 20, y + 20);
            else if (icons) {
                static const int kCol[6] = { 0, 4, 5, 0, 1, 2 };
                if (c == 0) icon(whip - 1, 1, 32, x + 4, y + 4); else icon(kCol[c], 2, 32, x + 4, y + 4);
            } else if (c == 0) { text(pl ? "BICZ" : "WHIP", x + 20, y + 5, name, true); text(std::to_string(whip), x + 20, y + 20, gold, true); }
            else if (c <= 2) drawItem(c == 1 ? kWaterCel : kCrossCel, x + 20.0f, y + 20.0f, 1.0f, 1.0f, 0.0);
            else cel(assets_.page2, false, c + 3, x + 20, y + 20);
        }
        // orbs and the four kinds of keys, each with its count (JO 0x58E8 prints 29E7..29EA one by one)
        for (int c = 0; c < 5; ++c) {
            const int x = c ? 28 + c * 57 : 8, w = c ? 55 : 73, n = c ? player_.keysByColor[c - 1] : player_.hearts;
            const bool have = !c || n > 0;
            box(x, 104, w, 36, have ? rim : dim, well);
            if (!c) { if (icons) icon(3, 2, 32, x + 4, 106); else cel(assets_.page2, false, 11, x + 20, 122); }
            else if (icons) {
                SDL_SetTextureAlphaMod(assets_.hudIcons, have ? 255 : 70);
                icon(c - 1, 0, 16, x + 6, 106);
                SDL_SetTextureAlphaMod(assets_.hudIcons, 255);
            } else drawKeySprite(c - 1, x + 14, 130, have ? 255 : 70);
            text("x" + std::to_string(n), x + (c ? 27 : 40), 115, have ? value : dim);
        }
        const SDL_Rect in{ 9, 145, 302, 60 };
        box(8, 144, 304, 62, rim, { (Uint8)(well.r / 2), (Uint8)(well.g / 2), (Uint8)(well.b / 2), 255 });
        markSeen();
        drawStageMap(in, assets_.bg1Map.height <= 30 ? 2 : 1, false);
    } else {
        const char* tag = "";
        switch (state_) {
            case GameState::BOOT_SETUP:      tag = pl ? "KONFIGURACJA STARTOWA" : "PRE-LAUNCH SETUP"; break;
            case GameState::BOOT_LOGO:       tag = "C-LAB (1993)"; break;
            case GameState::BOOT_ULTIMACHIP: tag = "ULTIMACHIP R"; break;
            case GameState::BOOT_NIGHTWICK:  tag = "NIGHTWICK SOFTWARE"; break;
            case GameState::BOOT_WESTGATE:   tag = "WESTGATE PC WORKS"; break;
            case GameState::BOOT_COPYRIGHT:  tag = "RUSTY '94"; break;
            case GameState::BOOT_DISCLAIMER: tag = pl ? "INFORMACJE" : "INFORMATION"; break;
            case GameState::OPENING:         tag = pl ? "PROLOG" : "OPENING"; break;
            case GameState::TITLE:           tag = pl ? "EKRAN TYTUŁOWY" : "TITLE SCREEN"; break;
            case GameState::SOUND_TEST:      tag = pl ? "TEST DŹWIĘKU" : "SOUND TEST"; break;
            case GameState::INTRO:           tag = pl ? "WSTĘP FABULARNY" : "STORY INTRO"; break;
            case GameState::WORLD_MAP:       tag = pl ? "MAPA ŚWIATA" : "WORLD MAP"; break;
            case GameState::SCENE:           tag = scFire_ ? (pl ? "OGNISKO" : "THE CAMP FIRE") : scBack_ == GameState::TITLE && !scShort_ ? (pl ? "PO WSZYSTKIM" : "AFTERWARDS") : (pl ? "W DRODZE" : "ON THE ROAD"); break;
            case GameState::JOURNAL:         tag = pl ? "DZIENNIK RUSTY" : "RUSTY'S JOURNAL"; break;
            case GameState::STAGE_CLEAR:     tag = pl ? "ETAP UKOŃCZONY!" : "STAGE CLEAR!"; break;
            case GameState::GAME_OVER:       tag = pl ? "KONIEC GRY" : "GAME OVER"; break;
            default:                         tag = pl ? "PRZERYWNIK FABULARNY" : "STORY CUTSCENE"; break;
        }
        fill(0, 44, PW, 1, rim); fill(0, 45, PW, 40, well); fill(0, 85, PW, 1, rim);
        text("RUSTY: WESTERN REBOOT", PW / 2, 50, gold, true);
        text(toast ? told : std::string(tag), PW / 2, 67, toast ? gold : name, true);
        const std::string ok = okKey() + " ", next = ok + (pl ? "DALEJ" : "NEXT");
        const bool pages = state_ == GameState::VISUAL || (state_ == GameState::SCENE && !sceneMenu());
        text(pages ? next + "   " + autoKey() + " AUTO   " + skipKey() + (pl ? " POMIŃ" : " SKIP") : ok + "OK   " + backKey() + (pl ? " WSTECZ" : " BACK"), PW / 2, 112, name, true);
    }

    const std::string label[3] = { west ? (pl ? "ZACHÓD" : "WEST") : "PC-98", audio_.musicMode() == 2 ? "ULTIMACHIP R" : audio_.musicMode() == 1 ? (pl ? "MUZYKA CD" : "CD MUSIC") : "YM2608",
                                   state_ == GameState::PAUSED ? (pl ? "GRAJ" : "PLAY") : "MENU" };
    for (int i = 0; i < (play ? 3 : 2); ++i) {
        const SDL_Rect r = panelButton(i, play);
        const bool flash = panelFlash_ > globalTime_ && panelTapped_ == i;
        box(r.x, r.y, r.w, r.h, flash ? gold : rim, flash ? SDL_Color{ 150, 104, 40, 255 } : well);
        if (!play) text(i ? (pl ? "MUZYKA" : "MUSIC") : (pl ? "GRAFIKA" : "GRAPHICS"), r.x + r.w / 2, r.y + 7, name, true);
        text(label[i], r.x + r.w / 2, play ? r.y + 5 : r.y + 24, gold, true);
    }
}
