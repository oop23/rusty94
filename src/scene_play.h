// Small scenes between the rounds, read from assets/scripts/scenes/<name>.tsv (the rests at the camp fire, T155). A strip of 640 x 296
// pixels between two black bars, dot for dot as in the game; it moves up when the box of every other talk opens under it. One line, one command, fields
// parted by tabs; # starts a remark; positions in pixels of the picture (800 x 296: 160 to spare for the camera).
// What is seen:
//   LAYER   file  depth [pictures ticks a,b,..] a plane, 1 = moves with the camera, 0 = stands far away; pictures lie one under another
//   SPRITE  file  w h  x y  depth  ticks  a,b,..   cells w x h, row after row, shown in the order a,b,.. (a*30: thirty times)
//   DRIFT   pixels a second                     the LAYER above goes by itself (clouds, mist) and joins its own other end
//   FALL    pixels a second                     the picture of the SPRITE above runs down and round (falling water)
//   WAVE    from  to  pixels                    lines from..to of the LAYER above slide to and fro, each on its own (water)
//   STARS, FLIES, LEAVES, DROPS, BATS, RAIN  n  x y w h  depth  rrggbb     n small things in this field: they twinkle, glow, fall, drip, fly, pour
//   GO      seconds  x  y  [soft]               the SPRITE above has moved so far from its place by then (counted from the start of its pose,
//                                               without WHEN from the start of the scene); several of them make a way
//   FIRE    x y                                 sparks and smoke rise from here, and the fire is heard
//   IN, OUT ticks  a,b,..                       cells of the SPRITE above, shown once when its pose begins / ends
//   WHEN    pose,pose,..                        the parts below it are there only in these poses (WHEN alone: always)
// What happens, one after another:
//   CAM     x  seconds                          the camera glides there; the next step does not wait for it
//   SWAY    pixels  seconds                     (no step) having come to rest, the camera wanders back so far and returns, on and on
//   DO      pose  seconds                       she is busy with something (the first one of a scene lasts FADE longer: the picture comes up meanwhile)
//   SAY     pose  polish  english               the box: letter by letter, waits for a button or goes on by itself (AUTO); | parts pages
//   NIGHT   pose                                the picture goes dark and comes back with another pose: time passes
//   MENU    pose                                the menu of the camp; "rest" goes on with the steps under it, then the scene ends
//   GLOW    picture w h x y [depth]             light of the fire over the layer before it: cells w x h, laid on by addition, breathing
//   MUSE    pose                                as SAY, with a thought from thoughts.tsv that fits how the hunt went
//   ROUND   n                                   (no step) the round that has just ended
//   CUE     sound  volume  pitch                (no step) a sound: bell, wings; toll: the clock strikes, "pitch" times, on through the steps that follow; magic: the one of the game, as it is (volume and pitch are not used)
//   STEPS   ground volume  pitch  cels          her footsteps, after a SPRITE: heard in the tick in which one of these cels comes; ground: hall gravel wet grass; thread: not a step, a thread drawn through leather
//   CARD                                        the picture goes dark: The End, and the hunt in numbers
// How it is played (no steps): SHORT = any button ends it; TUNE rest|map|still; AIR wind|cave|rain volume [seconds between drips], after WHEN only in those poses
// SAY may name another speaker and his portrait after the texts (the box of Rusty otherwise): SAY pose polish english NAME gateau
// What she says when the player chooses "reflect" stands in thoughts.tsv too, with its conditions.
// Included by game.cpp only.
#pragma once
namespace scn {
inline std::vector<std::string> fields(const std::string& line, char by = '\t') {
    std::vector<std::string> c(1);
    for (char ch : line) if (ch == by) c.emplace_back(); else if (ch != '\r') c.back() += ch;
    return c;
}
constexpr float FADE = 0.9f, TICK = 1.0f / 14.1f, HOLD = 0.7f;
constexpr int HIGH = 8, MID = 52, PW = 640, PH = 296, BOX = 312;
}

// What is seen and what happens, read from the file of a scene.
bool Game::readScene(const std::string& name) {
    std::ifstream f(gamedir::at(assetDir_ + "/scripts/scenes/" + name + ".tsv"));
    if (!f) return false;
    closeScene();
    scTitle_ = name == "title";
    scTall_ = sceneTall();
    std::map<std::string, SDL_Texture*> have;
    auto pic = [&](const std::string& n) {
        if (have.count(n)) return have[n];
        SDL_Texture* t = scenePicture(n);
        if (t) { scTex_.push_back(t); scNames_.push_back(n); }
        return have[n] = t;
    };
    auto num = [](const std::vector<std::string>& c, size_t i, float d = 0.0f) { return i < c.size() && !c[i].empty() ? (float)std::atof(c[i].c_str()) : d; };
    auto cells = [](const std::string& list) {                          // "0*30,2,1"
        std::vector<int> v;
        for (const auto& s : scn::fields(list, ',')) { const size_t x = s.find('*'); v.insert(v.end(), x == std::string::npos ? 1 : (size_t)std::max(1, std::atoi(s.c_str() + x + 1)), std::atoi(s.c_str())); }
        return v;
    };
    std::vector<std::string> when;
    for (std::string line; std::getline(f, line);) {
        const auto c = scn::fields(line);
        if (c[0] == "LAYER" && c.size() >= 3) {
            ScenePart p; p.when = when; p.tex = pic(c[1]); p.depth = num(c, 2); p.count = std::max(1, (int)num(c, 3, 1)); p.ticks = std::max(1, (int)num(c, 4, 1));
            if (!p.tex) continue;
            SDL_QueryTexture(p.tex, nullptr, nullptr, &p.w, &p.h); p.h = p.h * (scTall_ ? 2 : 1) / p.count;
            if (c.size() > 5) { p.seq = cells(c[5]); for (int& i : p.seq) i = std::clamp(i, 0, p.count - 1); }
            else for (int i = 0; i < p.count; ++i) p.seq.push_back(i);
            scParts_.push_back(p);
        } else if (c[0] == "SPRITE" && c.size() >= 9) {
            ScenePart p; p.when = when; p.tex = pic(c[1]); p.cells = true;
            p.w = std::max(1, (int)num(c, 2)); p.h = (int)num(c, 3); p.x = (int)num(c, 4); p.y = (int)num(c, 5); p.depth = num(c, 6); p.ticks = std::max(1, (int)num(c, 7, 1));
            p.seq = cells(c[8]);
            if (!p.tex) continue;
            int tw = 0; SDL_QueryTexture(p.tex, nullptr, nullptr, &tw, nullptr); p.count = std::max(1, tw / p.w);
            scParts_.push_back(p);
        } else if ((c[0] == "IN" || c[0] == "OUT") && c.size() >= 3 && !scParts_.empty()) {
            ScenePart& p = scParts_.back(); const bool in = c[0] == "IN";
            (in ? p.inTicks : p.outTicks) = std::max(1, (int)num(c, 1, 1));
            for (const auto& v : scn::fields(c[2], ',')) (in ? p.in : p.out).push_back(std::atoi(v.c_str()));
        } else if (c[0] == "GO" && c.size() >= 4 && !scParts_.empty()) scParts_.back().way.push_back({ num(c, 1), num(c, 2), num(c, 3), c.size() > 4 && c[4] == "soft" });
        else if (c[0] == "STEPS" && c.size() >= 5 && !scParts_.empty()) {
            ScenePart& p = scParts_.back(); p.land = cells(c[4]); p.stepGain = num(c, 2); p.stepPitch = num(c, 3, 1.0f);
            p.step = c[1] == "hall" ? SfxId::STEP_HALL_1 : c[1] == "wet" ? SfxId::STEP_WET_1 : c[1] == "grass" ? SfxId::STEP_GRASS_1 : c[1] == "thread" ? SfxId::CLIMB_ROPE_1 : SfxId::STEP_GRAVEL_1;
        }
        else if (c[0] == "SHORT") scShort_ = true;
        else if (c[0] == "TUNE" && c.size() >= 2) scTune_ = c[1] == "map" ? TrackId::WORLD_MAP : c[1] == "still" ? TrackId::COUNT : TrackId::REST;
        else if (c[0] == "AIR" && c.size() >= 3) scAirs_.push_back({ when, c[1] == "cave" ? SfxId::LOOP_CAVE_A : c[1] == "rain" ? SfxId::LOOP_RAIN : SfxId::LOOP_WIND, num(c, 2), num(c, 3) });
        else if (c[0] == "CUE" && c.size() >= 4) scSteps_.push_back({ 'Q', c[1], num(c, 2), num(c, 3), {} });
        else if (c[0] == "CARD") scSteps_.push_back({ 'K', "", 0.0f, 0.0f, {} });
        else if (c[0] == "DRIFT" && !scParts_.empty()) scParts_.back().drift = num(c, 1);
        else if (c[0] == "FALL" && !scParts_.empty()) scParts_.back().fall = num(c, 1);
        else if (c[0] == "WAVE" && c.size() >= 4 && !scParts_.empty()) { ScenePart& p = scParts_.back(); p.wave0 = (int)num(c, 1); p.wave1 = (int)num(c, 2); p.amp = num(c, 3); }
        else if (c[0] == "SWAY") { scSway_ = num(c, 1); scSwaySecs_ = std::max(1.0f, num(c, 2, 40.0f)); }
        else if ((c[0] == "STARS" || c[0] == "FLIES" || c[0] == "LEAVES" || c[0] == "DROPS" || c[0] == "BATS" || c[0] == "RAIN") && c.size() >= 8) {
            ScenePart p; p.when = when; p.kind = c[0][0]; p.count = (int)num(c, 1); p.x = (int)num(c, 2); p.y = (int)num(c, 3); p.w = std::max(1, (int)num(c, 4)); p.h = std::max(1, (int)num(c, 5)); p.depth = num(c, 6);
            const unsigned v = (unsigned)std::strtoul(c[7].c_str(), nullptr, 16);
            p.col = { (Uint8)(v >> 16), (Uint8)(v >> 8), (Uint8)v, 255 }; p.seq.assign(1, 0);
            scParts_.push_back(p);
        } else if (c[0] == "WHEN") { when.clear(); if (c.size() > 1 && !c[1].empty()) when = scn::fields(c[1], ','); }
        else if (c[0] == "GLOW" && c.size() >= 6) {
            ScenePart p; p.when = when; p.tex = pic(c[1]); p.glow = true; p.depth = num(c, 6, 1.0f);
            p.w = std::max(1, (int)num(c, 2)); p.h = (int)num(c, 3); p.x = (int)num(c, 4); p.y = (int)num(c, 5);
            if (!p.tex) continue;
            int tw = 0, th = 0; SDL_QueryTexture(p.tex, nullptr, nullptr, &tw, &th);
            p.count = std::max(1, tw / p.w); p.seq.assign((size_t)(p.count * (th * (scTall_ ? 2 : 1) / std::max(1, p.h))), 0);
            SDL_SetTextureBlendMode(p.tex, SDL_BLENDMODE_ADD);
            scParts_.push_back(p);
        } else if (c[0] == "FIRE") { scFire_ = true; scFireX_ = num(c, 1); scFireY_ = num(c, 2); scSmoke_ = pic("CAMP_SMOKE"); }
        else if (c[0] == "CAM") scSteps_.push_back({ 'C', "", num(c, 2, 1.0f), num(c, 1), {} });
        else if (c[0] == "DO" && c.size() >= 3) scSteps_.push_back({ 'D', c[1], num(c, 2), 0.0f, {} });
        else if (c[0] == "SAY" && c.size() >= 4) scSteps_.push_back({ 'S', c[1], 0.0f, 0.0f, { c[3], c[2] }, c.size() > 4 ? c[4] : "", c.size() > 5 ? c[5] : "" });
        else if (c[0] == "NIGHT" && c.size() >= 2) scSteps_.push_back({ 'N', c[1], scn::FADE * 2 + scn::HOLD, 0.0f, {} });
        else if (c[0] == "MENU" && c.size() >= 2) scSteps_.push_back({ 'M', c[1], 0.0f, 0.0f, {} });
        else if (c[0] == "MUSE" && c.size() >= 2) scSteps_.push_back({ 'S', c[1], 1.0f, 0.0f, {} });
        else if (c[0] == "ROUND") scRound_ = std::clamp((int)num(c, 1, 1), 1, 10);
    }
    return !scParts_.empty();
}

// While the picture of the round stands, a thread of its own reads what comes next: the journal, the camp and the roads of the map.
void Game::readAheadForRound() {
    static const int kActOfMap[21] = { 0, 1, 2, 2, 3, 4, 5, 5, 5, 6, 6, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10 };
    const std::string west = assetDir_ + "/west/", side = westernMode_ ? west : assetDir_ + "/orig/";
    std::vector<Assets::Ahead> list;
    int next = 0;
    auto scene = [&](const std::string& name) {                       // the pictures of a scene of the West
        if (!westernMode_ || origPhysics_) return;
        std::ifstream f(gamedir::at(assetDir_ + "/scripts/scenes/" + name + ".tsv"));
        std::vector<std::string> seen;
        for (std::string line; std::getline(f, line);) {
            const auto c = scn::fields(line);
            const std::string n = c.size() > 1 && (c[0] == "LAYER" || c[0] == "SPRITE" || c[0] == "GLOW") ? c[1] : c[0] == "FIRE" ? "CAMP_SMOKE" : "";
            if (n.empty() || std::find(seen.begin(), seen.end(), n) != seen.end()) continue;
            seen.push_back(n);
            list.push_back({ west + n + (sceneTall() ? "t.rgba" : ".rgba") });
        }
    };
    if (state_ == GameState::STAGE_CLEAR) {
        const int round = kActOfMap[std::clamp(currentStage_, 1, 20)];
        next = round + 1;
        if (next > 10) return;
        if (!origPhysics_) {
            char page[32]; std::snprintf(page, sizeof(page), "/JOURNAL_%02d.rgba", round);
            for (const std::string& n : { side + "JOURNAL.rgba", side + "JOURNAL_C.rgba", assetDir_ + "/JOURNAL_PEN.rgba", assetDir_ + page }) list.push_back({ n });
        }
        if (next <= 8 && next % 2 == 0) scene("camp" + std::to_string(next / 2));
    } else if (state_ == GameState::VISUAL && visual_.scene() != 6) {
        next = kActOfMap[std::clamp(visualNextMap_, 1, 20)];
        scene("road" + std::to_string(next - 1));
    } else if (state_ == GameState::CUTSCENE && cutsceneIsEnding_) { scene("after"); assets_.readAhead(std::move(list)); return; }
    else if (state_ == GameState::CUTSCENE && !cutsceneIsEnding_) next = kActOfMap[std::clamp(cutsceneNextMap_, 1, 20)];
    else return;
    if (next >= 1 && next <= 8) for (int k = std::max(1, next - 1); k <= next; ++k) list.push_back({ side + "WMPATH" + std::to_string(k) + ".rgba", true });
    if (platform::traits().oneEdition) list.push_back({ side + (next <= 8 ? "WORLDMAP.rgba" : "MAPCAS.rgba") });
    assets_.readAhead(std::move(list));
}

// The picture behind the main menu (West): the parts of scenes/title.tsv; it is there as long as the menu is.
bool Game::titleScene() {
    if (scTitle_) return true;
    if (!readScene("title")) { closeScene(); return false; }
    scT_ = 0.0f;
    scCam_[0] = scCam_[1] = scSteps_.empty() ? 0.0f : scSteps_[0].x; scCam_[2] = 1.0f; scCam_[3] = 0.0f;
    return true;
}

void Game::drawTitleScene() {
    drawSceneParts(sceneCam(), 0, 400, 0);
    if (scT_ < scn::FADE) { const SDL_Rect all{ 0, 0, 640, 400 }; fadePalette(r_, &all, true, 1.0f - scT_ / scn::FADE); }
}

bool Game::openScene(const std::string& name, int nextMap, GameState back) {
    if (!westernMode_ || origPhysics_) return false;        // of the Western edition only: the Eastern one and the PC-98 rules keep the way of 1993
    if (!readScene(name)) { closeScene(); return false; }
    std::ifstream tf(gamedir::at(assetDir_ + "/scripts/scenes/thoughts.tsv"));
    for (std::string line; std::getline(tf, line);) {
        const auto c = scn::fields(line);
        if (c[0] == "THINK" && c.size() >= 4) scThink_.push_back({ 'S', c[1], 0.0f, 0.0f, { c[3], c[2] } });       // pose: the conditions
    }
    if (std::getenv("RUSTY_VISAUTO")) visualAuto_ = true;               // test
    scToldWas_ = told_[game_];
    scAsked_ = 0; scSaved_ = scRead_ = false;
    if (scSteps_.empty()) { closeScene(); return false; }
    scToll_ = 0; scT_ = scFlare_ = scLow_ = 0.0f; scLie_ = 1.0f; scNext_ = nextMap; scBack_ = back; scStep_ = -1;
    menu_.clear();
    state_ = GameState::SCENE;
    if (scSteps_[0].kind == 'C') { scCam_[0] = scCam_[1] = scSteps_[0].x; scStep_ = 0; }        // the first one only sets the camera
    sceneNext();
    syncMusic();
    return true;
}

// Camp fires have two sets of pictures: 400 lines for Ultra-HiRez, 200 lines (NAMEt) for the other picture modes. A small screen shrinks the
// fine ones. The main menu is always 640 x 400, as in 1993: the picture mode is a matter of the stages.
bool Game::sceneTall() const { return !scTitle_ && !platform::traits().shrinksPictures && !ultraHiRez(); }

SDL_Texture* Game::scenePicture(const std::string& n) {
    SDL_Texture* t = assets_.loadPicture(r_, assetDir_ + "/west/" + n + (scTall_ ? "t.rgba" : ".rgba"));
    if (t && platform::traits().shrinksPictures) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);
    return t;
}

// The picture mode was changed at the fire: the other set.
void Game::sceneReload() {
    scTall_ = sceneTall();
    for (size_t i = 0; i < scTex_.size(); ++i) {
        SDL_Texture* t = scenePicture(scNames_[i]);
        if (!t) continue;
        for (ScenePart& p : scParts_) if (p.tex == scTex_[i]) { p.tex = t; if (p.glow) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_ADD); }
        if (scSmoke_ == scTex_[i]) scSmoke_ = t;
        SDL_DestroyTexture(scTex_[i]); scTex_[i] = t;
    }
}

void Game::closeScene() {
    for (SDL_Texture* t : scTex_) SDL_DestroyTexture(t);
    scTex_.clear(); scNames_.clear(); scParts_.clear(); scSteps_.clear(); scThink_.clear(); scSparks_.clear();
    scFire_ = false; scSmoke_ = nullptr; scOut_ = -1.0f; scThinking_ = -1; scPose_.clear(); scPoseNext_.clear(); scLeave_ = -1.0f; scToTitle_ = false; scTitle_ = false; scShort_ = false; scTune_ = TrackId::REST; scAir_ = SfxId::COUNT; scAirs_.clear(); scAirGain_ = scDrip_ = scDripIn_ = 0.0f;
    for (float& v : scCam_) v = 0.0f;
    scSway_ = 0.0f;
}

// At the camp fire, or in the journal opened there: no way over to the look of 1993.
bool Game::westOnlyNow() {
    if (state_ != GameState::SCENE && !(state_ == GameState::JOURNAL && jBack_ == GameState::SCENE)) return false;
    showToast(lang_ == Lang::PL ? "TA SCENA JEST TYLKO W EDYCJI WEST" : "THIS SCENE BELONGS TO THE WEST EDITION");
    audio_.playSfx(SfxId::MENU_MOVE);
    return true;
}

bool Game::sceneMenu() const { return state_ == GameState::SCENE && scOut_ < 0.0f && scThinking_ < 0 && scStep_ >= 0 && scStep_ < (int)scSteps_.size() && scSteps_[scStep_].kind == 'M'; }

// How far a thought fits: -1 not at all, else more for every condition beyond the place.
int Game::thoughtFits(const std::string& conditions) const {
    if (conditions.empty()) return 0;
    JournalLog all;
    for (const JournalLog& l : journalLog_[game_]) { all.time += l.time; all.kills += l.kills; all.deaths += l.deaths; all.finds += l.finds; }
    const JournalLog& last = journalLog_[game_][scRound_];
    const std::time_t now = std::time(nullptr);
    const std::tm* d = std::localtime(&now);
    int subs = 0;
    for (int k = 1; k <= 5; ++k) subs += (player_.unlockedSubs >> k) & 1u;
    int fit = 0;
    for (const std::string& c : scn::fields(conditions, ',')) {
        const size_t at = c.find_first_of("=<>");
        if (at == std::string::npos) return -1;
        std::string name = c.substr(0, at);
        const bool one = name.size() > 1 && name[0] == 'r' && name != "read";
        const JournalLog& l = one ? last : all;
        if (one) name.erase(0, 1);
        float v = 0.0f;
        if (name == "camp") v = (float)((scRound_ + 1) / 2);
        else if (name == "deaths" || name == "kills" || name == "finds" || name == "time") {
            if (l.time <= 0.0f) return -1;                            // a game of an older build: nothing was noted down
            v = name == "deaths" ? (float)l.deaths : name == "kills" ? (float)l.kills : name == "finds" ? (float)l.finds : l.time / 60.0f;
        }
        else if (name == "lives") { if (difficulty_ == 0) return -1; v = (float)player_.lives; }        // endless on easy
        else if (name == "hearts") v = (float)player_.hearts;
        else if (name == "whip") v = (float)player_.whipLevel;
        else if (name == "owl") v = player_.hasOwl ? 1.0f : 0.0f;
        else if (name == "sub") v = (float)(int)player_.sub;
        else if (name == "subs") v = (float)subs;
        else if (name == "diff") v = (float)difficulty_;
        else if (name == "saved") v = scSaved_ ? 1.0f : 0.0f;
        else if (name == "read") v = scRead_ ? 1.0f : 0.0f;
        else if (name == "asked") v = (float)scAsked_;
        else if (name == "hour") v = d ? (float)d->tm_hour : 12.0f;
        else if (name == "month") v = d ? (float)(d->tm_mon + 1) : 0.0f;
        else if (name == "wday") v = d ? (float)d->tm_wday : 0.0f;
        else if (name == "day") v = d ? (float)((d->tm_mon + 1) * 100 + d->tm_mday) : 0.0f;
        else return -1;
        const float want = (float)std::atof(c.c_str() + at + 1);
        if (!(c[at] == '=' ? v == want : c[at] == '<' ? v < want : v > want)) return -1;
        fit += name == "camp" ? 1 : name == "saved" || name == "read" || name == "asked" || name == "day" ? 6 : 3;   // what has just happened comes first
    }
    return fit;
}

// The next thought: the best fitting ones of those she has not told in this game, one of them by chance.
int Game::sceneThink(bool situation) {
    static std::minstd_rand rng((unsigned)std::time(nullptr));        // its own dice: the ones of the game stay as they are
    if (scThink_.empty()) return -1;
    auto& told = told_[game_];
    auto id = [](const std::string& t) { uint32_t h = 2166136261u; for (unsigned char ch : t) h = (h ^ ch) * 16777619u; return h; };      // the english words name it
    std::vector<int> pick;
    const bool memory = !situation && (rng() >> 5) % 5 < 3;            // now a memory, now how things stand
    for (int round = 0; round < 12 && pick.empty(); ++round) {
        int best = situation && !round ? 2 : 0;
        for (int i = 0; i < (int)scThink_.size(); ++i) {
            if (std::find(told.begin(), told.end(), id(scThink_[i].text[0])) != told.end()) continue;
            int fit = thoughtFits(scThink_[i].pose);
            if (fit < 0) continue;
            fit = std::min(fit, 8) / 2;                               // 0 anywhere or only this place, 1 one condition, 2 place and situation, 3 the moment itself
            if (memory && fit < 3) fit = 0;                          // not always about numbers
            if (fit * 2 > best) { best = fit * 2; pick.clear(); }
            if (fit * 2 == best) pick.push_back(i);
        }
        if (pick.empty() && (round || !situation)) {                  // all that fits has been said: the oldest half may come again, never the last few
            told.erase(told.begin(), told.begin() + (std::ptrdiff_t)((told.size() + 1) / 2));
        }
    }
    if (pick.empty()) return -1;
    const int i = pick[(size_t)(rng() >> 3) % pick.size()];
    told.push_back(id(scThink_[i].text[0]));
    if (std::getenv("RUSTY_LOG_THINK")) std::fprintf(stderr, "[think] %s | %s\n", scThink_[i].pose.c_str(), scThink_[i].text[1].c_str());
    return i;
}

// The line in the box now, or nothing.
const Game::SceneStep* Game::sceneSays() const {
    if (scOut_ >= 0.0f || scStep_ < 0 || scStep_ >= (int)scSteps_.size()) return nullptr;
    const SceneStep* s = scThinking_ >= 0 ? &scThink_[(size_t)scThinking_] : scSteps_[scStep_].kind == 'S' ? &scSteps_[scStep_] : nullptr;
    if (!s || s->text[0].find('|') == std::string::npos) return s;
    scPageNow_ = *s;
    for (std::string& t : scPageNow_.text) { const auto pages = scn::fields(t, '|'); t = pages[std::min((size_t)scPage_, pages.size() - 1)]; }
    return &scPageNow_;
}

// The next page of what she says; false: that was the last one.
bool Game::sceneTurn() {
    const SceneStep& s = scThinking_ >= 0 ? scThink_[(size_t)scThinking_] : scSteps_[scStep_];
    if (scPage_ + 1 >= (int)scn::fields(s.text[0], '|').size()) return false;
    ++scPage_; scChars_ = scStepT_ = 0.0f;
    return true;
}

// The part of this pose that has a way out of it (the book goes back into the bag), if any.
const Game::ScenePart* Game::sceneWay() const {
    for (const ScenePart& p : scParts_) if (!p.out.empty() && std::find(p.when.begin(), p.when.end(), scPose_) != p.when.end()) return &p;
    return nullptr;
}

void Game::scenePose(const std::string& p, bool now) {
    if (scLeave_ >= 0.0f && !now) { scPoseNext_ = p; return; }
    if (p == scPose_) return;
    if (const ScenePart* w = now ? nullptr : sceneWay()) {            // first the way out; if she had not finished the way in, only as much of it
        const float in = (float)(w->in.size() * w->inTicks) * scn::TICK, out = (float)(w->out.size() * w->outTicks) * scn::TICK;
        scPoseNext_ = p; scLeave_ = scPoseT_ < in ? out * (1.0f - scPoseT_ / in) : 0.0f;
        return;
    }
    scPose_ = p; scPoseT_ = 0.0f; scLeave_ = -1.0f;
}

void Game::sceneNext() {
    for (;;) {
        scStepT_ = 0.0f; scChars_ = 0.0f; scPage_ = 0;
        if (++scStep_ >= (int)scSteps_.size()) { scOut_ = 0.0f; return; }
        SceneStep& s = scSteps_[scStep_];
        if (s.kind == 'S' && s.text[0].empty()) {                     // MUSE
            const int i = sceneThink(true);
            if (i < 0) continue;
            s.text[0] = scThink_[i].text[0]; s.text[1] = scThink_[i].text[1];
        }
        if (s.kind == 'Q' && s.pose == "toll") { scToll_ = (int)s.x; scTollT_ = 1.35f; scTollGain_ = s.secs; if (newSfx()) audio_.playQuiet(SfxId::BELL_GEARS, s.secs * 0.55f); continue; }
        if (s.kind == 'Q') { if (s.pose == "magic") audio_.playSfx(newSfx() ? SfxId::GATEAU_IN : SfxId::MAGIC); else if (newSfx()) audio_.playQuiet(s.pose == "bell" ? SfxId::CLINK : SfxId::CAPE_1, s.secs, s.x); continue; }
        if (s.kind == 'K') return;
        if (s.kind != 'C') { if (s.kind != 'N') scenePose(s.pose); return; }
        sceneCamTo(s.x, s.secs);
    }
}

// Where the camera is now, and off to x from there.
float Game::sceneCam() const {
    float u = scCam_[3] > 0.0f ? std::clamp(scCam_[2] / scCam_[3], 0.0f, 1.0f) : 1.0f;
    u = u * u * (3.0f - 2.0f * u);
    // Arrived, it does not stand still: slowly back and forth, so the planes keep moving against each other.
    const float rest = scCam_[1] > 0.0f && scCam_[2] > scCam_[3] ? scCam_[2] - scCam_[3] : 0.0f;
    return scCam_[0] + (scCam_[1] - scCam_[0]) * u - (scSway_ > 0.0f ? scSway_ * 0.5f * (1.0f - std::cos(rest * 6.2832f / scSwaySecs_)) : 0.0f);
}

// Small things that live: all of them are functions of the time alone, nothing to keep. They step at the pace of the pictures.
void Game::sceneSpecks(const ScenePart& p, int off, int top, int even) {
    const float t = (float)(int)(scT_ / scn::TICK) * scn::TICK;
    const int two = even == ~1 ? 2 : 1;
    auto dot = [&](float x, float y, int w, int h, int q) {              // q: 0..4 quarters of the colour
        if (q <= 0) return;
        SDL_SetRenderDrawColor(r_, (Uint8)(p.col.r * q / 4), (Uint8)(p.col.g * q / 4), (Uint8)(p.col.b * q / 4), 255);
        const SDL_Rect d{ (int)std::lround(x) - off, (top + (int)std::lround(y)) & even, w, std::max(h, two) };
        SDL_RenderFillRect(r_, &d);
    };
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_NONE);
    auto wrap = [](float v, float n) { v = std::fmod(v, n); return v < 0.0f ? v + n : v; };
    for (int i = 0; i < p.count; ++i) {
        auto die = [i](unsigned k) { unsigned h = ((unsigned)i * 7919u + k * 104729u + 17u) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float)(h & 4095u) / 4096.0f; };
        const float a = die(1), b = die(2), c = die(3), e = die(4), W = (float)p.w, H = (float)p.h, X = (float)p.x, Y = (float)p.y;
        if (p.kind == 'S') dot(X + a * W, Y + b * b * H, 1, 1, 1 + (int)std::lround(1.5f + 1.5f * std::sin(t * (0.7f + 2.2f * c) + e * 6.3f)));
        else if (p.kind == 'F') {                                         // a firefly: wanders in loops, glows for a while, goes out
            const float g = std::sin(t * (0.5f + 0.5f * c) + e * 6.3f);
            dot(X + W * a + 26.0f * std::sin(t * (0.21f + 0.2f * b) + e * 6.3f) + 9.0f * std::sin(t * 0.9f + a * 6.3f), Y + H * b + 9.0f * std::sin(t * (0.4f + 0.3f * c) + b * 6.3f), 2, 2, (int)(g * 5.5f));
        } else if (p.kind == 'L') {                                       // a leaf or a flake of ash: down on the wind, turning
            const float v = 9.0f + 10.0f * c, y = wrap(b * H + t * v, H), x = wrap(a * W - t * (11.0f + 12.0f * e) + 8.0f * std::sin(t * 1.3f + e * 6.3f), W);
            const int turn = (int)(t * 4.0f + e * 8.0f) & 3;
            dot(X + x, Y + y, turn == 0 ? 3 : turn == 2 ? 1 : 2, turn == 2 ? 2 : 1, turn == 1 ? 4 : 3);
        } else if (p.kind == 'D') {                                       // a drop: hangs, falls, a ring on the water
            const float T = 2.4f + 4.0f * c, u = wrap(t + e * T, T), y = 0.5f * 420.0f * (u - 1.0f) * (u - 1.0f), x = X + a * W;
            if (u < 1.0f) dot(x, Y, 1, 1 + (int)(u * 2.0f), 2);
            else if (y < H) dot(x, Y + y, 1, 4, 4);
            else if (const float r = u - 1.0f - std::sqrt(2.0f * H / 420.0f); r < 0.6f) { const int s = 1 + (int)(r * 14.0f); dot(x - (float)s, Y + H, s < 4 ? s : 3, 1, 4 - (int)(r * 5.0f)); dot(x + (float)std::max(1, s - 2), Y + H, s < 4 ? s : 3, 1, 4 - (int)(r * 5.0f)); }
        } else if (p.kind == 'R') {                                       // rain: a slanting streak, near ones longer and faster
            const int L = 7 + (int)(c * 9.0f); const float y = wrap(b * (H + 20.0f) + t * (330.0f + 210.0f * c), H + 20.0f) - (float)L, x = X + wrap(a * W - y * 0.16f, W);
            for (int k = 0; k < L; k += 2) if (y + (float)k >= 0.0f && y + (float)k < H) dot(x - (float)k * 0.16f, Y + y + (float)k, 1, 2, c > 0.6f ? 4 : c > 0.3f ? 3 : 2);
        } else if (p.kind == 'B') {                                       // a bat crosses the sky, then nothing for a while
            const float T = 19.0f + 14.0f * c, u = wrap(t + e * T, T) / 7.0f;
            if (u >= 1.0f) continue;
            const float x = X + (a < 0.5f ? u : 1.0f - u) * W, y = Y + b * H + 10.0f * std::sin(u * 9.0f + e * 6.3f) + 3.0f * std::sin(u * 31.0f);
            const int f = (int)(t * 9.0f + e * 4.0f) & 3, w = f == 1 || f == 3 ? 0 : f == 0 ? -2 : 2;     // wings up, level, down
            dot(x - 1, y, 3, 3, 4); dot(x - 4, y + (float)(w / 2), 3, 2, 4); dot(x + 2, y + (float)(w / 2), 3, 2, 4); dot(x - 7, y + (float)w, 3, 1, 4); dot(x + 5, y + (float)w, 3, 1, 4);
        }
    }
}
void Game::sceneCamTo(float x, float secs) { scCam_[0] = sceneCam(); scCam_[1] = x; scCam_[2] = 0.0f; scCam_[3] = secs; }

void Game::sceneKey(SDL_Keycode key, bool ok) {
    if (scOut_ >= 0.0f || scT_ < scn::FADE * 0.5f) return;
    if (scShort_) { if (ok || key == SDLK_ESCAPE) { audio_.playSfx(SfxId::MENU_OK); scOut_ = 0.0f; } return; }
    if (scSteps_[(size_t)std::min(scStep_, (int)scSteps_.size() - 1)].kind == 'K') { if ((ok || key == SDLK_ESCAPE) && scStepT_ > 2.2f) { audio_.playSfx(SfxId::MENU_OK); audio_.fadeOutMusic(1.0f); scOut_ = 0.0f; } return; }
    if (key == SDLK_TAB) { visualAuto_ = !visualAuto_; visual_.setAuto(visualAuto_); showToast(visualAuto_ ? "AUTO: ON" : "AUTO: OFF"); return; }
    if (sceneMenu()) {
        if (scLie_ > 0.02f) return;
        menuOpenFor(state_);
        const int n = (int)menu_.back().items.size(), cols = campCols(n);
        int& at = menu_.back().cursor;
        if (menu_.back().items[at].change || (key != SDLK_LEFT && key != SDLK_RIGHT && key != SDLK_UP && key != SDLK_DOWN)) {
            if (key == SDLK_UP || key == SDLK_DOWN) return;          // the page of numbers has one switch only
            menuHandleKey(key, ok);
            return;
        }
        const int d = key == SDLK_LEFT ? -1 : key == SDLK_RIGHT ? 1 : key == SDLK_UP ? -cols : cols;
        if (std::abs(d) == 1) at = (at + d + n) % n;
        else if (at + d >= 0 && at + d < n) at += d;
        else at = d > 0 ? at % cols : std::min(n - 1, (n - 1) / cols * cols + at % cols);
        audio_.playSfx(SfxId::MENU_MOVE);
        return;
    }
    if (key == SDLK_ESCAPE) {                                       // past the talk to the menu, past the rest to the road
        audio_.playSfx(SfxId::MENU_OK);
        if (scThinking_ >= 0) { scThinking_ = -1; return; }
        while (scStep_ < (int)scSteps_.size() && scSteps_[scStep_].kind != 'M' && scSteps_[scStep_].kind != 'K') { if (scSteps_[scStep_].kind == 'C' && scStep_) sceneCamTo(scSteps_[scStep_].x, 1.2f); ++scStep_; }
        if (scStep_ >= (int)scSteps_.size()) { scOut_ = 0.0f; return; }
        --scStep_; sceneNext();
        return;
    }
    if (!ok) return;
    if (const SceneStep* s = sceneSays()) {
        const float all = (float)BitmapFont::utf8Length(s->text[lang_ == Lang::PL]);
        if (scChars_ < all) { scChars_ = all; return; }
        audio_.playSfx(SfxId::MENU_OK);
        if (!sceneTurn()) { if (scThinking_ >= 0) scThinking_ = -1; else sceneNext(); }
    } else if (scSteps_[scStep_].kind == 'D' && (scStepT_ > 0.5f || scLeave_ >= 0.0f)) { audio_.playSfx(SfxId::MENU_MOVE); sceneNext(); }
}

void Game::updateScene(float dt) {
    scT_ += dt; scStepT_ += dt; scPoseT_ += dt; scCam_[2] += dt;
    if (scToll_ > 0 && scOut_ < 0.0f && (scTollT_ -= dt) <= 0.0f) {      // the clock: FM and sampler struck together, the last one a little slower to come
        scTollT_ += --scToll_ == 1 ? 1.85f : 1.6f;
        if (newSfx()) { audio_.playQuiet(SfxId::BELL_FM, scTollGain_); audio_.playQuiet(SfxId::BELL_STRIKE, scTollGain_ * 0.62f); }
    }
    if (scLeave_ >= 0.0f) {                                           // the next step waits until her hands are free
        const ScenePart* w = sceneWay();
        scStepT_ = 0.0f; scLeave_ += dt;
        if (!w || scLeave_ >= (float)(w->out.size() * w->outTicks) * scn::TICK) scenePose(std::string(scPoseNext_), true);
    }
    for (const SceneAir& a : scAirs_)
        if (a.when.empty() || std::find(a.when.begin(), a.when.end(), scPose_) != a.when.end()) { scAir_ = a.loop; scAirGain_ = a.gain; scDrip_ = a.drip; }
    if (scAir_ != SfxId::COUNT && newSfx()) {                         // the place itself, as in Game::updateMachineSfx
        audio_.runMachine(scAir_, scAirGain_ * (1.0f + 0.3f * std::sin(scT_ * 0.9f) * std::sin(scT_ * 0.31f + 1.0f)) * std::min(1.0f, scT_ / scn::FADE) * (scOut_ >= 0.0f ? std::max(0.02f, 1.0f - scOut_ / scn::FADE) : 1.0f));
        if (scDrip_ > 0.0f && scOut_ < 0.0f && (scDripIn_ -= dt) <= 0.0f) { const float q = (float)(std::rand() & 255) / 255.0f; scDripIn_ = scDrip_ * (0.4f + 1.2f * q); audio_.playQuiet((SfxId)((int)SfxId::STEP_WET_1 + (std::rand() & 3)), 0.02f + 0.03f * q, 1.5f + 0.7f * q); }
    }
    // ---- her steps: the same cel as drawSceneParts shows, so the sound starts with the picture in which the foot comes down.
    // They belong to these quiet scenes and do not ask for the footsteps of the game (off by default); fainter as she nears the edge.
    for (ScenePart& p : scParts_) {
        if (p.land.empty()) continue;
        const bool on = p.when.empty() || std::find(p.when.begin(), p.when.end(), scPose_) != p.when.end();
        const int t = (int)((p.when.empty() ? scT_ : scPoseT_) / scn::TICK) - (p.when.empty() ? 0 : (int)p.in.size() * p.inTicks);
        const int n = on && t >= 0 ? p.seq[(size_t)(t / p.ticks) % p.seq.size()] : -1, was = p.was;
        p.was = n;
        if (n < 0 || n == was || scOut_ >= 0.0f || !newSfx() || std::find(p.land.begin(), p.land.end(), n) == p.land.end()) continue;
        int x = p.x + p.w / 2 - (int)std::lround(sceneCam() * p.depth), y = 0;
        if (!p.way.empty()) sceneGone(p, p.when.empty() ? scT_ : scPoseT_, x, y);
        const float far_ = std::clamp((std::fabs((float)x - scn::PW * 0.5f) - 200.0f) / 260.0f, 0.0f, 1.0f);
        stepLast_ = (stepLast_ + 1 + softRand(3)) & 3;
        audio_.playQuiet((SfxId)((int)p.step + stepLast_), p.stepGain * (1.0f - 0.85f * far_) * (0.88f + 0.03f * softRand(8)), p.stepPitch * (0.95f + 0.012f * softRand(9)));
    }
    // ---- the fire: its breath and its snaps (S-DSP), sparks, smoke
    if (scFire_) {
        const bool low = scPose_ == "sleep";
        auto rnd = [](float a, float b) { return a + (b - a) * (float)(std::rand() & 1023) / 1023.0f; };
        audio_.runMachine(SfxId::LOOP_FIRE, (low ? 0.03f : 0.05f) * (0.86f + 0.14f * std::sin(scT_ * 1.7f) * std::sin(scT_ * 0.63f + 1.0f)) * (scOut_ >= 0.0f ? std::max(0.02f, 1.0f - scOut_ / scn::FADE) : 1.0f));
        const float x = scFireX_, y = scFireY_;
        scFlare_ = std::max(0.0f, scFlare_ - dt * 3.2f);
        scLow_ += std::clamp((low ? 1.0f : 0.0f) - scLow_, -dt * 0.7f, dt * 0.7f);
        if ((scPop_ -= dt) <= 0.0f) {
            const int k = std::rand() & 7, id = k < 3 ? 1 : k < 5 ? 2 : k < 7 ? 3 : 4;
            scFlare_ = std::max(scFlare_, (low ? 0.12f : 0.2f) + 0.2f * (float)id);      // a log snaps: the light leaps up
            audio_.playQuiet((SfxId)((int)SfxId::LOOP_FIRE + id), rnd(0.02f, low ? 0.04f : 0.07f), rnd(0.80f, 1.25f));
            for (int i = 0, n = low ? 2 : 4 + id * 2; i < n; ++i) scSparks_.push_back({ x + rnd(-9, 9), y - rnd(2, 16), rnd(-20, 20), -rnd(46, 104), 0.0f, rnd(0.7f, 1.9f), rnd(0, 6.3f), 0 });
            scPop_ = (std::rand() & 3) == 0 ? rnd(0.08f, 0.2f) : rnd(0.35f, low ? 3.6f : 1.7f);     // now two close together, now a pause
        }
        if ((scSpark_ -= dt) <= 0.0f) { scSparks_.push_back({ x + rnd(-14, 14), y - rnd(8, 40), rnd(-6, 6), -rnd(24, 60), 0.0f, rnd(0.8f, 2.2f), rnd(0, 6.3f), 0 }); scSpark_ = low ? rnd(0.4f, 1.1f) : rnd(0.08f, 0.26f); }
        if ((scPuff_ -= dt) <= 0.0f) { scSparks_.push_back({ x + rnd(-7, 7), y - (low ? 34.0f : 74.0f), rnd(-3, 7), -rnd(17, 27), 0.0f, rnd(3.0f, 4.6f), rnd(0, 6.3f), 1 + (std::rand() & 3) }); scPuff_ = rnd(0.45f, 0.85f); }
        for (auto& s : scSparks_) { s.age += dt; s.x += (s.vx + std::sin(s.age * 4.0f + s.p) * (s.kind ? 5.0f : 17.0f)) * dt; s.y += s.vy * dt; if (!s.kind) s.vy *= 1.0f - 0.45f * dt; }
        scSparks_.erase(std::remove_if(scSparks_.begin(), scSparks_.end(), [](const SceneSpark& s) { return s.age >= s.life; }), scSparks_.end());
    }
    const float want = sceneSays() || sceneMenu() ? 0.0f : 1.0f;       // where the strip lies: up over the box, or in the middle
    scLie_ += std::clamp(want - scLie_, -dt * 2.4f, dt * 2.4f);
    // ---- the way out
    if (scOut_ >= 0.0f) {
        if ((scOut_ += dt) < scn::FADE + 0.15f) return;
        const bool title = scToTitle_;
        if (scBack_ != GameState::SCENE) told_[game_] = scToldWas_;      // a look from the debug menu uses nothing up
        else writeSaveFile();
        closeScene();
        menu_.clear();
        if (title || scBack_ != GameState::SCENE) { state_ = title ? GameState::TITLE : scBack_; syncMusic(); return; }     // the menu, or a call from the debug menu
        startWorldMapForStage(scNext_);
        return;
    }
    if (scT_ < scn::FADE) { scStepT_ = 0.0f; return; }               // first the picture, then the words
    if (const SceneStep* s = sceneSays()) {
        if (scLie_ > 0.02f || scLeave_ >= 0.0f) return;               // first the box, then the words
        const int len = BitmapFont::utf8Length(s->text[lang_ == Lang::PL]), was = (int)scChars_;
        scChars_ += dt * 28.2f;                                       // the pace of every other talk
        letterSound(s->text[lang_ == Lang::PL], was, (int)scChars_);
        if ((int)scChars_ < len) scStepT_ = 0.0f;
        else if (visualAuto_ && scStepT_ > 1.8f + 0.035f * (float)len && !sceneTurn()) { if (scThinking_ >= 0) scThinking_ = -1; else sceneNext(); }
        return;
    }
    const SceneStep& s = scSteps_[scStep_];
    if (s.kind == 'N' && scStepT_ >= scn::FADE + scn::HOLD * 0.5f) scenePose(s.pose, true);
    if ((s.kind == 'D' || s.kind == 'N') && scStepT_ >= s.secs) sceneNext();
}

// The menu of the camp lies in the box of the talks, small and low, so that it never covers her or the fire: two or three columns.
int Game::campCols(int n) const {
    const bool wide = twoScreens() && !menu_.empty() && !menu_.back().items.empty() && menu_.back().items[0].value;      // names and values need more room there
    return n == 6 && !wide ? 3 : 2;
}

void Game::renderCampMenu() {
    menuOpenFor(GameState::SCENE);
    if (const TrueDots dots{ r_, assets_.font }) { renderCampMenuSmall(); return; }
    const MenuPage& pg = menu_.back();
    const int n = (int)pg.items.size(), cols = campCols(n), X = 34, W = SCREEN_W - 2 * X, cw = W / cols, rows = (n + cols - 1) / cols, y0 = scn::BOX + (rows == 1 ? 16 : rows == 2 ? 6 : 1);
    VisualScene::drawFrame(r_, 22, scn::BOX, SCREEN_W - 44, 78, westernMode_, 238);
    const std::string title = pg.title ? pg.title() : "";
    const SDL_Rect tag{ 20, scn::BOX - 25, assets_.font.measureWidth(title) + 14, 18 };
    SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_BLEND); SDL_SetRenderDrawColor(r_, 10, 6, 20, 190); SDL_RenderFillRect(r_, &tag);
    assets_.font.drawText(r_, title, 27, scn::BOX - 23, { 255, 216, 128, 255 });
    menuHits_.clear();
    for (int i = 0; i < n; ++i) {
        const MenuItem& it = pg.items[i];
        const bool sel = i == pg.cursor;
        const SDL_Rect cell{ X + i % cols * cw, y0 + i / cols * 19, cw - 6, 17 };
        menuHits_.push_back({ cell, i });
        if (sel) { look::pen(r_, 60, 40, 24, 255); SDL_RenderFillRect(r_, &cell); }
        const SDL_Color col = sel ? look::ink(255, 224, 98) : SDL_Color{ 214, 214, 230, 255 };
        if (sel) assets_.font.drawText(r_, "\u25BA", cell.x + 3, cell.y + 3, col);
        assets_.font.drawText(r_, it.label ? it.label() : "", cell.x + 16, cell.y + 3, col);
        if (it.value) {
            const std::string v = sel && it.change ? "\u25C4 " + it.value() + " \u25BA" : it.value();
            assets_.font.drawText(r_, v, cell.x + cell.w - 5 - assets_.font.measureWidth(v), cell.y + 3, col);
        }
    }
    const MenuItem& cur = pg.items[std::clamp(pg.cursor, 0, n - 1)];
    const std::string help = cur.help ? cur.help() : "", bar = buttonBar(menu_.size() > 1, cur.activate != nullptr);
    if (!help.empty()) assets_.font.drawText(r_, help, X + 16, scn::BOX + 61, { 150, 172, 214, 255 });
    assets_.font.drawText(r_, bar, SCREEN_W - X - 6 - assets_.font.measureWidth(bar), scn::BOX + 61, { 176, 150, 110, 255 });
}

// The same pages as in the pause menu, and the way on.
MenuPage Game::buildCampMenu() {
    MenuPage pg;
    auto item = [&](const char* pl, const char* en, const char* helpPl, const char* helpEn, std::function<void()> go) {
        MenuItem m;
        m.label = [this, pl, en] { return std::string(lang_ == Lang::PL ? pl : en); };
        m.help = [this, helpPl, helpEn] { return std::string(lang_ == Lang::PL ? helpPl : helpEn); };
        m.activate = std::move(go);
        pg.items.push_back(m);
    };
    pg.title = [this] { return std::string(lang_ == Lang::PL ? "OBÓZ" : "CAMP"); };
    item("ODPOCZNIJ", "REST", "KOLACJA, SEN I W DROGĘ", "SUPPER, SLEEP, THEN ON", [this] { menu_.clear(); sceneNext(); });
    if (!scThink_.empty()) item("ROZMYŚLAJ", "REFLECT", "CO JEJ CHODZI PO GŁOWIE", "WHAT'S ON HER MIND", [this] { ++scAsked_; scThinking_ = sceneThink(false); scPage_ = 0; scChars_ = 0.0f; scStepT_ = 0.0f; });
    item("DZIENNIK RUSTY", "RUSTY'S JOURNAL", "PRZEJRZYJ WPISY", "LEAF THROUGH IT", [this] {
        int e = 0; for (int i = 1; i < 12; ++i) if (journalHas(i)) e = i;
        scRead_ = true;
        openJournal(e, false, GameState::SCENE);
    });
    item("ZAPISZ GRĘ", "SAVE GAME", "JEDEN Z PIĘCIU ZAPISÓW", "ONE OF FIVE SAVES", [this] {
        if (scBack_ == GameState::TITLE) { showToast(lang_ == Lang::PL ? "PODGLĄD Z DEBUGA: NIE MA CZEGO ZAPISAĆ" : "DEBUG VIEW: NOTHING TO SAVE"); return; }
        menuPush(buildSlotPage(true));
    });
    item("STATYSTYKI", "STATISTICS", "ŁOWY W LICZBACH", "THE HUNT IN NUMBERS", [this] { menuPush(buildStatsPage()); });
    item("MENU GŁÓWNE", "MAIN MENU", "AUTOZAPIS JUŻ ZROBIONY", "THE GAME IS SAVED", [this] { scToTitle_ = true; scOut_ = 0.0f; });
    return pg;
}

// What the journal has noted down of this game, round by round or all of it.
MenuPage Game::buildStatsPage() {
    MenuPage pg;
    pg.title = [this] { return std::string(lang_ == Lang::PL ? "STATYSTYKI" : "STATISTICS"); };
    statRound_ = 0;
    auto sum = [this] {
        JournalLog a;
        for (int n = 1; n <= 10; ++n) if (const JournalLog& l = journalLog_[game_][n]; !statRound_ || n == statRound_) {
            a.time += l.time; a.kills += l.kills; a.deaths += l.deaths; a.finds += l.finds; a.score = std::max(a.score, l.score);
        }
        return a;
    };
    auto row = [&](const char* pl, const char* en, std::function<std::string()> v) {
        MenuItem m;
        m.label = [this, pl, en] { return std::string(lang_ == Lang::PL ? pl : en); };
        m.value = std::move(v);
        pg.items.push_back(m);
    };
    row("RUNDA", "ROUND", [this] { return statRound_ ? std::to_string(statRound_) : std::string(lang_ == Lang::PL ? "WSZYSTKIE" : "ALL"); });
    pg.items.back().change = [this](int d) {
        for (int i = 0; i < 11; ++i) { statRound_ = (statRound_ + d + 11) % 11; if (!statRound_ || journalLog_[game_][statRound_].time > 0.0f || journalLog_[game_][statRound_].done) return; }
    };
    row("CZAS", "TIME", [sum] {
        const int s = (int)sum().time; char b[32];
        std::snprintf(b, sizeof(b), "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
        return std::string(b);
    });
    row("POKONANE", "SLAIN", [sum] { return std::to_string(sum().kills); });
    row("ZNALEZISKA", "FINDS", [sum] { return std::to_string(sum().finds); });
    row("UPADKI", "FALLS", [sum] { return std::to_string(sum().deaths); });
    row("WYNIK", "SCORE", [this, sum] { return std::to_string(statRound_ ? sum().score : std::max(sum().score, player_.score)); });
    return pg;
}

// How far a part has got on its way.
void Game::sceneGone(const ScenePart& p, float t, int& x, int& y) {
    ScenePart::Stop a{ 0.0f, 0.0f, 0.0f, false };
    if (!p.way.empty() && p.way[0].t <= 0.0f) a = p.way[0];
    for (const auto& b : p.way) {
        if (t < b.t) {
            float u = b.t > a.t ? std::max(0.0f, (t - a.t) / (b.t - a.t)) : 1.0f;
            if (b.soft) u = u * u * (3.0f - 2.0f * u);
            a.x += (b.x - a.x) * u; a.y += (b.y - a.y) * u;
            break;
        }
        a = b;
    }
    x += (int)std::lround(a.x); y += (int)std::lround(a.y);
}

// The last picture of the game: The End and what the hunt was like.
void Game::sceneCard() {
    const float t = scStepT_ - scn::FADE;
    const bool pl = lang_ == Lang::PL;
    auto show = [&](float at) { return (int)(256.0f * std::clamp((t - at) / 0.6f, 0.0f, 1.0f) * std::clamp(scOut_ >= 0.0f ? 1.0f - scOut_ / scn::FADE : 1.0f, 0.0f, 1.0f)); };
    auto centred = [&](const std::string& s, int base, bool bold, int light) {
        int a = 0, b = 0;
        (bold ? assets_.creditsBold : assets_.creditsFont).inkSpan(s, a, b);
        creditText(s, (SCREEN_W - 3 - a - b) / 2, base, bold, light);
    };
    JournalLog all;
    for (int n = 1; n <= 10; ++n) { const JournalLog& l = journalLog_[game_][n]; all.time += l.time; all.kills += l.kills; all.deaths += l.deaths; all.finds += l.finds; }
    const bool known = all.time > 0.0f;                               // a game of an older build has no numbers
    centred(pl ? "Koniec" : "The End", known ? 130 : 200, true, show(0.2f));
    if (known) {
        const int s = (int)all.time;
        char b[96];
        std::snprintf(b, sizeof(b), pl ? "Czas polowania  %d:%02d:%02d" : "Time of the hunt  %d:%02d:%02d", s / 3600, s / 60 % 60, s % 60); centred(b, 206, false, show(1.0f));
        std::snprintf(b, sizeof(b), pl ? "Pokonane %d   Znaleziska %d" : "Slain %d   Finds %d", all.kills, all.finds); centred(b, 246, false, show(1.4f));
        std::snprintf(b, sizeof(b), all.deaths ? pl ? "Upadki %d" : "Falls %d" : pl ? "Bez jednego upadku" : "Without a single fall", all.deaths); centred(b, 286, false, show(1.8f));
    }
    if (scOut_ < 0.0f && t > 2.6f) VisualScene::drawNextIcon(r_, SCREEN_W - 40, 372, true);
}

// From the scene or the journal to the map of the world: a few seconds of the road first (road2, 4, 6, 8, 9: the rounds that end without a camp).
void Game::startRoad(int nextMap) {
    static const int kActOfMap[21] = { 0, 1, 2, 2, 3, 4, 5, 5, 5, 6, 6, 7, 8, 8, 8, 9, 9, 9, 10, 10, 10 };
    const int over = kActOfMap[std::clamp(nextMap, 1, 20)] - 1;
    if (over < 1 || !openScene("road" + std::to_string(over), nextMap)) startWorldMapForStage(nextMap);
}

// The staff roll is over (or left): in the West one more scene, then the menu.
void Game::afterStaffRoll() {
    audio_.stopVoice();
    if (openScene("after", 0, GameState::TITLE)) return;
    state_ = GameState::TITLE;
    syncMusic();
}

// The planes and the sparks of a scene: a window PW x high whose first line is TOP.
void Game::drawSceneParts(float cam, int TOP, int high, int tick) {
    using namespace scn;
    if (scTall_ != sceneTall()) sceneReload();
    const int S = scTall_ ? 2 : 1, EVEN = scTall_ ? ~1 : ~0;           // 200 lines: every pixel two lines high, everything on even lines
    const int always = (int)(scT_ / TICK);
    const SDL_Rect area{ 0, TOP, PW, high };
    SDL_RenderSetClipRect(r_, &area);
    for (const ScenePart& p : scParts_) {
        if (!p.when.empty() && std::find(p.when.begin(), p.when.end(), scPose_) == p.when.end()) continue;
        const int way = (int)p.in.size() * p.inTicks;
        const int n = scLeave_ >= 0.0f && !p.out.empty() ? p.out[std::min(p.out.size() - 1, (size_t)(scLeave_ / TICK) / p.outTicks)]
                    : tick < way ? p.in[(size_t)(tick / p.inTicks)]
                    : p.seq[(size_t)((p.when.empty() || !p.cells ? always : tick - way) / p.ticks) % p.seq.size()], off = (int)std::lround(cam * p.depth);
        int px = p.x, py = p.y;
        if (!p.way.empty()) sceneGone(p, p.when.empty() ? scT_ : scPoseT_, px, py);
        if (p.glow) {
            // The light of the fire over the stones: discs from the widest to the hottest, each breathing at its own pace.
            // Four strengths and the pace of the pictures, no more: a change of palette of the 16-bit days, not a lamp with a dimmer.
            const int m = (int)p.seq.size();
            for (int i = 0; i < m; ++i) {
                const float in = (float)i / (float)std::max(1, m - 1), q = (float)(always / 2 * 2) * TICK * (2.3f + 3.1f * in);
                float v = 0.80f + (0.11f * std::sin(q + 2.1f * i) + 0.09f * std::sin(q * 2.37f + 4.0f * i) + 0.05f * std::sin(q * 5.3f + i)) * (1.15f - 0.55f * in);
                v = std::min(1.0f, v + scFlare_ * (0.9f - 0.5f * in));
                v *= 1.0f - scLow_ * std::clamp(1.25f - 1.05f * in, 0.35f, 1.0f);       // embers: only the inner ones are left
                static const Uint8 kStrength[5] = { 0, 104, 160, 208, 255 };
                const Uint8 a = kStrength[std::clamp((int)std::lround((v - 0.45f) * 7.2f) , v > 0.12f ? 1 : 0, 4)];
                if (!a) continue;
                const SDL_Rect src{ i % p.count * p.w, i / p.count * p.h / S, p.w, p.h / S }, dst{ p.x - off, TOP + p.y, p.w, p.h };
                SDL_SetTextureAlphaMod(p.tex, a);
                SDL_RenderCopy(r_, p.tex, &src, &dst);
            }
        } else if (p.kind) {
            sceneSpecks(p, off, TOP, EVEN);
        } else if (p.cells && p.fall != 0.0f) {                       // the water runs through the window of this part
            int th = 0; SDL_QueryTexture(p.tex, nullptr, nullptr, nullptr, &th);
            const int all = th * S; int from = (all - (int)(scT_ * p.fall) % all) & EVEN;
            for (int y = 0; y < p.h;) {
                from %= all;
                const int h = std::min(p.h - y, all - from);
                const SDL_Rect src{ 0, from / S, p.w, h / S }, dst{ p.x - off, TOP + (p.y & EVEN) + y, p.w, h };
                SDL_RenderCopy(r_, p.tex, &src, &dst);
                y += h; from += h;
            }
        } else if (p.cells) {
            const SDL_Rect src{ n % p.count * p.w, n / p.count * p.h / S, p.w, p.h / S }, dst{ px - off, TOP + (py & EVEN), p.w, p.h };
            SDL_RenderCopy(r_, p.tex, &src, &dst);
        } else {
            // A strip y0..y1 of the plane, moved by x; a plane that moves by itself goes round.
            auto strip = [&](int y0, int y1, int x) {
                const int h = y1 - y0;
                if (h <= 0) return;
                const bool round = p.drift != 0.0f || p.amp != 0.0f;
                const int sx = round ? ((x % p.w) + p.w) % p.w : std::clamp(x, 0, std::max(0, p.w - PW)), sw = std::min(PW, p.w - sx);
                const SDL_Rect src{ sx, (n * p.h + y0) / S, sw, h / S }, dst{ 0, TOP + y0, sw, h };
                SDL_RenderCopy(r_, p.tex, &src, &dst);
                if (round && sw < PW) { const SDL_Rect s2{ 0, (n * p.h + y0) / S, PW - sw, h / S }, d2{ sw, TOP + y0, PW - sw, h }; SDL_RenderCopy(r_, p.tex, &s2, &d2); }
            };
            const int h = std::min(high, p.h) & EVEN, x = off + (int)std::lround(scT_ * p.drift);
            if (p.amp == 0.0f) strip(0, h, x);
            else {
                const int w0 = p.wave0 & ~1, w1 = std::min(h, p.wave1 & ~1);
                strip(0, w0, x); strip(w1, h, x);
                for (int y = w0; y < w1; y += 2) {                    // near lines swing further than far ones
                    const float near_ = 0.3f + 0.7f * (float)(y - w0) / (float)std::max(1, w1 - w0), q = (float)always * TICK;
                    strip(y, y + 2, x + (int)std::lround(p.amp * near_ * (std::sin(q * 1.1f + (float)y * 0.9f) + 0.6f * std::sin(q * 0.63f - (float)y * 0.37f))));
                }
            }
        }
    }
    static const SDL_Color kSpark[5] = { { 255, 246, 206, 255 }, { 255, 206, 98, 255 }, { 246, 132, 40, 255 }, { 190, 58, 24, 255 }, { 108, 26, 22, 255 } };
    for (const SceneSpark& s : scSparks_) {
        const float u = s.age / s.life;
        const int x = (int)std::lround(s.x - cam), y = (TOP + (int)std::lround(s.y)) & EVEN;
        if (s.kind) {
            if (!scSmoke_) continue;
            SDL_SetTextureBlendMode(scSmoke_, SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(scSmoke_, (Uint8)(std::lround(std::sin(u * 3.1416f) * 6.0f) * 9));      // thin, in six steps
            const SDL_Rect src{ (s.kind - 1) * 24, 0, 24, 24 / S }, dst{ x - 12, y - 12, 24, 24 };
            SDL_RenderCopy(r_, scSmoke_, &src, &dst);
        } else {
            const SDL_Color& c = kSpark[std::clamp((int)(u * 5.0f), 0, 4)];
            const SDL_Rect q{ x, y, 1, u < 0.35f || scTall_ ? 2 : 1 };
            SDL_SetRenderDrawBlendMode(r_, SDL_BLENDMODE_NONE); SDL_SetRenderDrawColor(r_, c.r, c.g, c.b, 255); SDL_RenderFillRect(r_, &q);
        }
    }
    SDL_RenderSetClipRect(r_, nullptr);
}

void Game::renderScene() {
    using namespace scn;
    SDL_SetRenderDrawColor(r_, 0, 0, 0, 255);
    SDL_RenderClear(r_);
    const float lie = scLie_ * scLie_ * (3.0f - 2.0f * scLie_);
    const int TOP = (HIGH + (int)std::lround((MID - HIGH) * lie)) & (sceneTall() ? ~1 : ~0);
    drawSceneParts(sceneCam(), TOP, PH, (int)(scPoseT_ / TICK));
    const SDL_Rect area{ 0, TOP, PW, PH };
    float dark = std::max(1.0f - scT_ / FADE, scOut_ / FADE);
    if (scStep_ >= 0 && scStep_ < (int)scSteps_.size() && scSteps_[scStep_].kind == 'N') dark = std::max(dark, std::min(1.0f, std::min(scStepT_, scSteps_[scStep_].secs - scStepT_) / FADE));
    const bool card = scStep_ >= 0 && scStep_ < (int)scSteps_.size() && scSteps_[scStep_].kind == 'K';
    if (card) dark = std::max(dark, std::min(1.0f, scStepT_ / FADE));
    if (dark > 0.0f) fadePalette(r_, &area, true, std::min(1.0f, dark));
    if (card) { sceneCard(); return; }
    const bool pl = lang_ == Lang::PL;
    if (const SceneStep* s = sceneSays(); s && scT_ >= FADE && scLie_ <= 0.02f) {
        const std::string& t = s->text[pl];
        const std::string name = s->who.empty() ? "RUSTEA SPRINCUL" : s->who;
        DualTexture* face = assets_.getCutsceneTex(r_, assetDir_, "portraits/" + (s->face.empty() ? std::string("rusty_neutral") : s->face));
        if (const TrueDots dots{ r_, assets_.font }) {
            const int top = VisualScene::drawWords(r_, assets_.font, { t, name, (int)scChars_, (int)scChars_ >= BitmapFont::utf8Length(t) && !visualAuto_, face }, westernMode_);
            VisualScene::drawKeyTags(r_, assets_.font, top - 19, autoKey(), skipKey(), visualAuto_, pl, TrueDots::W - 1);
            return;
        }
        VisualScene::drawFrame(r_, 22, BOX, SCREEN_W - 44, 78, westernMode_, 238);
        int tx = 36, right = SCREEN_W - 40;
        if (face && face->tex(westernMode_)) {
            const int h = 80, w = face->w * h / std::max(1, face->h);
            const SDL_Rect dst{ s->who.empty() ? 26 : SCREEN_W - 26 - w, BOX - 1, w, h };      // Rusty at the left, everybody else at the right
            SDL_RenderCopy(r_, face->tex(westernMode_), nullptr, &dst);
            if (s->who.empty()) tx = 26 + w + 14; else right -= w;
        }
        assets_.font.drawText(r_, name, tx, BOX + 4, { 255, 208, 92, 255 }, 1, false);
        assets_.font.drawWrapped(r_, t, tx, BOX + 24, right - tx, { 242, 240, 250, 255 }, 1, 16, (int)scChars_);
        if ((int)scChars_ >= BitmapFont::utf8Length(t) && !visualAuto_) VisualScene::drawNextIcon(r_, right, BOX + 64, westernMode_);
        VisualScene::drawKeyTags(r_, assets_.font, BOX - 25, autoKey(), skipKey(), visualAuto_, pl);
    } else if (sceneMenu() && scLie_ <= 0.02f) renderCampMenu();
}
