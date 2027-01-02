#pragma once
// The journal of Rusty: a book opened after the last boss of a round, before the scene and the map (numbers of the round
// at the right, her entry written at the left), and read again from the title and pause menus. Not from 1993: with the
// PC-98 physics it never opens by itself. Texts: assets/scripts/journal.tsv; pictures: tools/build_journal_assets.py.
// Included at the end of game.cpp (the same file in the three source trees).

namespace jrn {
constexpr float OPEN_T = 2.0f, TURN_T = 0.62f, CLOSE_T = 1.0f, CPS = 46.0f;
// When the book is heard, seconds of its phase. The cover meets the leaves at SHUT; the thud lies 0.07 s into its recording.
constexpr float LIFT = OPEN_T * 0.36f, LEAVES = 1.30f, SHUT = CLOSE_T * 0.61f, THUD = SHUT - 0.09f, RUSTLE = 0.05f, TURN = 0.05f;
constexpr int LEFT_X = 38, RIGHT_X = 350, COL_W = 264, FIRST_LINE = 82, LINE = 22, GAP = 8;
inline float ease(float t) { t = std::clamp(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
// A sheet hung on the spine, in space: angle 0 lies at the right, pi at the left, curl bends its free edge back. Columns
// of the picture, each at its own depth (one division for a column, as a PC of 1994 would do it), far ones first.
struct Side { SDL_Texture* t; int x, y; };              // where the column at the spine is; the front runs right from it, the back left
inline void sheet(SDL_Renderer* r, Side front, Side back, int w, int h, float top, float spine, float angle, float curl) {
    constexpr int STEP = 3, MAXN = 120;
    constexpr float EYE = 1150.0f;
    struct Col { float x0, x1, z; int i; float phi; } col[MAXN];
    const int n = std::min(MAXN, w / STEP);
    float X = 0.0f, Z = 0.0f, sx = spine;
    for (int i = 0; i < n; ++i) {
        const float s = (float)i / (float)n, phi = angle - curl * (s - 0.25f);
        X += std::cos(phi) * STEP; Z = std::max(0.0f, Z + std::sin(phi) * STEP);
        const float nx = spine + X * EYE / (EYE - Z);
        col[i] = { sx, nx, Z, i, phi };
        sx = nx;
    }
    std::stable_sort(col, col + n, [](const Col& a, const Col& b) { return a.z < b.z; });
    for (int k = 0; k < n; ++k) {
        const Col& c = col[k];
        const bool face = c.x1 >= c.x0;
        const Side& sd = face ? front : back;
        if (!sd.t) continue;
        const float q = EYE / (EYE - c.z), a = std::min(c.x0, c.x1), b = std::max(c.x0, c.x1);
        // the light comes from the upper left: in steps, like a palette
        const float lit = 1.0f - 0.55f * std::fabs(std::sin(c.phi)) * (face ? 1.0f : 0.6f);
        const int m = std::clamp((int)std::lround(lit * 24.0f), 8, 24), dark = 24 - m;
        SDL_SetTextureColorMod(sd.t, (Uint8)(255 * m / 24), (Uint8)(255 * m / 24 - dark * 2), (Uint8)(255 * m / 24 - dark * 4));   // the shade of paper is brown
        const SDL_Rect src{ face ? sd.x + c.i * STEP : sd.x - (c.i + 1) * STEP, sd.y, STEP, h };
        const int xa = (int)std::floor(a), xb = (int)std::ceil(b);   // whole pixels: no slit between two columns
        const int ya = (int)std::lround(200.0f + (top - 200.0f) * q), yb = (int)std::lround(200.0f + (top + (float)h - 200.0f) * q);
        const SDL_Rect dst{ xa, ya, std::max(1, xb - xa), yb - ya };
        SDL_RenderCopy(r, sd.t, &src, &dst);
    }
    for (SDL_Texture* t : { front.t, back.t }) if (t) SDL_SetTextureColorMod(t, 255, 255, 255);
}
inline float tip(float w, float angle) { return w * std::cos(angle); }
struct Text { std::string title[2], body[2]; };
struct Script { Text entry[12]; std::string thought[11][2]; };
inline const Script& script(const std::string& assetDir) {
    static Script s;
    static bool read = false;
    if (read) return s;
    read = true;
    std::ifstream f(gamedir::at(assetDir + "/scripts/journal.tsv"));
    for (std::string line; std::getline(f, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        std::vector<std::string> c(1);
        for (char ch : line) if (ch == '\t') c.emplace_back(); else c.back() += ch;
        if (c.size() < 6) continue;
        const int n = std::atoi(c[1].c_str());
        if (c[0] == "ENTRY" && n >= 0 && n < 12) s.entry[n] = Text{ { c[3], c[2] }, { c[5], c[4] } };
        else if (c[0] == "THOUGHT" && n >= 1 && n <= 10) { s.thought[n][0] = c[5]; s.thought[n][1] = c[4]; }
    }
    return s;
}
inline int letters(const std::string& s) { int n = 0; for (unsigned char c : s) n += (c & 0xC0) != 0x80; return n; }
inline std::string firstLetters(const std::string& s, int n) {
    size_t i = 0;
    for (; i < s.size(); ++i) if (((unsigned char)s[i] & 0xC0) != 0x80 && n-- == 0) break;
    return s.substr(0, i);
}
}

std::string Game::journalThought(int round) const {
    return origPhysics_ ? std::string() : jrn::script(assetDir_).thought[std::clamp(round, 1, 10)][lang_ == Lang::PL];
}

Game::JournalLog* Game::journalNow() {
    static const int kRound[21] = { 0, 1, 2, 2, 3, 4, 5, 5, 5, 6, 6, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10 };
    JournalLog& l = journalLog_[game_][kRound[std::clamp(currentStage_, 1, 20)]];
    if (l.shut) { const bool done = l.done; l = JournalLog{}; l.done = done; }   // the round is played once more
    return &l;
}

bool Game::journalHas(int e) const {
    if (e == 0 || jAll_) return true;
    static const int kFirst[12] = { 0, 1, 2, 4, 5, 6, 9, 11, 12, 15, 18, 99 };
    const int round = std::min(e, 10);
    if (journalLog_[game_][round].done) return true;
    if (round == 10) return false;
    for (const auto& s : saves_[game_]) if (s.used && s.stage >= kFirst[round + 1]) return true;   // saves older than the journal
    return false;
}

void Game::journalLoad() {
    journalFree();
    jWest_ = westernMode_; jLang_ = lang_;
    const char* side = westernMode_ ? "/west/" : "/orig/";
    jBook_ = assets_.loadPicture(r_, assetDir_ + side + "JOURNAL.rgba");
    jCover_ = assets_.loadPicture(r_, assetDir_ + side + "JOURNAL_C.rgba");
    jPen_ = assets_.loadPicture(r_, assetDir_ + "/JOURNAL_PEN.rgba");
    if (!jFont_.ok()) jFont_.load(r_, assetDir_ + "/journal_font.rgba", assetDir_ + "/meta/journal_font.txt");
    if (platform::traits().shrinksPictures) {
        jFont_.setScaleMode(SDL_ScaleModeLinear);         // thin strokes must not fall between the lines of the screen
        for (SDL_Texture* t : { jBook_, jCover_, jPen_ }) if (t) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    }
}

void Game::journalFree() {
    for (SDL_Texture** t : { &jBook_, &jCover_, &jPen_, &jPage_.pic, &jOld_.pic }) { if (*t) SDL_DestroyTexture(*t); *t = nullptr; }
    // The page she writes on is painted by the card. Where there is memory it stays: on the Vita the next picture took its place, and the emulator showed the paper in it.
    if (jLeaf_ && platform::traits().oneEdition) { SDL_DestroyTexture(jLeaf_); jLeaf_ = nullptr; }
    jCompose_ = true;
}

void Game::journalPage(int e, bool fresh) {
    if (jOld_.pic) SDL_DestroyTexture(jOld_.pic);
    jOld_ = std::move(jPage_);                           // the leaf that turns still shows it
    jPage_ = JournalPage{};
    assets_.speakJapanese(r_, assetDir_, lang_ == Lang::JA);                    // the page may open before the first frame
    jFont_.brush = ja::on && assets_.bookJa.ok() ? &assets_.bookJa : nullptr;
    if (jFont_.brush && platform::traits().shrinksPictures) assets_.bookJa.setScaleMode(SDL_ScaleModeLinear);
    JournalPage& p = jPage_;
    p.entry = std::clamp(e, 0, 11);
    char nm[32]; std::snprintf(nm, sizeof(nm), "/JOURNAL_%02d.rgba", p.entry);
    p.pic = assets_.loadPicture(r_, assetDir_ + nm);
    if (p.pic && platform::traits().shrinksPictures) SDL_SetTextureScaleMode(p.pic, SDL_ScaleModeLinear);
    int letters = 0;
    std::istringstream pars(jrn::script(assetDir_).entry[p.entry].body[lang_ == Lang::PL]);
    for (std::string par; std::getline(pars, par, '|');) {
        if (!p.lines.empty()) p.lines.push_back("");
        if (ja::on && ja::written(ja::say(par))) {       // sixteen letters of 16 dots a line; a last line of a few letters takes some from the lines above
            constexpr int SMALL = 12;                    // what `font` counts a letter as
            std::vector<std::string> best = assets_.font.wrap(par, 16 * SMALL);
            for (int n = 15; n >= 13 && best.size() > 1 && jrn::letters(best.back()) < 5; --n) {
                std::vector<std::string> t = assets_.font.wrap(par, n * SMALL);
                if (t.size() != best.size()) break;
                best = std::move(t);
            }
            for (std::string& s : best) p.lines.push_back(std::move(s));
            continue;
        }
        std::istringstream words(par);
        std::string ln;
        for (std::string w; words >> w;) {
            const std::string t = ln.empty() ? w : ln + " " + w;
            if (!ln.empty() && jFont_.measureWidth(t) > jrn::COL_W) { p.lines.push_back(ln); ln = w; } else ln = t;
        }
        p.lines.push_back(ln);
    }
    for (const auto& l : p.lines) letters += jrn::letters(l);
    jLetters_ = letters;
    jCount_ = fresh ? 0.0f : 99.0f;
    jWritten_ = fresh ? 0.0f : (float)letters;
    jTick_ = 0.0f;
    jCompose_ = true;
}

void Game::openJournal(int entry, bool fresh, GameState back) {
    journalLoad();
    jFresh_ = fresh; jBack_ = back; jPhase_ = 0; jT_ = 0.0f;
    journalPage(entry, fresh);
    menu_.clear();
    state_ = GameState::JOURNAL;
    syncMusic();
    audio_.playSfx(SfxId::SSG_28);
}

bool Game::openRoundJournal(int round) {
    JournalLog& l = journalLog_[game_][std::clamp(round, 1, 10)];
    l.done = l.shut = true; l.score = player_.score;
    writeSaveFile();
    if (origPhysics_ || round >= 10) return false;      // after the last boss the ending comes at once, its pages wait in the book
    if ((round == 4 || round == 9) && !jSceneSeen_) return false;      // she writes of the fall / of what Gateau told her: that scene comes first, see finishVisual
    openJournal(round, true, GameState::JOURNAL);
    return true;
}

static constexpr float kJrnRow = 0.42f;                 // Doom: one row after another
static int jrnRows() { return 5; }

void Game::updateJournal(float dt) {
    if (jWest_ != westernMode_ || jLang_ != lang_) {     // edition or language changed over the open book
        const float c = jCount_, w = jWritten_;
        const int e = jPage_.entry;
        journalLoad(); journalPage(e, jFresh_);
        jCount_ = c; jWritten_ = std::min(w, (float)jLetters_);
    }
    jT_ += dt;
    const bool paper = audio_.sfxUsesUltimaChip();
    const auto at = [&](int phase, float when) { return jPhase_ == phase && jT_ >= when && jT_ - dt < when; };
    if (at(0, jrn::LIFT)) audio_.playSfx(paper ? SfxId::BOOK_OPEN : SfxId::SSG_12);      // it lands and the cover lifts
    if (paper && (at(0, jrn::LEAVES) || at(2, jrn::TURN))) audio_.playSfx(SfxId::BOOK_FLIP);      // the two leaves after the cover; the leaf that is turned
    if (paper && at(3, jrn::RUSTLE)) audio_.playSfx(SfxId::BOOK_FLIP, 1.15f, 0.6f);      // the leaves fall back first
    if (at(3, jrn::THUD)) audio_.playSfx(paper ? SfxId::BOOK_CLOSE : SfxId::SSG_12);     // the cover meets them
    if (jPhase_ == 0 && jT_ >= jrn::OPEN_T) { jPhase_ = 1; jT_ = 0.0f; }
    else if (jPhase_ == 2) {
        if (jT_ >= jrn::TURN_T) { jPhase_ = 1; jT_ = 0.0f; }
    } else if (jPhase_ == 3 && jT_ >= jrn::CLOSE_T) {
        journalFree();
        jAll_ = false;
        if (jFresh_ && jSceneSeen_) { jSceneSeen_ = false; startRoad(visualNextMap_); }
        else if (jFresh_) enterRound(jRound_ + 1);
        else { state_ = jBack_; syncMusic(); }
        return;
    }
    if (jPhase_ != 1 || !jFresh_) return;
    const float all = kJrnRow * jrnRows() + 0.35f;
    if (jCount_ < all) {
        const float was = jCount_;
        jCount_ += dt;
        jTick_ += dt;
        if (jCount_ < kJrnRow * jrnRows() && jTick_ > 0.07f) { jTick_ = 0.0f; audio_.playSfx(SfxId::SSG_13); }
        if (was < all && jCount_ >= all) audio_.playSfx(SfxId::SSG_12);   // the seal
        return;
    }
    jCount_ += dt;
    if (jWritten_ < (float)jLetters_ && jCount_ > all + 0.5f) {
        const int was = (int)jWritten_;
        jWritten_ = std::min((float)jLetters_, jWritten_ + dt * jrn::CPS);
        if ((int)jWritten_ / 4 != was / 4) audio_.playQuiet(SfxId::STEP_GRASS_1, 0.10f, 1.7f);   // the point on the paper (UltimaChip R only)
    }
}

void Game::journalKey(int dir, bool ok, bool back) {
    if (jPhase_ != 1) { if (jPhase_ == 0 && (ok || back)) jT_ = jrn::OPEN_T; return; }
    if (jFresh_) {
        if (!ok && !back) return;
        const float all = kJrnRow * jrnRows() + 0.35f;
        if (jCount_ < all) { jCount_ = all; audio_.playSfx(SfxId::SSG_12); return; }
        if (jWritten_ < (float)jLetters_) { jWritten_ = (float)jLetters_; return; }
    } else if (dir) {
        int e = jPage_.entry + dir;
        while (e >= 0 && e < 12 && !journalHas(e)) e += dir;
        if (e < 0 || e > 11) return;
        jDir_ = dir; jPhase_ = 2; jT_ = 0.0f;
        journalPage(e, false);
        if (!audio_.sfxUsesUltimaChip()) audio_.playSfx(SfxId::MENU_MOVE);
        return;
    }
    if (ok || back) { jPhase_ = 3; jT_ = 0.0f; jCompose_ = true; if (!audio_.sfxUsesUltimaChip()) audio_.playSfx(SfxId::MENU_OK); }
}

// The spread as it lies: the left page of one entry, the right page of another.
void Game::journalSpread(const JournalPage& lp, const JournalPage& rp, bool leafOnly) {
    const bool pl = lang_ == Lang::PL;
    SDL_RenderCopy(r_, jBook_, nullptr, nullptr);
    const SDL_Color ink{ 56, 32, 16, 255 }, red{ 120, 24, 24, 255 }, pale{ 152, 112, 64, 255 };
    // ---- left: the entry
    const std::string& title = jrn::script(assetDir_).entry[std::clamp(lp.entry, 0, 11)].title[pl];
    const int mx = jrn::LEFT_X + jrn::COL_W / 2, tw = jFont_.measureWidth(title) / 2 + 14;
    jFont_.drawText(r_, title, mx, 48, red, CardFont::CENTER);
    SDL_SetRenderDrawColor(r_, pale.r, pale.g, pale.b, 255);
    SDL_RenderDrawLine(r_, mx - tw, 57, mx - 5, 57); SDL_RenderDrawLine(r_, mx + 5, 57, mx + tw, 57);
    for (int i = -2; i <= 2; ++i) SDL_RenderDrawLine(r_, mx - 2 + std::abs(i), 57 + i, mx + 2 - std::abs(i), 57 + i);
    int left = jFresh_ ? (int)jWritten_ : 1 << 20, y = jrn::FIRST_LINE, px = jrn::LEFT_X, py = jrn::FIRST_LINE;
    for (const auto& l : lp.lines) {
        if (l.empty()) { y += jrn::GAP; continue; }
        if (left <= 0) break;
        const int n = jrn::letters(l);
        const std::string s = left < n ? jrn::firstLetters(l, left) : l;
        jFont_.drawText(r_, s, jrn::LEFT_X, y, ink);
        px = jrn::LEFT_X + jFont_.measureWidth(s); py = y;
        left -= n; y += jrn::LINE;
    }
    // ---- right: the engraving and the round in numbers
    const bool numbers = rp.entry >= 1 && rp.entry <= 10;
    const int cx = jrn::RIGHT_X + jrn::COL_W / 2 - 12;
    if (rp.pic) { const SDL_Rect d{ cx - 120, numbers ? 32 : 116, 240, 120 }; SDL_RenderCopy(r_, rp.pic, nullptr, &d); }
    if (numbers) {
        const JournalLog& l = journalLog_[game_][rp.entry];
        const bool have = l.time > 0.5f;
        static const char* kName[10][2] = { { "The Ruined Village", "Zrujnowana wioska" }, { "The Graveyard", "Cmentarz" }, { "The Chapel", "Kaplica" }, { "The Upper Chapel", "Górna część kaplicy" },
            { "The Underground Cave", "Podziemna jaskinia" }, { "The Water Gate", "Wodna brama" }, { "The Red Sunset", "Czerwony zachód" }, { "The Tower of Destiny", "Wieża przeznaczenia" },
            { "The Outer Keep", "Zewnętrzna twierdza" }, { "The Castle", "Zamek" } };
        jFont_.drawText(r_, kName[rp.entry - 1][pl], cx, 180, red, CardFont::CENTER);
        static const char* kRow[5][2] = { { "Time", "Czas" }, { "Monsters slain", "Pokonane potwory" }, { "Deaths", "Śmierci" }, { "Finds", "Znaleziska" }, { "Score", "Punkty" } };
        const int v[5] = { (int)l.time, l.kills, l.deaths, l.finds, l.score };
        if (!have) {                                    // a round played before there was a journal
            static const char* kNone[2][2] = { { "I kept no count that night.", "Tej nocy nie liczyłam." }, { "I am still standing.", "Ważne, że stoję." } };
            for (int i = 0; i < 2; ++i) jFont_.drawText(r_, kNone[i][pl], cx, 244 + i * jrn::LINE, ink, CardFont::CENTER);
        }
        for (int i = 0; have && i < 5; ++i) {
            const int yy = 212 + i * 25;
            const float u = std::clamp(jCount_ / kJrnRow - (float)i, 0.0f, 1.0f);
            if (u <= 0.0f) break;
            char b[24];
            const int n = (int)std::lround((double)v[i] * u);
            if (i == 0) std::snprintf(b, sizeof(b), "%d:%02d", n / 60, n % 60);
            else std::snprintf(b, sizeof(b), "%d", n);
            const int x0 = jrn::RIGHT_X + 4, x1 = jrn::RIGHT_X + jrn::COL_W - 28;
            jFont_.drawText(r_, kRow[i][pl], x0, yy, ink);
            jFont_.drawText(r_, b, x1, yy, ink, CardFont::RIGHT);
            SDL_SetRenderDrawColor(r_, pale.r, pale.g, pale.b, 255);
            for (int x = (x0 + jFont_.measureWidth(kRow[i][pl]) + 8 + 5) / 6 * 6; x < x1 - jFont_.measureWidth(b) - 6; x += 6) { const SDL_Rect d{ x, yy - 1, 2, 2 }; SDL_RenderFillRect(r_, &d); }
        }
        const float st = jCount_ - (kJrnRow * jrnRows() + 0.35f);
        if (st >= 0.0f) {                               // red wax, the plaque of the round pressed into it
            const int k = st < 0.05f ? 3 : st < 0.10f ? 1 : 0, R = 21 + k * 5, sx = cx, sy = 346;
            const auto disc = [&](int ox, int oy, int rad, SDL_Color c, bool rough) {
                SDL_SetRenderDrawColor(r_, c.r, c.g, c.b, 255);
                for (int j = -rad; j <= rad; ++j) {
                    const int e = rough ? (int)std::lround(1.6f * std::sin(j * 0.55f + 1.0f) + 1.1f * std::sin(j * 0.23f)) : 0;
                    const int w = (int)std::sqrt((float)(rad * rad - j * j));
                    SDL_RenderDrawLine(r_, sx + ox - w - e, sy + oy + j, sx + ox + w + e / 2, sy + oy + j);
                }
            };
            disc(2, 3, R, { 176, 136, 88, 255 }, true);
            disc(0, 0, R, { 88, 8, 8, 255 }, true); disc(-1, -1, R - 2, { 152, 24, 24, 255 }, true);
            disc(0, 0, R - 6, { 88, 8, 8, 255 }, false); disc(1, 1, R - 7, { 120, 16, 16, 255 }, false);
            if (!wmIcons_) wmIcons_ = wmicon::sheet(r_);
            if (wmIcons_) { const SDL_Rect s = wmicon::plaque(rp.entry - 1), d{ sx - 11, sy - 11, 22, 22 }; SDL_RenderCopy(r_, wmIcons_, &s, &d); }
        }
    }
    if (leafOnly) return;
    if (jPen_ && jPhase_ == 1 && jFresh_ && jWritten_ < (float)jLetters_ && jCount_ > kJrnRow * jrnRows() + 0.6f) {
        const int hop = ((int)(jWritten_ * 0.5f) & 1) * 2;
        const SDL_Rect d{ px + 1, py - 47 - hop, 40, 48 };
        SDL_RenderCopy(r_, jPen_, nullptr, &d);
    }
    if (!jFresh_ && jPhase_ == 1) {                     // which way there is more to read
        bool prev = false, next = false;
        for (int e = 0; e < 12; ++e) if (journalHas(e)) { prev |= e < jPage_.entry; next |= e > jPage_.entry; }
        const int b = ((int)(jT_ * 3.0f) & 1);
        SDL_SetRenderDrawColor(r_, red.r, red.g, red.b, 255);
        for (int i = 0; i < 6; ++i) {
            if (prev) SDL_RenderDrawLine(r_, 30 - b + i, 366 - i, 30 - b + i, 366 + i);
            if (next) SDL_RenderDrawLine(r_, 609 + b - i, 366 - i, 609 + b - i, 366 + i);
        }
    }
}

void Game::renderJournal() {
    SDL_SetRenderDrawColor(r_, 0, 0, 0, 255);
    SDL_RenderClear(r_);
    if (!jBook_) return;
    if (jPhase_ == 1) { journalSpread(jPage_, jPage_, false); return; }
    // what moves is a picture of the pages: made once for every opening, turn and shutting
    const bool fwd = jDir_ > 0;
    if (jCompose_) {
        if (!jLeaf_) {
            jLeaf_ = platform::pageTarget(r_, 640, 400);
            if (jLeaf_) SDL_SetTextureBlendMode(jLeaf_, SDL_BLENDMODE_BLEND);
        }
        if (jLeaf_) {
            SDL_Texture* prev = SDL_GetRenderTarget(r_);
            SDL_SetRenderTarget(r_, jLeaf_);
            SDL_SetRenderDrawColor(r_, 0, 0, 0, 0);
            SDL_RenderClear(r_);
            if (jPhase_ == 2) journalSpread(fwd ? jPage_ : jOld_, fwd ? jOld_ : jPage_, true); else journalSpread(jPage_, jPage_, true);
            SDL_SetRenderTarget(r_, prev);
        }
        jCompose_ = false;
    }
    SDL_Texture* page = jLeaf_ ? jLeaf_ : jBook_;
    constexpr float PI = 3.14159265f;
    if (jPhase_ == 2) {                                 // the leaf goes over, printed on both sides
        journalSpread(fwd ? jOld_ : jPage_, fwd ? jPage_ : jOld_, true);
        const float u = jrn::ease(jT_ / jrn::TURN_T), th = PI * (fwd ? u : 1.0f - u);
        const float reach = jrn::tip(300.0f, th);       // its shadow on the page below
        SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND);
        for (int i = 0; i < 3; ++i) {
            const int e = (int)(reach * (1.0f + 0.05f * i)) + (reach > 0.0f ? 5 : -5) * i;
            const SDL_Rect d{ e > 0 ? 320 : 320 + std::max(e, -298), 21, std::min(std::abs(e), 298), 360 };
            SDL_SetRenderDrawColor(r_, 40, 20, 8, 34);
            SDL_RenderFillRect(r_, &d);
        }
        jrn::sheet(r_, { page, 320, 20 }, { page, 320, 20 }, 300, 362, 20.0f, 320.0f, th, (fwd ? 1.5f : -1.5f) * std::sin(u * PI));
        return;
    }
    // The book flies up out of the dark, turning, lands with its cover up, and falls open: the cover first, two leaves after it.
    const float T = jPhase_ == 0 ? std::min(jT_ / jrn::OPEN_T, 1.0f) : 1.0f - std::min(jT_ / jrn::CLOSE_T, 1.0f);
    if (T < 0.36f) {
        const float u = T / 0.36f, z = 6.0f * (1.0f - u) * (1.0f - u) + 1.0f;
        const float w = 312.0f / z, h = 382.0f / z;
        const SDL_FRect d{ 320.0f - w / 2, 199.0f + 90.0f * (1.0f - u) - h / 2, w, h };
        if (jCover_) SDL_RenderCopyExF(r_, jCover_, nullptr, &d, 400.0 * (1.0 - u) * (1.0 - u), nullptr, SDL_FLIP_NONE);
        return;
    }
    const float u = (T - 0.36f) / 0.64f;
    const float spine = 164.0f + 156.0f * jrn::ease(u / 0.75f);
    const SDL_Rect s{ 320, 0, 312, 400 };
    const SDL_FRect d{ spine, 0.0f, 312.0f, 400.0f };
    if (u > 0.02f) SDL_RenderCopyF(r_, page, &s, &d);
    float th[3], cu[3];
    for (int i = 0; i < 3; ++i) {
        const float x = std::clamp((u - 0.04f - 0.13f * i) / 0.68f, 0.0f, 1.0f), v = jPhase_ == 3 ? 1.0f - (1.0f - x) * (1.0f - x) : jrn::ease(x);      // shutting it falls, faster and faster, and stops with a thud
        th[i] = PI * v; cu[i] = i ? 1.3f * std::sin(v * PI) : 0.0f;
    }
    const auto one = [&](int i) {
        if (i == 0) jrn::sheet(r_, { jCover_, 0, 0 }, { jBook_, 320, 8 }, 312, 382, 8.0f, spine, th[0], 0.0f);
        else jrn::sheet(r_, { jBook_, 320, 20 }, { i == 2 ? page : jBook_, 320, 20 }, 300, 362, 20.0f, spine, th[i], cu[i]);
    };
    for (int i = 2; i >= 0; --i) if (th[i] <= PI / 2) one(i);       // still at the right: the cover on top
    for (int i = 0; i < 3; ++i) if (th[i] > PI / 2) one(i);         // gone over: the cover at the bottom
}
