// VISUAL.COM scene player, see visual_scene.h.
#include "visual_scene.h"
#include "look.h"
#include "image_file.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <sstream>

static constexpr float kVSyncHz = 56.42f;
// [0x409E] types 5 VSyncs per character (ASCII path of 0x3FFE). The script's mouth pokes (CHAN) and everything after a
// line wait for that typing, so the original pace drives the lip sync and the scene length: the script keeps it, while
// the window may show the text faster (user request), kShowCharV.
// 1993 (Japanese, [0x40A0]) types 6 VSyncs a sign with rests of 20 / 40 at the stops, so a line ends with its voice. The English
// lines of 1.0.2 are longer at 5 a letter: the lips went on for seconds after the voice. Voiced lines therefore take the time
// of their clip (paceVoice). Scene 6 has its own entry (0xB2): 10 VSyncs a letter; its pictures keep to the clock (paceEnding).
static constexpr float kCharV = 5.0f;
static constexpr float kEndingCharV = 10.0f;
// port (F7): how pictures come and go besides the palette fade of 1993. A picture leaves the way the next one comes.
enum { T_WAVE, T_MOSAIC, T_ZOOM, T_BLINDS, T_IRIS, T_LINES, T_CRUMBLE };
static int transitionKind(int scene, int pic) {
    static constexpr int kFirst[7] = { T_WAVE, T_MOSAIC, T_ZOOM, T_BLINDS, T_IRIS, T_LINES, T_WAVE };
    // ending: the hug (4) closes in a circle, the village tale (9) ripples as a memory
    static constexpr int kEnd[11] = { T_WAVE, T_BLINDS, T_MOSAIC, T_LINES, T_IRIS, T_ZOOM, T_CRUMBLE, T_MOSAIC, T_WAVE, T_IRIS, T_IRIS };
    if (scene == 6) return kEnd[std::clamp(pic - 1, 0, 10)];
    return kFirst[std::clamp(scene, 0, 6)];
}

// Copies the finished picture `t` (640x400, picture at `p`) with the effect at progress k (0 = gone, 1 = whole).
static void drawTransition(SDL_Renderer* r, SDL_Texture* t, SDL_Texture* small, const SDL_Rect& p, int kind, float k) {
    k = std::clamp(k, 0.0f, 1.0f);
    const float rest = 1.0f - k;
    auto part = [&](int x, int y, int w, int h, int dx = 0) {
        if (w <= 0 || h <= 0) return;
        const SDL_Rect s{ x, y, w, h }, d{ x + dx, y, w, h };
        SDL_RenderCopy(r, t, &s, &d);
    };
    SDL_RenderSetClipRect(r, &p);
    const int row = platform::traits().coarseEffects && p.h > 256 ? 4 : 2, cell = platform::traits().coarseEffects && p.w > 400 ? 16 : 10;
    if (kind == T_MOSAIC && small) {
        static constexpr int kStep[6] = { 1, 4, 8, 16, 24, 32 };
        const int b = kStep[std::clamp((int)std::ceil(rest * 5.0f), 0, 5)];
        if (b == 1) part(p.x, p.y, p.w, p.h);
        else {
            const int w = (p.w + b - 1) / b, h = (p.h + b - 1) / b;
            SDL_Texture* prev = SDL_GetRenderTarget(r);
            SDL_SetRenderTarget(r, small);
            const SDL_Rect s{ p.x, p.y, w * b, h * b }, q{ 0, 0, w, h }, d{ p.x, p.y, w * b, h * b };
            SDL_RenderCopy(r, t, &s, &q);
            SDL_SetRenderTarget(r, prev);
            SDL_RenderSetClipRect(r, &p);
            SDL_RenderCopy(r, small, &q, &d);
        }
    } else if (kind == T_ZOOM) {
        const float z = 1.0f + rest * rest * 1.4f;
        const int w = (int)std::lround(p.w / z), h = (int)std::lround(p.h / z);
        const SDL_Rect s{ p.x + (p.w - w) / 2, p.y + (p.h - h) / 2, w, h };
        SDL_RenderCopy(r, t, &s, &p);
    } else if (kind == T_BLINDS) {
        const int open = std::min(20, (int)std::ceil(k * 20.0f));
        for (int y = 0; y < p.h; y += 20) part(p.x, p.y + y + (20 - open) / 2, p.w, std::min(open, p.h - y - (20 - open) / 2));
    } else if (kind == T_IRIS) {
        const float R = k * std::sqrt((float)(p.w * p.w + p.h * p.h)) * 0.5f;
        for (int y = 0; y < p.h; y += row) {
            const float dy = y + row * 0.5f - p.h * 0.5f, q = R * R - dy * dy;
            if (q <= 0.0f) continue;
            const int half = std::min(p.w / 2, (int)std::sqrt(q) / 2 * 2);
            part(p.x + p.w / 2 - half, p.y + y, half * 2, std::min(row, p.h - y));
        }
    } else if (kind == T_LINES) {
        const int off = (int)std::lround(rest * rest * p.w);
        for (int y = 0; y < p.h; y += 4) part(p.x, p.y + y, p.w, std::min(4, p.h - y), (y / 4) & 1 ? off : -off);
    } else if (kind == T_CRUMBLE) {
        for (int y = 0; y < p.h; y += cell) for (int x = 0; x < p.w; x += cell) {
            uint32_t n = (uint32_t)(x * 73856093) ^ (uint32_t)(y * 19349663); n ^= n >> 13; n *= 1274126177u; n ^= n >> 16;
            const float at = 0.55f * (n & 255) / 255.0f + 0.4f * (p.h - y) / p.h;
            if (k >= at) part(p.x + x, p.y + y, std::min(cell, p.w - x), std::min(cell, p.h - y));
        }
    } else {
        for (int y = 0; y < p.h; y += row) part(p.x, p.y + y, p.w, std::min(row, p.h - y), (int)std::lround(std::sin((p.y + y) * 0.045f + rest * 7.7f) * rest * 14.0f));
    }
    SDL_RenderSetClipRect(r, nullptr);
}

// places to paint a picture on its way into: made when needed, given back when no scene is shown
static SDL_Texture *wholePage = nullptr, *smallPage = nullptr;
static SDL_Texture* smallPlace(SDL_Renderer* r) {
    if (!smallPage && (smallPage = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_TARGET, 160, 100))) SDL_SetTextureBlendMode(smallPage, SDL_BLENDMODE_NONE);
    return smallPage;
}
void VisualScene::release() {
    for (SDL_Texture** t : { &wholePage, &smallPage }) if (*t) { SDL_DestroyTexture(*t); *t = nullptr; }
}

void VisualScene::drawChange(SDL_Renderer* r, SDL_Texture* picture, int kind, float k) {
    if (!picture || k <= 0.0f) return;
    const SDL_Rect all{ 0, 0, 640, 400 };
    const uint8_t light = (uint8_t)(std::ceil(std::min(1.0f, k * (kind > T_WAVE ? 1.8f : 1.0f)) * 16.0f) * 255.0f / 16.0f);   // 16 steps, as the palette of 1993
    SDL_SetTextureColorMod(picture, light, light, light);
    if (kind < 0 || k >= 1.0f) SDL_RenderCopy(r, picture, nullptr, &all);
    else drawTransition(r, picture, smallPlace(r), all, kind, k);
    SDL_SetTextureColorMod(picture, 255, 255, 255);
}

static constexpr float kShowCharV = 2.0f;
static constexpr float kRestV = 75.0f;    // port: the longest silence after a line; some scripts wait 2 x 120 VSyncs with everything said
static constexpr int kFadeV = 64;         // 0x44A1: 16 levels x 4 VSyncs
static constexpr int kTextTop = 336;      // VRAM offset 0x6900 / 80

static std::vector<std::string> splitTabs(const std::string& line) {
    std::vector<std::string> f; std::string cur;
    for (char ch : line) { if (ch == '\t') { f.push_back(cur); cur.clear(); } else if (ch != '\r') cur += ch; }
    f.push_back(cur);
    return f;
}

// Scene 6: seven pictures without a word, then a page with the whole story (NARR). The sentences move under the pictures they
// tell about, and each picture stays as long as its sentence needs.
void VisualScene::tellUnderPictures() {
    static const struct { const char* bg; int a, b; } kTell[] = {
        { "ED01", 0, 0 }, { "ED02", 1, 2 }, { "ED05", 3, 4 }, { "ED06", 5, 6 }, { "ED07", 7, 8 }, { "ED10", 9, 10 } };
    int pageUntil = 0, picsUntil = 0;
    for (size_t i = 0; i < ops_.size(); ++i) if (ops_[i].op == O_NARR) { pageUntil = ops_[i].a; break; } else if (ops_[i].op == O_UNTIL) picsUntil = ops_[i].a;
    if (narrLines_.size() < 11 || pageUntil <= 0 || picsUntil <= 0) return;
    told_ = ownClock_ = true;
    std::vector<Op> out; std::vector<int> off;
    auto put = [&](int op, int a, const std::string& s = "") { Op o; o.op = op; o.a = a; o.s = s; out.push_back(o); off.push_back(0); };
    auto tell = [&](const std::string& bg) {
        for (const auto& k : kTell) if (bg == k.bg) {
            Group g;
            for (int i = k.a; i <= k.b; ++i) {
                const char* sp = i > k.a ? " " : "";
                g.en += sp + narrLines_[(size_t)i].en; g.enWest += sp + narrLines_[(size_t)i].enWest;
                g.pl += sp + narrLines_[(size_t)i].pl; g.plWest += sp + narrLines_[(size_t)i].plWest;
            }
            groups_.push_back(g);
            put(O_COLOUR, 0);
            put(O_TEXT, (int)groups_.size() - 1, g.en);
        }
    };
    bool page = true;   // still before the page of text
    std::string bg;
    for (size_t i = 0; i < ops_.size(); ++i) {
        Op o = ops_[i];
        if (o.op == O_NARRLINE) continue;
        if (o.op == O_NARR) { page = false; put(O_FADEOUT, 0); put(O_CLEAR, 0); continue; }
        if (o.op == O_BG) bg = o.s;
        if (o.op == O_UNTIL && bg == "ED10") { put(O_WAIT, 110); put(O_CLEAR, 0); tell(bg); put(O_WAIT, 60); }
        out.push_back(o); off.push_back(textOffset_[i]);
        if (o.op == O_FADEIN && page) tell(bg);
        if (o.op == O_FADEOUT && page) put(O_CLEAR, 0);
    }
    ops_ = out; textOffset_ = off;
}

bool VisualScene::load(const std::string& scriptsDir, int scene, bool told) {
    for (SDL_Texture* t : aniTex_) if (t) SDL_DestroyTexture(t);
    for (SDL_Texture* t : aniWestTex_) if (t) SDL_DestroyTexture(t);
    *this = VisualScene{};
    scene_ = scene;
    assetsDir_ = scriptsDir.substr(0, scriptsDir.find_last_of("/\\"));
    std::ifstream f(gamedir::at(scriptsDir + "/visual_sc" + std::to_string(scene) + ".tsv"));
    if (!f) return false;
    std::string line;
    static const struct { const char* n; int op; } kNames[] = {
        {"BG", O_BG}, {"SLOT", O_SLOT}, {"FADEIN", O_FADEIN}, {"FADEOUT", O_FADEOUT}, {"SHOW", O_SHOW},
        {"STAMP", O_STAMP}, {"DIM", O_DIM}, {"COLOUR", O_COLOUR}, {"LINE", O_LINE}, {"TEXT", O_TEXT},
        {"CLEAR", O_CLEAR}, {"WAIT", O_WAIT}, {"WAITVOICE", O_WAITVOICE}, {"VOICE", O_VOICE}, {"SFX", O_SFX},
        {"BLACK", O_BLACK}, {"FALL", O_FALL}, {"END", O_END}, {"UNTIL", O_UNTIL}, {"NARRLINE", O_NARRLINE}, {"NARR", O_NARR},
        {"STAFF", O_STAFF}, {"ANI", O_ANI}, {"CHAN", O_CHAN}};
    int lastLine = 0, segLine = -1;
    // VISUAL.COM text ids: one id can hold two speakers (scene 0 id 19: the children's "Are you strong, Miss?",
    // then Rusty's "Huh?" after SHOW 3 / COLOUR 8 / VOICE 17), and one voice clip often runs over several ids
    // (id 8 "...the Mayor," CLEAR id 9 "would you?" WAITVOICE). The port's window is one key press per id, so
    // an id spoken by a new speaker opens its own window, and an id with no voice of its own that still runs
    // under the same clip and speaker joins the window before it (it would read as a silent line otherwise).
    std::vector<std::string> lines;
    int maxG = -1;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
        if (line.compare(0, 5, "TEXT\t") == 0) maxG = std::max(maxG, std::atoi(line.c_str() + 5));
    }
    groups_.assign(maxG + 1, Group{});
    std::vector<int> mergedTo(maxG + 1, -1), parts(maxG + 1, 0);
    std::vector<std::vector<int>> splitIdx(maxG + 1);
    int curG = -1, curOrig = -1;
    bool speakerChanged = false, voiceSince = false, voiceOpen = false, joinSpace = false;
    for (const std::string& ln : lines) {
        line = ln;
        if (line.empty() || line[0] == '#') continue;
        auto t = splitTabs(line);
        if (t[0] == "PAL") {
            std::vector<SDL_Color> pal(16, SDL_Color{ 0, 0, 0, 255 });
            for (int i = 0; i < 16 && i + 1 < (int)t.size(); ++i) {
                unsigned v = (unsigned)std::stoul(t[i + 1], nullptr, 16);
                pal[i] = SDL_Color{ (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v, 255 };
            }
            if (pals_.empty()) for (int i = 0; i < 16; ++i) pal_[i] = pal[i];   // text colours before the first PAL op
            pals_.push_back(pal);
            Op po; po.op = O_PAL; po.a = (int)pals_.size() - 1;
            textOffset_.push_back(0);
            ops_.push_back(po);
            continue;
        }
        if (t[0] == "SEQMEM" && t.size() > 2) {
            seqBase_ = std::atoi(t[1].c_str());
            for (size_t i = 0; i + 1 < t[2].size(); i += 2) seqMem_.push_back((uint8_t)std::stoul(t[2].substr(i, 2), nullptr, 16));
            continue;
        }
        Op o; o.op = -1;
        for (const auto& k : kNames) if (t[0] == k.n) o.op = k.op;
        if (o.op < 0) continue;
        auto num = [&](size_t i) { return i < t.size() ? std::atoi(t[i].c_str()) : 0; };
        switch (o.op) {
            case O_BG: o.s = t.size() > 1 ? t[1] : ""; o.b = num(2); o.c = num(3); break;
            case O_SLOT: o.a = num(1); o.s = t.size() > 2 ? t[2] : ""; o.b = num(3); o.c = num(4); break;
            case O_TEXT: o.a = num(1); o.s = t.size() > 2 ? t[2] : ""; break;
            case O_ANI: o.s = t.size() > 1 ? t[1] : ""; break;
            case O_CHAN: o.a = num(1); o.b = num(2); break;
            case O_FALL: o.a = num(1); o.b = num(2); break;   // VSyncs, slot of the shaft strip
            case O_NARRLINE: {
                auto at = [&](size_t i) { return i < t.size() ? t[i] : std::string(); };
                narrLines_.push_back({ at(1), at(2).empty() ? at(1) : at(2), at(3), at(4).empty() ? at(3) : at(4) });
                o.a = (int)narrLines_.size() - 1;
                break;
            }
            default: o.a = num(1); break;
        }
        if (o.op == O_SHOW || o.op == O_COLOUR || o.op == O_DIM) speakerChanged = true;
        if (o.op == O_VOICE) { voiceSince = true; voiceOpen = true; }
        if (o.op == O_WAITVOICE) voiceOpen = false;
        if (o.op == O_TEXT && o.a >= 0 && o.a <= maxG) {
            const int orig = o.a;
            if (orig == curOrig) {
                if (speakerChanged) {                        // same id, new speaker: its own window
                    const int idx = (int)groups_.size();
                    groups_.push_back(Group{});
                    ++parts[orig];
                    splitIdx[orig].push_back(idx);
                    curG = idx;
                }
            } else if (curG >= 0 && !speakerChanged && !voiceSince && voiceOpen) {
                // continuation under the same clip: into the open window, without the CLEAR between them
                mergedTo[orig] = curG;
                joinSpace = true;
                for (int k = (int)ops_.size() - 1; k >= 0 && ops_[k].op != O_TEXT; --k)
                    if (ops_[k].op == O_CLEAR) { ops_.erase(ops_.begin() + k); textOffset_.erase(textOffset_.begin() + k); }
            } else {
                curG = orig;
            }
            curOrig = orig;
            o.a = curG;
            speakerChanged = voiceSince = false;
        }
        textOffset_.push_back(0);
        if (o.op == O_LINE) lastLine = o.a;
        if (o.op == O_TEXT) {
            if (o.a >= (int)groups_.size()) groups_.resize(o.a + 1);
            if (groups_[o.a].en.empty()) segLine = lastLine;
            std::string& en = groups_[o.a].en;
            // a new text row inside the same window reads as a space in the port's wrapped box
            if (!en.empty() && (lastLine != segLine || joinSpace) && en.back() != ' ' && o.s.front() != ' ') en += ' ';
            joinSpace = false;
            segLine = lastLine;
            textOffset_.back() = BitmapFont::utf8Length(en);
            en += o.s;
        }
        ops_.push_back(o);
    }
    std::ifstream p(gamedir::at(scriptsDir + "/visual_sc" + std::to_string(scene) + "_pl.tsv"));
    while (p && std::getline(p, line)) {
        if (line.empty() || line[0] == '#') continue;
        auto t = splitTabs(line);
        if (t.size() < 4) continue;
        // "19" = the id's first window, "19.1" = the window its second speaker opened (see above)
        int g = std::atoi(t[0].c_str());
        const size_t dot = t[0].find('.');
        const int part = dot == std::string::npos ? 0 : std::atoi(t[0].c_str() + dot + 1);
        if (g < 0 || g > maxG) continue;
        if (part > 0) {
            if (part > (int)splitIdx[g].size()) continue;
            g = splitIdx[g][part - 1];
        } else if (mergedTo[g] >= 0) {               // continuation: its Polish text joins the window too
            Group& m = groups_[mergedTo[g]];
            if (!m.pl.empty() && m.pl.back() != ' ' && !t[3].empty() && t[3].front() != ' ') m.pl += ' ';
            m.pl += t[3];
            continue;
        }
        groups_[g].nameEn = t[1]; groups_[g].namePl = t[2]; groups_[g].pl = t[3];
    }
    if (told && scene == 6) tellUnderPictures();
    running_ = !ops_.empty();
    return running_;
}

bool VisualScene::groupComplete() const {
    return shownGroup_ >= 0 && shownGroup_ < (int)groups_.size()
        && revealEn_ >= (float)BitmapFont::utf8Length(groups_[shownGroup_].en) && revealEn_ >= (float)typeEnd_;
}

// The window on screen is over once the script reaches (past pauses / colour / row changes) something that wipes or
// replaces it.
bool VisualScene::windowEndsAt(size_t i) const {
    for (; i < ops_.size(); ++i) {
        const Op& o = ops_[i];
        if (o.op == O_WAIT || o.op == O_WAITVOICE || o.op == O_COLOUR || o.op == O_LINE) continue;
        if (o.op == O_TEXT) return o.a != shownGroup_;
        return o.op == O_CLEAR || o.op == O_FADEOUT || o.op == O_BG || o.op == O_END || o.op == O_NARR
            || o.op == O_STAFF || o.op == O_UNTIL || o.op == O_BLACK || o.op == O_VOICE || o.op == O_SHOW || o.op == O_DIM;
    }
    return true;
}

// From VOICE on: the letters that belong to the clip, and the rests between them, fill the time somebody speaks.
void VisualScene::paceVoice(AudioEngine& audio, int voice) {
    charV_ = kCharV;
    const float len = audio.voiceSeconds(voice) * kVSyncHz;
    voiceEndV_ = clockV_ + len;
    if (len <= 0.0f) return;
    float rests = 0.0f, pending = 0.0f; int chars = 0;
    for (size_t i = pc_ + 1; i < ops_.size(); ++i) {
        const Op& o = ops_[i];
        if (o.op == O_VOICE || o.op == O_WAITVOICE || o.op == O_FADEOUT || o.op == O_BG || o.op == O_END || o.op == O_UNTIL || o.op == O_SHOW) break;
        if (o.op == O_WAIT) pending += (float)o.a;
        if (o.op == O_TEXT) { chars += BitmapFont::utf8Length(o.s); rests += pending; pending = 0.0f; }
    }
    if (chars > 0) charV_ = std::clamp((len - rests) / (float)chars, 1.5f, 14.0f);
}

// Port: how long a window has to stay for its text to be read without hurry: 1.4 s and 14 letters a second.
float VisualScene::readNeed(int group) const {
    if (group < 0 || group >= (int)groups_.size()) return 0.0f;
    const Group& g = groups_[(size_t)group];
    return 80.0f + 4.0f * (float)BitmapFont::utf8Length(pl_ && !g.pl.empty() ? g.pl : g.en);
}

// Scene 6 has no voices. The original cuts its pictures by a clock (op 18): "Well..." stood for half a minute, the tale after it
// ran away. Here the lips move for three quarters of the reading time, and the picture goes when its last window has been read.
void VisualScene::paceEnding() {
    const int chars = shownGroup_ >= 0 && shownGroup_ < (int)groups_.size() ? BitmapFont::utf8Length(groups_[(size_t)shownGroup_].en) : 0;
    charV_ = chars > 0 ? std::clamp(readNeed(shownGroup_) * 0.75f / (float)chars, kShowCharV, kEndingCharV) : kEndingCharV;
}

bool VisualScene::step(AudioEngine& audio) {
    if (pc_ >= ops_.size()) { running_ = false; return false; }
    if (!auto_ && shownGroup_ != ackGroup_ && groupComplete() && windowEndsAt(pc_)) {
        const int k = ops_[pc_].op;
        if (k == O_WAIT || k == O_WAITVOICE) { ++pc_; return true; }   // the key press replaces the closing pause
        if (k != O_COLOUR && k != O_LINE) { waitKey_ = true; return false; }
    }
    if (auto_ && ff_ == 0 && shownGroup_ != heldGroup_ && groupComplete() && windowEndsAt(pc_)) {
        const int k = ops_[pc_].op;
        if (k != O_WAIT && k != O_WAITVOICE && k != O_COLOUR && k != O_LINE) {   // AUTO: nothing goes before it can be read
            heldGroup_ = shownGroup_;
            const float left = readNeed(shownGroup_) - (clockV_ - winV_);
            if (left > 0.0f) { waitV_ = left; return false; }
        }
    }
    const Op& o = ops_[pc_];
    static const bool lg = std::getenv("RUSTY_LIPLOG") != nullptr;
    if (lg) std::printf("[vis] sc %d t %.0f op %d a %d b %d voiceEnd %.0f charV %.2f %s\n", scene_, clockV_, o.op, o.a, o.b, voiceEndV_, charV_, o.s.substr(0, 30).c_str());
    switch (o.op) {
        case O_BG: bg_ = o.s; bgX_ = o.b; bgY_ = o.c; stamps_.clear(); stampPos_.clear(); black_ = false; fadeLevel_ = 0.0f; lastGroup_ = prevGroup_ = -1;
            silent_ = scene_ == 6;
            ++picN_;
            for (size_t i = pc_ + 1; silent_ && i < ops_.size() && ops_[i].op != O_BG; ++i) if (ops_[i].op == O_TEXT) silent_ = false;
            if (silent_ && told_) bgY_ += 32;
            baseX_ = o.b; baseY_ = o.c; baseOwner_ = -1; patches_.clear(); break;   // loaded dark
        case O_PAL: if (o.a >= 0 && o.a < (int)pals_.size()) { for (int i = 0; i < 16; ++i) pal_[i] = pals_[o.a][i]; aniTexDirty_ = true; } break;
        case O_ANI: loadAni(o.s); break;
        case O_CHAN: if (o.a >= 0 && o.a < 4) { chans_[o.a].on = o.b >= 0; chans_[o.a].cd = 0; chans_[o.a].ptr = o.b; } break;
        case O_SLOT: if (o.a >= 0 && o.a < 8) { const Slot old = slots_[o.a]; Slot& n = slots_[o.a]; n = Slot{}; n.img = o.s; n.x = o.b; n.y = o.c; if (old.shown) { n.was = old.img; n.wasX = old.x; n.wasY = old.y; n.wasDim = old.dim; } } break;
        case O_FADEIN: fadeDir_ = 1; waitV_ = (float)kFadeV; break;
        case O_FADEOUT: fadeDir_ = -1; waitV_ = (float)kFadeV; lastGroup_ = prevGroup_ = -1; break;
        case O_SHOW: charV_ = kCharV; if (o.a >= 0 && o.a < 8) { Slot& sl = slots_[o.a]; if (!sl.shown || sl.dim) { sl.showT = 0.0f; sl.relit = sl.shown; } sl.shown = true; sl.dim = false; sl.z = ++zTop_;
            baseX_ = sl.x; baseY_ = sl.y; baseOwner_ = o.a;
            patches_.erase(std::remove_if(patches_.begin(), patches_.end(), [&](const Patch& p) { return p.owner == o.a; }), patches_.end()); } break;
        case O_STAMP:
            if (o.a >= 0 && o.a < 8) { stamps_.push_back(slots_[o.a].img); stampPos_.push_back({ slots_[o.a].x, slots_[o.a].y });
                baseX_ = slots_[o.a].x; baseY_ = slots_[o.a].y; baseOwner_ = -1; }
            break;
        case O_DIM: if (o.a >= 0 && o.a < 8) { slots_[o.a].dim = true; slots_[o.a].dimT = 0.0f; } break;   // 0x3423: 0x55/0xAA mesh in colour 0
        case O_COLOUR: colour_ = std::clamp(o.a, 0, 15); break;
        case O_LINE: break;
        case O_TEXT: {
            if (o.a != shownGroup_) {
                // port (hi-res box): a new group of the same speaker may stay under the previous one
                prevGroup_ = -1;
                if (lastGroup_ >= 0 && lastGroup_ < (int)groups_.size() && o.a >= 0 && o.a < (int)groups_.size()
                    && !groups_[o.a].nameEn.empty() && groups_[o.a].nameEn == groups_[lastGroup_].nameEn)
                    prevGroup_ = lastGroup_;
                lastGroup_ = -1;
                shownGroup_ = o.a; revealEn_ = 0.0f; shownEn_ = 0.0f; winV_ = clockV_;
            }
            if (scene_ == 6) paceEnding();
            const int start = textOffset_[pc_];
            revealEn_ = std::max(revealEn_, (float)start);
            typeEnd_ = start + BitmapFont::utf8Length(o.s);
            restV_ = kRestV;
            ++pc_;
            return false;   // typing blocks in update()
        }
        case O_CLEAR: {
            if (lg && shownGroup_ >= 0 && shownGroup_ < (int)groups_.size())
                std::printf("[win] sc %d %.1f s, reading %.1f s: %s\n", scene_, (clockV_ - winV_) / kVSyncHz, readNeed(shownGroup_) / kVSyncHz, (pl_ ? groups_[(size_t)shownGroup_].pl : groups_[(size_t)shownGroup_].en).c_str());
            const bool full = shownGroup_ >= 0 && shownGroup_ < (int)groups_.size()
                && revealEn_ >= (float)BitmapFont::utf8Length(groups_[shownGroup_].en);
            lastGroup_ = full ? shownGroup_ : -1;
            prevGroup_ = -1;
            shownGroup_ = -1; revealEn_ = 0.0f; typeEnd_ = 0; shownEn_ = 0.0f;
            break;
        }
        case O_WAIT:
            waitV_ = (float)o.a;
            if (shownGroup_ >= 0) { waitV_ = std::min(waitV_, restV_); restV_ -= waitV_; }
            ++pc_; return false;
        case O_WAITVOICE: waitVoice_ = true; ++pc_; return false;
        case O_VOICE: audio.playVoice(o.a); paceVoice(audio, o.a); break;
        case O_SFX: if (o.a == 0x16) { audio.playSfx(SfxId::SSG_16); quakeV_ = 10.0f; } break;   // PMD SSG effect (API 0x16)
        case O_BLACK: patches_.clear(); black_ = true; stamps_.clear(); stampPos_.clear(); for (auto& s : slots_) s.shown = false; lastGroup_ = prevGroup_ = -1; break;
        case O_END:
            // port: several scripts end right after their last line (scene 1's laugh, scene 3's 30-VSync pause), which
            // the original's short Japanese lines got away with; in auto mode the last window stays readable first:
            // 100 VSyncs + 4 a character of the longer text, counted from the end of its typing.
            if (auto_ && !endHeld_ && ff_ == 0 && shownGroup_ >= 0 && shownGroup_ < (int)groups_.size()) {
                endHeld_ = true;
                const Group& g = groups_[shownGroup_];
                const int len = std::max(BitmapFont::utf8Length(g.en), BitmapFont::utf8Length(g.pl));
                const float need = 100.0f + 4.0f * (float)len - (clockV_ - doneV_);
                if (need > 0.0f) { waitV_ = need; return false; }
            }
            running_ = false; return false;
        case O_FALL:   // native 0x140: the shaft fall (slot image = wall strip, .ani frames 0 / 1 = falling Rusty)
            if (o.b >= 0 && o.b < 8 && !slots_[o.b].img.empty() && ff_ == 0) {
                fallSlot_ = o.b; fallLen_ = (float)std::max(1, o.a); fallT_ = 0.0f;
                patches_.clear(); black_ = true; stamps_.clear(); stampPos_.clear();   // 0x3396: graphics cleared first
                for (auto& s : slots_) s.shown = false;
                ++pc_; return false;
            }
            break;
        case O_UNTIL:
            if (ownClock_) {   // a picture with nothing told under it is looked at for 4.3 s
                if (shownGroup_ < 0 && ff_ == 0 && clockV_ - picV_ < 240.0f) waitV_ = 240.0f - (clockV_ - picV_);
                ++pc_; return waitV_ <= 0.0f;
            }
            if (clockV_ < (float)o.a) { untilV_ = (float)o.a; ++pc_; return false; } break;
        case O_NARRLINE: narrPage_.push_back(o.a); break;
        case O_NARR: narrState_ = 1; narrT_ = 0.0f; narrUntil_ = (float)o.a; {
            float n = 0.0f;
            for (int i : narrPage_) n += 4.0f * (float)BitmapFont::utf8Length(pl_ ? narrLines_[(size_t)i].pl : narrLines_[(size_t)i].en);
            narrUntil_ = std::max(narrUntil_, clockV_ + 80.0f + n);
            ownClock_ = true;
        } ++pc_; return false;
        case O_STAFF: staff_ = true; running_ = false; return false;
    }
    ++pc_;
    if (o.op == O_FADEIN || o.op == O_FADEOUT) return false;
    return true;
}

void VisualScene::advance(AudioEngine& audio) {
    if (!running_) return;
    if (waitKey_) {
        waitKey_ = false; charV_ = kCharV; voiceEndV_ = 0.0f; ackGroup_ = shownGroup_; audio.stopVoice();
        return;
    }
    // the first press fills the window; whoever is speaking goes on with voice and lips
    if (shownGroup_ >= 0 && shownGroup_ < (int)groups_.size() && clockV_ < voiceEndV_
        && shownEn_ < (float)BitmapFont::utf8Length(groups_[shownGroup_].en) && revealEn_ < (float)BitmapFont::utf8Length(groups_[shownGroup_].en)) {
        shownEn_ = (float)BitmapFont::utf8Length(groups_[shownGroup_].en);
        return;
    }
    const bool spoken = shownGroup_ >= 0 && shownGroup_ < (int)groups_.size() && clockV_ < voiceEndV_;   // all to be read already: on
    const bool windowDone = spoken || shownGroup_ < 0 || shownGroup_ >= (int)groups_.size()
        || (std::max(revealEn_, shownEn_) >= (float)BitmapFont::utf8Length(groups_[shownGroup_].en) && revealEn_ >= (float)typeEnd_);
    if (windowDone) { audio.stopVoice(); voiceEndV_ = 0.0f; charV_ = kCharV; }
    ff_ = windowDone ? 2 : 1;
}

void VisualScene::update(float dt, AudioEngine& audio) {
    float v = dt * kVSyncHz;   // VSyncs this frame
    clockV_ += v;
    animAcc_ += v;
    for (int g = 0; animAcc_ >= 1.0f && g < 16; ++g) { animAcc_ -= 1.0f; tickChannels(); }
    if (animAcc_ >= 1.0f) animAcc_ = 0.0f;
    quakeV_ = std::max(0.0f, quakeV_ - v);
    if (shownGroup_ >= 0 && shownGroup_ < (int)groups_.size())   // the window's own (faster) typing
        shownEn_ = std::min((float)BitmapFont::utf8Length(groups_[shownGroup_].en), shownEn_ + v / kShowCharV);
    for (auto& sl : slots_) { sl.showT += v; sl.dimT += v; }
    for (int guard = 0; guard < 4096 && running_; ++guard) {
        if (waitKey_) { ff_ = 0; return; }
        if (ff_ != 0 && fadeDir_ == 0) {                    // a button hurries the words and the waits, a fade keeps its pace: cut short it is a jump
            // fast mode: no waits, no typing; stop where the next window starts (1) or where its voice / text starts (2)
            if (fallLen_ > 0.0f) { fallLen_ = 0.0f; fadeLevel_ = 0.0f; }
            waitV_ = 0.0f; waitVoice_ = false; revealEn_ = std::max(revealEn_, (float)typeEnd_);
            // scene 6: a press jumps the clock to the next picture change and stops on the text page to be read
            if (untilV_ >= 0.0f) { clockV_ = std::max(clockV_, untilV_); untilV_ = -1.0f; }
            if (narrState_ == 1) { narrState_ = 2; narrT_ = 99.0f; fadeLevel_ = 0.5f; ff_ = 0; continue; }
            if (narrState_ >= 2) { clockV_ = std::max(clockV_, narrUntil_); narrState_ = 0; fadeLevel_ = 0.0f; narrPage_.clear(); }
            if (pc_ >= ops_.size()) { ff_ = 0; continue; }
            const Op& n = ops_[pc_];
            const bool newText = n.op == O_TEXT && n.a != shownGroup_;
            const bool shownAll = shownGroup_ >= 0 && shownGroup_ < (int)groups_.size()
                && revealEn_ >= (float)BitmapFont::utf8Length(groups_[shownGroup_].en);
            if (ff_ == 1 && (shownAll || n.op == O_CLEAR || newText || n.op == O_END || n.op == O_BG)) { ff_ = 0; continue; }
            if (ff_ == 2 && (n.op == O_VOICE || newText || n.op == O_END || n.op == O_BG || n.op == O_NARR)) { ff_ = 0; continue; }
            step(audio);
            continue;
        }
        if (fallLen_ > 0.0f) {
            fallT_ += v; v = 0.0f;
            // 0x1D9: every 4th VSync one palette step, 0xF1 up to 1 (16 steps); from VSync 700 back down to 0xF0
            const int st = (int)fallT_ / 4;
            fadeLevel_ = fallT_ < 700.0f ? std::min(1.0f, (st + 1) / 16.0f)
                                         : std::max(0.0f, 1.0f - ((int)(fallT_ - 700.0f) / 4 + 1) / 16.0f);
            if (fallT_ < fallLen_) return;
            fallLen_ = 0.0f; fadeLevel_ = 0.0f;
            continue;
        }
        if (fadeDir_ != 0) {
            const float used = std::min(v, waitV_);
            waitV_ -= used; v -= used;
            const float k = 1.0f - waitV_ / (float)kFadeV;
            fadeLevel_ = fadeDir_ > 0 ? k : 1.0f - k;
            if (waitV_ > 0.0f) return;
            fadeLevel_ = fadeDir_ > 0 ? 1.0f : 0.0f;
            if (fadeDir_ > 0) picV_ = clockV_;
            fadeDir_ = 0;
            continue;
        }
        if (waitV_ > 0.0f) {
            const float used = std::min(v, waitV_);
            waitV_ -= used; v -= used;
            if (waitV_ > 0.0f) return;
            continue;
        }
        if (untilV_ >= 0.0f) {
            if (clockV_ < untilV_) return;
            untilV_ = -1.0f;
            continue;
        }
        if (narrState_ != 0) {
            // native 0x3CA: palette 0 -> 0xF8 (8 levels), the page waits for VSync count narrUntil_, then 0xF8 -> 0xF1
            narrT_ += v; v = 0.0f;
            if (narrState_ == 1) {
                fadeLevel_ = 1.0f - 0.5f * std::min(1.0f, narrT_ / 32.0f);
                if (narrT_ < 32.0f) return;
                narrState_ = 2; narrT_ = 0.0f;
            }
            if (narrState_ == 2) {
                if (clockV_ < narrUntil_) return;
                narrState_ = 3; narrT_ = 0.0f;
            }
            fadeLevel_ = 0.5f * (1.0f - std::min(1.0f, narrT_ / 28.0f));
            if (narrT_ < 28.0f) return;
            narrState_ = 0; fadeLevel_ = 0.0f; narrPage_.clear();
            continue;
        }
        if (waitVoice_) {
            static const bool byClock = std::getenv("RUSTY_VOICECLOCK") != nullptr;   // test: headless runs faster than the sound card
            if (byClock ? clockV_ < voiceEndV_ : audio.isVoicePlaying()) return;
            waitVoice_ = false;
            continue;
        }
        if (revealEn_ < (float)typeEnd_) {
            const float need = ((float)typeEnd_ - revealEn_) * charV_;
            const float used = std::min(v, need);
            revealEn_ += used / charV_; v -= used;
            if (used < need) return;
            revealEn_ = (float)typeEnd_;
            doneV_ = clockV_;
            continue;
        }
        step(audio);
    }
}


void VisualScene::loadAni(const std::string& name) {
    aniFrames_.clear(); aniTexDirty_ = true;
    std::ifstream f(gamedir::at(assetsDir_ + "/orig/ANI/" + name + ".bin"), std::ios::binary);
    if (!f) return;
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    auto w16 = [&](size_t a) { return a + 1 < d.size() ? (int)(d[a] | (d[a + 1] << 8)) : 0; };
    const int n = w16(0) / 2;
    for (int i = 0; i < n; ++i) {
        const size_t o = (size_t)w16((size_t)i * 2);
        AniFrame fr;
        const int dst = w16(o), wb = w16(o + 2), h = w16(o + 4);
        fr.dx = (dst % 80) * 8; fr.dy = dst / 80; fr.w = wb * 8; fr.h = h;
        const size_t plane = (size_t)wb * h;
        if (wb <= 0 || h <= 0 || o + 6 + 4 * plane > d.size()) { aniFrames_.push_back(fr); continue; }
        fr.idx.assign((size_t)fr.w * h, 0);
        for (int pl = 0; pl < 4; ++pl)
            for (size_t b = 0; b < plane; ++b) {
                const uint8_t byte = d[o + 6 + pl * plane + b];
                const size_t row = b / wb, col = b % wb;
                for (int bit = 0; bit < 8; ++bit)
                    if (byte & (0x80 >> bit)) fr.idx[row * fr.w + col * 8 + bit] |= (uint8_t)(1 << pl);
            }
        aniFrames_.push_back(std::move(fr));
    }
    // WEST overrides
    aniWest_.assign(aniFrames_.size(), AniWest{});
    aniHasWest_ = false;
    std::ifstream m(gamedir::at(assetsDir_ + "/west/ANI/" + name + ".meta"));
    std::string line;
    while (m && std::getline(m, line)) {
        if (line.empty() || line[0] == '#') continue;
        const std::vector<std::string> fl = splitTabs(line);
        if (fl.size() < 6) continue;
        const int fr = std::atoi(fl[0].c_str());
        if (fr < 0 || fr >= (int)aniWest_.size()) continue;
        ImageFile im;
        if (!loadImage(assetsDir_ + "/west/ANI/" + fl[5], im) || im.w > 640 || im.h > 400) continue;
        const uint32_t w = im.w, h = im.h;
        AniWest& aw = aniWest_[(size_t)fr];
        aw.dx = std::atoi(fl[1].c_str()); aw.dy = std::atoi(fl[2].c_str()); aw.w = (int)w; aw.h = (int)h;
        aw.rgba = std::move(im.px);
        aniHasWest_ = true;
    }
}

void VisualScene::tickChannels() {
    for (Chan& c : chans_) {
        if (!c.on) continue;
        if (c.cd > 0) { --c.cd; continue; }
        const int a = c.ptr - seqBase_;
        if (a < 0 || a + 1 >= (int)seqMem_.size()) { c.on = false; continue; }
        const uint8_t fr = seqMem_[(size_t)a];
        if (fr == 0xFF) {
            if (a + 2 >= (int)seqMem_.size()) { c.on = false; continue; }
            c.ptr = seqMem_[(size_t)a + 1] | (seqMem_[(size_t)a + 2] << 8);
            continue;
        }
        pastePatch(fr);
        c.cd = seqMem_[(size_t)a + 1];
        c.ptr += 2;
    }
}

void VisualScene::pastePatch(int frame) {
    if (frame < 0 || frame >= (int)aniFrames_.size() || aniFrames_[(size_t)frame].idx.empty()) return;
    const AniFrame& f = aniFrames_[(size_t)frame];
    for (auto it = patches_.begin(); it != patches_.end(); ++it) {
        const AniFrame& g = aniFrames_[(size_t)it->frame];
        if (it->owner == baseOwner_ && g.dx == f.dx && g.dy == f.dy) { it->frame = frame; it->x = baseX_; it->y = baseY_; return; }
    }
    patches_.push_back({ frame, baseOwner_, baseX_, baseY_ });
}

void VisualScene::drawPatches(SDL_Renderer* r, int owner, int ox, int oy, uint8_t alpha, bool western) const {
    if (patches_.empty()) return;
    if (aniTexDirty_) {
        for (SDL_Texture* t : aniTex_) if (t) SDL_DestroyTexture(t);
        for (SDL_Texture* t : aniWestTex_) if (t) SDL_DestroyTexture(t);
        aniTex_.assign(aniFrames_.size(), nullptr);
        aniWestTex_.assign(aniFrames_.size(), nullptr);
        aniTexDirty_ = false;
    }
    for (const Patch& p : patches_) {
        if (p.owner != owner || p.frame >= (int)aniFrames_.size()) continue;
        const int bx = ox + (p.x - (owner < 0 ? 0 : p.x)), by = oy + (p.y - (owner < 0 ? 0 : p.y));
        if (western && (size_t)p.frame < aniWest_.size() && !aniWest_[(size_t)p.frame].rgba.empty()) {
            const AniWest& aw = aniWest_[(size_t)p.frame];
            SDL_Texture*& wt = aniWestTex_[(size_t)p.frame];
            if (!wt) {
                wt = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, aw.w, aw.h);
                if (!wt) continue;
                SDL_UpdateTexture(wt, nullptr, aw.rgba.data(), aw.w * 4);
                SDL_SetTextureBlendMode(wt, SDL_BLENDMODE_BLEND);
            }
            SDL_SetTextureAlphaMod(wt, alpha);
            SDL_Rect d{ bx + aw.dx, by + aw.dy, aw.w, aw.h };
            SDL_RenderCopy(r, wt, nullptr, &d);
            continue;
        }
        // WEST without a repainted frame: the PC-98 cel would show as a block of the old palette on the repainted
        // portrait (VS1 villagers), so it stays undrawn as before
        if (western) continue;
        const AniFrame& f = aniFrames_[(size_t)p.frame];
        SDL_Texture*& t = aniTex_[(size_t)p.frame];
        if (!t) {
            t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, f.w, f.h);
            if (!t) continue;
            std::vector<uint32_t> px((size_t)f.w * f.h);
            for (size_t i = 0; i < px.size(); ++i) {
                const SDL_Color c = pal_[f.idx[i] & 15];
                px[i] = 0xFF000000u | ((uint32_t)c.b << 16) | ((uint32_t)c.g << 8) | c.r;
            }
            SDL_UpdateTexture(t, nullptr, px.data(), f.w * 4);
            SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        }
        SDL_SetTextureAlphaMod(t, alpha);
        SDL_Rect d{ bx + f.dx, by + f.dy, f.w, f.h };
        SDL_RenderCopy(r, t, nullptr, &d);
    }
}

void VisualScene::drawAniFrame(SDL_Renderer* r, int frame, int x, int y, bool western) const {
    if (frame < 0 || frame >= (int)aniFrames_.size()) return;
    if (aniTexDirty_ || aniTex_.size() != aniFrames_.size()) {
        for (SDL_Texture* t : aniTex_) if (t) SDL_DestroyTexture(t);
        for (SDL_Texture* t : aniWestTex_) if (t) SDL_DestroyTexture(t);
        aniTex_.assign(aniFrames_.size(), nullptr);
        aniWestTex_.assign(aniFrames_.size(), nullptr);
        aniTexDirty_ = false;
    }
    if (western && (size_t)frame < aniWest_.size() && !aniWest_[(size_t)frame].rgba.empty()) {
        const AniWest& aw = aniWest_[(size_t)frame];
        SDL_Texture*& wt = aniWestTex_[(size_t)frame];
        if (!wt) {
            wt = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, aw.w, aw.h);
            if (!wt) return;
            SDL_UpdateTexture(wt, nullptr, aw.rgba.data(), aw.w * 4);
            SDL_SetTextureBlendMode(wt, SDL_BLENDMODE_BLEND);
        }
        SDL_SetTextureAlphaMod(wt, 255);
        SDL_Rect d{ x, y, aw.w, aw.h };
        SDL_RenderCopy(r, wt, nullptr, &d);
        return;
    }
    const AniFrame& f = aniFrames_[(size_t)frame];
    if (f.idx.empty()) return;
    SDL_Texture*& t = aniTex_[(size_t)frame];
    if (!t) {
        t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ABGR8888, SDL_TEXTUREACCESS_STATIC, f.w, f.h);
        if (!t) return;
        std::vector<uint32_t> px((size_t)f.w * f.h);
        for (size_t i = 0; i < px.size(); ++i) {   // colour 0 left out: the cel falls over the shaft
            const SDL_Color cc = pal_[f.idx[i] & 15];
            px[i] = (f.idx[i] & 15) ? (0xFF000000u | ((uint32_t)cc.b << 16) | ((uint32_t)cc.g << 8) | cc.r) : 0u;
        }
        SDL_UpdateTexture(t, nullptr, px.data(), f.w * 4);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    }
    SDL_SetTextureAlphaMod(t, 255);
    SDL_Rect d{ x, y, f.w, f.h };
    SDL_RenderCopy(r, t, nullptr, &d);
}

// VISUAL native 0x140 (scene 2): the wall strip of the slot is put on screen, its top 64 lines are copied down to
// line 399 for the two walls only (bytes 0x14..0x23 and 0x2C..0x3B: x 160..287 and 352..479, the 64 px shaft between
// stays black), then the whole screen scrolls up 8 lines per VSync (0x32AC). From VSync 150 the .ani frame
// (VSync & 4 ? 1 : 0) is copied at byte column 0x24 (x 288), 146 lines, from screen line -146 one line lower each
// VSync for 546 VSyncs. (The original's 400-line wrap leaves a seam every 64 lines; the port tiles evenly.)
void VisualScene::drawFall(SDL_Renderer* r, Assets& assets, const std::string& baseDir, bool western) const {
    if (fallSlot_ < 0 || fallSlot_ >= 8) return;
    const Slot& sl = slots_[fallSlot_];
    DualTexture* t = assets.getCutsceneTex(r, baseDir, sl.img);
    if (!t || t->h < 64 || t->w < 320) return;
    const int v = (int)fallT_;
    const int scroll = (v * 8) % 64;
    for (int y = -scroll; y < 400; y += 64) {
        SDL_Rect sL{ 0, 0, 128, 64 }, sR{ 192, 0, 128, 64 };
        SDL_Rect dL{ 160, y, 128, 64 }, dR{ 352, y, 128, 64 };
        SDL_RenderCopy(r, t->tex(western), &sL, &dL);
        SDL_RenderCopy(r, t->tex(western), &sR, &dR);
    }
    if (v >= 150 && v < 150 + 546) drawAniFrame(r, (v & 4) ? 1 : 0, 288, -146 + (v - 150), western);
}

// What the keys do in a scene, over its text on the right: "[ESC] SKIP  [TAB] AUTO"; AUTO is lit while it is on. A drawn sign
// of a button needs no brackets.
void VisualScene::drawKeyTags(SDL_Renderer* r, const BitmapFont& font, int y, const std::string& autoKey, const std::string& skipKey, bool autoOn, bool pl, int right) {
    auto named = [](const std::string& k, const char* what) { return ((k[0] & 0x80) ? k : "[" + k + "]") + " " + what; };
    auto tag = [&](const std::string& s, SDL_Color c) {
        const int w = font.measureWidth(s);
        const SDL_Rect box{ right - 12 - w, y, w + 12, 18 };
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 10, 6, 20, 190);
        SDL_RenderFillRect(r, &box);
        font.drawText(r, s, box.x + 7, y + 3, SDL_Color{ 0, 0, 0, 255 });
        font.drawText(r, s, box.x + 6, y + 2, c);
        right = box.x - 6;
    };
    tag(named(autoKey, "AUTO"), autoOn ? SDL_Color{ 120, 220, 255, 255 } : SDL_Color{ 170, 164, 190, 255 });
    tag(named(skipKey, pl ? "POMIŃ" : "SKIP"), SDL_Color{ 170, 164, 190, 255 });
}

void VisualScene::drawNextIcon(SDL_Renderer* r, int x, int y, bool western) {
    // a down-pointing triangle that bobs 3 px (about 1.4 s a cycle) with a dark drop shadow; gold on the
    // western frame, PC-98 white on the original one
    const float t = (float)(SDL_GetTicks() % 1400u) / 1400.0f;
    const int bob = (int)std::lround((0.5f - 0.5f * std::cos(t * 6.2831853f)) * 3.0f);
    const SDL_Color c = western ? SDL_Color{ 255, 214, 110, 255 } : SDL_Color{ 238, 238, 255, 255 };
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    for (int pass = 0; pass < 2; ++pass) {
        const int ox = pass == 0 ? 1 : 0, oy = (pass == 0 ? 1 : 0) + bob;
        if (pass == 0) SDL_SetRenderDrawColor(r, 0, 0, 0, 170);
        else SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
        for (int i = 0; i < 6; ++i) SDL_RenderDrawLine(r, x - 6 + i + ox, y + i + oy, x + 6 - i + ox, y + i + oy);
    }
}

int VisualScene::drawWords(SDL_Renderer* r, const BitmapFont& font, const Words& w, bool western) {
    constexpr int LINE = 15;
    SDL_Texture* face = w.face ? w.face->tex(western) : nullptr;
    const int fw = face ? w.face->w / 2 : 0, x = face ? 14 + fw : 12, width = TrueDots::W - 12 - x;
    const int now = font.wrapLineCount(w.text, width);
    int was = w.before.empty() ? 0 : font.wrapLineCount(w.before, width);
    if (was + now > 3) was = 0;                                    // what was said before stays while both fit
    const int h = std::max(3, now) * LINE + 6, y = TrueDots::H - 5 - h;
    drawFrame(r, 5, y, TrueDots::W - 10, h, western, 255);
    if (face) {
        const SDL_Rect dst{ 8, y + (h - w.face->h / 2) / 2, fw, w.face->h / 2 };
        SDL_RenderCopy(r, face, nullptr, &dst);
    }
    if (was) font.drawWrapped(r, w.before, x, y + 4, width, SDL_Color{ 160, 156, 176, 255 }, 1, LINE);
    font.drawWrapped(r, w.text, x, y + 4 + was * LINE, width, SDL_Color{ 250, 248, 255, 255 }, 1, LINE, w.reveal);
    if (!w.name.empty()) {
        const SDL_Rect lb{ 1, y - 23, font.measureWidth(w.name) + 12, 18 };
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(r, 10, 6, 20, 225);
        SDL_RenderFillRect(r, &lb);
        font.drawText(r, w.name, lb.x + 6, lb.y + 2, SDL_Color{ 255, 214, 110, 255 });
    }
    if (w.next) drawNextIcon(r, TrueDots::W - 14, y + h - 9, western);
    return y - 4;
}

void VisualScene::drawFrame(SDL_Renderer* r, int x, int y, int w, int h, bool western, uint8_t alpha) {
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_Rect bg{ x - 4, y - 4, w + 8, h + 8 };
    if (western) look::pen(r, 16, 10, 28, alpha); else SDL_SetRenderDrawColor(r, 8, 14, 38, alpha);
    SDL_RenderFillRect(r, &bg);
    SDL_Rect inner{ x - 2, y - 2, w + 4, h + 4 };
    if (western) {
        look::pen(r, 214, 168, 78, 255);
        SDL_RenderDrawRect(r, &bg);
        look::pen(r, 162, 26, 44, 255);
        SDL_RenderDrawRect(r, &inner);
        look::pen(r, 252, 224, 132, 255);
        SDL_Rect c[4] = { { x - 5, y - 5, 4, 4 }, { x + w + 1, y - 5, 4, 4 }, { x - 5, y + h + 1, 4, 4 }, { x + w + 1, y + h + 1, 4, 4 } };
        SDL_RenderFillRects(r, c, 4);
    } else {
        SDL_SetRenderDrawColor(r, 120, 180, 255, 255);
        SDL_RenderDrawRect(r, &bg);
        SDL_SetRenderDrawColor(r, 235, 242, 255, 255);
        SDL_RenderDrawRect(r, &inner);
    }
}

void VisualScene::render(SDL_Renderer* r, Assets& assets, const std::string& baseDir, bool western, bool pl, bool fx) const {
    int qx = 0, qy = 0;
    float wave = (fx && fadeLevel_ < 1.0f && !bg_.empty() && narrState_ == 0 && narrPage_.empty()) ? (1.0f - fadeLevel_) * 14.0f : 0.0f;
    if (fx && quakeV_ > 0.0f) { qx = ((int)(clockV_ * 0.5f) & 1) ? 2 : -2; qy = ((int)(clockV_ * 0.7f) & 1) ? 1 : -1; }
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    auto draw = [&](const std::string& name, int x, int y) -> SDL_Rect {
        DualTexture* t = assets.getCutsceneTex(r, baseDir, name);
        if (!t) return SDL_Rect{ 0, 0, 0, 0 };
        SDL_Rect d{ x + qx, y + qy, t->w, t->h };
        if (wave > 0.05f) {
            // fx: the picture ripples in 2-line strips while the palette fades (amplitude falls with the light)
            const int row = platform::traits().coarseEffects ? 4 : 2;
            for (int sy = 0; sy < t->h; sy += row) {
                const int off = (int)std::lround(std::sin((y + sy) * 0.045f + clockV_ * 0.12f) * wave);
                SDL_Rect src{ 0, sy, t->w, std::min(row, t->h - sy) }, dst{ d.x + off, d.y + sy, t->w, src.h };
                SDL_RenderCopy(r, t->tex(western), &src, &dst);
            }
            return d;
        }
        SDL_RenderCopy(r, t->tex(western), nullptr, &d);
        return d;
    };
    // port (F7): a picture on its way in or out is finished in a texture first, then shown through its transition
    const int kind = transitionKind(scene_, picN_ + (fadeDir_ < 0 ? 1 : 0));
    const bool moves = wave > 0.05f && kind != T_WAVE && fadeDir_ != 0 && fallLen_ <= 0.0f && !black_;
    if (moves && !wholePage && (wholePage = platform::pageTarget(r, 640, 400))) SDL_SetTextureBlendMode(wholePage, SDL_BLENDMODE_NONE);
    const bool moving = moves && wholePage;
    SDL_Texture* outside = nullptr;
    SDL_Rect pic{ 0, 0, 0, 0 };
    if (moving) {
        wave = 0.0f;
        outside = SDL_GetRenderTarget(r);
        SDL_SetRenderTarget(r, wholePage);
        SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
        SDL_RenderClear(r);
    }
    if (!black_ && !bg_.empty()) pic = draw(bg_, bgX_, bgY_);
    for (size_t i = 0; i < stamps_.size(); ++i) draw(stamps_[i], stampPos_[i].first, stampPos_[i].second);
    // mouths / eyes pasted into the picture; WEST only for banks with repainted frames (assets/west/ANI)
    if ((!western || aniHasWest_) && !black_) drawPatches(r, -1, qx, qy, 255, western);
    if (moving) {
        SDL_SetRenderTarget(r, outside);
        const SDL_Rect all{ 0, 0, 640, 400 };
        if (SDL_IntersectRect(&pic, &all, &pic)) drawTransition(r, wholePage, smallPlace(r), pic, kind, fadeLevel_);
    }
    if (fallLen_ > 0.0f) drawFall(r, assets, baseDir, western);   // graphics plane; the text stays over it
    // portraits in the order they were shown; a dimmed one keeps its place under the 50% mesh
    std::vector<const Slot*> order;
    for (const auto& s : slots_) if (s.shown) order.push_back(&s);
    std::sort(order.begin(), order.end(), [](const Slot* a, const Slot* b) { return a->z < b->z; });
    static SDL_Texture* mesh = nullptr;
    if (!mesh) {
        mesh = SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STATIC, 256, 256);
        if (mesh) {
            std::vector<uint32_t> px(256 * 256);
            for (int y = 0; y < 256; ++y) for (int x = 0; x < 256; ++x) px[(size_t)y * 256 + x] = ((x + y) & 1) ? 0x000000FFu : 0u;
            SDL_UpdateTexture(mesh, nullptr, px.data(), 256 * 4);
            SDL_SetTextureBlendMode(mesh, SDL_BLENDMODE_BLEND);
        }
    }
    auto drawMesh = [&](const SDL_Rect& d, float m) {
        if (!mesh || m <= 0.0f) return;
        SDL_SetTextureAlphaMod(mesh, (uint8_t)(255 * m));
        for (int py = 0; py < d.h; py += 254) for (int px = 0; px < d.w; px += 254) {
            const SDL_Rect part{ d.x & 1, 0, std::min(254, d.w - px), std::min(254, d.h - py) }, to{ d.x + px, d.y + py, part.w, part.h };
            SDL_RenderCopy(r, mesh, &part, &to);
        }
        SDL_SetTextureAlphaMod(mesh, 255);
    };
    // the shape of a portrait in black, let down on what lies under it in the 32 steps of a fade
    auto shade = [&](SDL_Texture* t, const SDL_Rect& d, float k) {
        if (inkStep(k) == 0) return;
        SDL_BlendMode was = SDL_BLENDMODE_BLEND;
        SDL_GetTextureBlendMode(t, &was);
        SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
        SDL_SetTextureColorMod(t, 0, 0, 0); SDL_SetTextureAlphaMod(t, (uint8_t)(255 * inkStep(k) / INK));
        SDL_RenderCopy(r, t, nullptr, &d);
        SDL_SetTextureColorMod(t, 255, 255, 255); SDL_SetTextureAlphaMod(t, 255); SDL_SetTextureBlendMode(t, was);
    };
    for (const Slot* s : order) {
        DualTexture* t = assets.getCutsceneTex(r, baseDir, s->img);
        if (!t) continue;
        // fx: first the ground (or whoever stood there) goes dark in the shape of the portrait, 8 VSyncs, then it comes out of that dark
        // and slides up 6 px, 12 more; the mesh of a dimmed one comes and goes over 8
        const bool enters = fx && !s->relit;
        const float down = enters ? std::clamp(s->showT / 8.0f, 0.0f, 1.0f) : 1.0f, k = enters ? std::clamp((s->showT - 8.0f) / 12.0f, 0.0f, 1.0f) : 1.0f;
        if (k < 1.0f) {
            if (DualTexture* o = s->was.empty() ? nullptr : assets.getCutsceneTex(r, baseDir, s->was)) {
                const SDL_Rect d{ s->wasX + qx, s->wasY + qy, o->w, o->h };
                if (down < 1.0f) {
                    drawFrame(r, d.x, d.y, d.w, d.h, western, (uint8_t)(195 * (1.0f - down)));
                    SDL_RenderCopy(r, o->tex(western), nullptr, &d);
                    if (s->wasDim) drawMesh(d, 1.0f);
                }
                shade(o->tex(western), d, down < 1.0f ? down : 1.0f - k);
            }
            if (down < 1.0f) {
                const SDL_Rect d{ s->x + qx, s->y + 6 + qy, t->w, t->h };
                drawFrame(r, d.x, d.y, d.w, d.h, western, (uint8_t)(195 * down));
                shade(t->tex(western), d, down);
                continue;
            }
        }
        const int y = s->y + (int)std::lround((1.0f - k) * 6.0f);
        drawFrame(r, s->x + qx, y + qy, t->w, t->h, western, 195);
        inkLevel(t->tex(western), inkStep(k), western);
        SDL_Rect d{ s->x + qx, y + qy, t->w, t->h };
        SDL_RenderCopy(r, t->tex(western), nullptr, &d);
        SDL_SetTextureColorMod(t->tex(western), 255, 255, 255);
        if (k >= 1.0f && (!western || aniHasWest_)) drawPatches(r, (int)(s - slots_), d.x, d.y, 255, western);
        if (s->dim) drawMesh(d, fx ? std::clamp(s->dimT / 8.0f, 0.0f, 1.0f) : 1.0f);
        else if (fx && s->relit) drawMesh(d, 1.0f - std::clamp(s->showT / 8.0f, 0.0f, 1.0f));
    }
    // text window (rows 336..400): white glyphs, edge shading in palette colour [0x3E36]
    SDL_Rect box{ 0, kTextTop, 640, 64 };
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    if (!silent_) SDL_RenderFillRect(r, &box);
    const bool small = assets.font.shrunk;
    if (narrPage_.empty() && !silent_ && !small) drawFrame(r, 10, kTextTop + 4, 620, 56, western, 235);   // the text page uses the whole screen
    if (shownGroup_ >= 0 && shownGroup_ < (int)groups_.size()) {
        const Group& g = groups_[shownGroup_];
        const std::string& base = (pl && !g.pl.empty()) ? g.pl : g.en;
        const std::string& own = pl ? g.plWest : g.enWest;
        const std::string& txt = western && !own.empty() ? own : base;
        const int enLen = std::max(1, BitmapFont::utf8Length(g.en));
        const float shown = std::max(revealEn_, shownEn_);
        int reveal = (int)shown;
        if (&txt != &g.en) reveal = (int)std::lround(shown * BitmapFont::utf8Length(txt) / (float)enLen);
        if (const TrueDots dots{ r, assets.font }) {
            Words w{ txt, pl ? g.namePl : g.nameEn, reveal, waitKey_ };
            if (prevGroup_ >= 0 && prevGroup_ < (int)groups_.size()) { const Group& pg = groups_[prevGroup_]; w.before = (pl && !pg.pl.empty()) ? pg.pl : pg.en; }
            const int top = drawWords(r, assets.font, w, western);
            if (!silent_) drawKeyTags(r, assets.font, top - 19, autoKey_, skipKey_, auto_, pl, TrueDots::W - 1);
        } else {
        const SDL_Color edge = pal_[colour_];
        int ty = kTextTop + 6;
        if (prevGroup_ >= 0 && prevGroup_ < (int)groups_.size()) {
            // port: the box holds 3 lines; keep the same speaker's previous group above when both fit
            const Group& pg = groups_[prevGroup_];
            const std::string& ptxt = (pl && !pg.pl.empty()) ? pg.pl : pg.en;
            const int pn = assets.font.wrapLineCount(ptxt, 600), cn = assets.font.wrapLineCount(txt, 600);
            if (pn + cn <= 3) {
                const SDL_Color dimW{ 190, 186, 200, 255 };
                assets.font.drawWrapped(r, ptxt, 19, ty + 1, 600, edge, 1, 17, -1);
                assets.font.drawWrapped(r, ptxt, 18, ty, 600, dimW, 1, 17, -1);
                ty += pn * 17;
            }
        }
        assets.font.drawWrapped(r, txt, 19, ty + 1, 600, edge, 1, 17, reveal);
        assets.font.drawWrapped(r, txt, 18, ty, 600, SDL_Color{ 250, 248, 255, 255 }, 1, 17, reveal);
        const std::string& nm = pl ? g.namePl : g.nameEn;
        if (!nm.empty()) {
            const int w = assets.font.measureWidth(nm) + 12;
            SDL_Rect lb{ 8, kTextTop - 22, w, 18 };
            SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(r, 10, 6, 20, 210);
            SDL_RenderFillRect(r, &lb);
            SDL_SetRenderDrawColor(r, edge.r, edge.g, edge.b, 255);
            SDL_RenderDrawRect(r, &lb);
            assets.font.drawText(r, nm, 14, kTextTop - 20, SDL_Color{ 255, 214, 110, 255 });
        }
        }
    } else if (const TrueDots dots{ r, assets.font }; dots && !silent_) {
        if (narrPage_.empty()) drawKeyTags(r, assets.font, drawWords(r, assets.font, Words{}, western) - 19, autoKey_, skipKey_, auto_, pl, TrueDots::W - 1);
    }
    // jRPG end marker: the window waits for a key (manual mode)
    if (waitKey_ && !small) drawNextIcon(r, 612, kTextTop + 42, western);
    if (!silent_ && !small) drawKeyTags(r, assets.font, kTextTop - 22, autoKey_, skipKey_, auto_, pl);
    // palette fade; with a moving picture its shape shows before the dark
    const SDL_Rect all{ 0, 0, 640, 400 };
    fadePalette(r, &all, western, 1.0f - std::clamp(fadeLevel_ * (moving ? 1.8f : 1.0f), 0.0f, 1.0f));
    // scene 6 text page (native 0x3CA -> 0x459F): text VRAM over the dimmed picture, one blank row between lines
    if (!narrPage_.empty() && narrState_ >= 2) {
        float a = narrState_ == 2 ? std::min(1.0f, narrT_ / 16.0f) : std::max(0.0f, 1.0f - narrT_ / 12.0f);
        if (a > 0.0f) {
            const uint8_t al = (uint8_t)std::lround(a * 255.0f);
            const int n = (int)narrPage_.size();
            auto lineOf = [&](int i) -> const std::string& { const NarrLine& L = narrLines_[(size_t)i]; return pl ? (western ? L.plWest : L.pl) : (western ? L.enWest : L.en); };
            if (const TrueDots dots{ r, assets.font }) {           // whole letters: a long sentence takes two lines
                constexpr int WIDE = TrueDots::W - 16;
                std::vector<std::string> rows;
                for (int i : narrPage_) for (std::string& s : assets.font.wrap(lineOf(i), WIDE)) rows.push_back(std::move(s));
                const int step = std::clamp((TrueDots::H - 6) / std::max(1, (int)rows.size()), 13, 18);
                int at = std::max(2, (TrueDots::H - (int)rows.size() * step) / 2);
                for (const std::string& s : rows) { assets.font.drawText(r, s, TrueDots::W / 2, at, SDL_Color{ 250, 246, 236, al }, 1, true); at += step; }
                return;
            }
            int y = std::max(8, (400 - n * 32) / 2 + 8);
            for (int i : narrPage_) {
                const std::string& txt = lineOf(i);
                const int x = (640 - assets.font.measureWidth(txt)) / 2;
                assets.font.drawText(r, txt, x + 1, y + 1, SDL_Color{ 20, 16, 40, al });
                assets.font.drawText(r, txt, x, y, SDL_Color{ 250, 246, 236, al });
                y += 32;
            }
        }
    }
}
