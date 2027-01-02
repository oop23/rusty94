#pragma once
#include <SDL.h>
#include "ultra_hirez.h"
#include "image_file.h"
#include "platform.h"
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <utility>
#include <map>
#include <vector>

struct SpriteRect {
    int x = 0, y = 0, w = 0, h = 0, ax = 0;
};

// A strike of lightning by palettes, as SNES and PS1 games did it: every sheet has its own small palette, and three lit
// palettes made from it once (15-bit colours, leaning towards the storm's moonlight ramp; outlines stay black). While a
// strike lasts the sheets are drawn from the lit copies. The layers take different palettes, so they stay apart.
namespace flash {
    inline bool armed = false;            // the map has storms: sheets that get drawn are lit in advance, one a frame
    inline bool pc98Mode = false;         // sheets in the 16 greys of the PC-98 storm, where the picture cannot be read back
    inline int map = 0, sprites = 0;      // palette 0..3 of each layer now
    void prepare(SDL_Renderer* r);        // call with the window as target
    bool sheetOf(SDL_Texture* t, std::vector<uint32_t>& px);   // the picture a sheet was made from, read from its file again (ABGR)
    void stale(SDL_Texture* t);           // its picture was painted over: the lit ones are to be made again
    uint32_t pc98Grey(uint32_t c);        // a colour of the cemetery in the greys of the storm (ABGR)
    void copy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect& dst, int step, double ang = 0.0, SDL_RendererFlip flip = SDL_FLIP_NONE);
    inline void copy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect* dst, int step, SDL_RendererFlip flip = SDL_FLIP_NONE) {
        if (armed) copy(r, t, src, SDL_FRect{ (float)dst->x, (float)dst->y, (float)dst->w, (float)dst->h }, step, 0.0, flip);
    }
}

// The way of GRPEGC 0x117E..0x125E (services 0x0D / 0x0E, 0x14 / 0x15): every entry of the palette goes down to black by its own share a
// step, or up to white by what it lacks, in whole numbers. The picture drawn so far is read back and each of its colours moved
// like that: 4 bits and 16 steps in Eastern, 5 bits and 32 steps in West. `amount` 0 = as it is, 1 = black or white.
void fadePalette(SDL_Renderer* r, const SDL_Rect* area, bool west, float amount, bool white = false);
// The whole picture of West in 32 levels a channel (15 bits), as such a machine shows it. Its art lies on these levels already (hiColor in
// image_file.h) and does not change; what glows, mist, rain and shadows have mixed is brought back to them. Not for Eastern: some of its pictures have more.
void colourDepth(SDL_Renderer* r, const SDL_Rect* area);

// A machine with little memory (platform oneEdition) keeps no picture it does not draw: a sheet knows its file and is read when
// it is wanted for the first time, a full-screen picture goes again when it has not been drawn for a while (Assets::sweep).
namespace lean {
    inline bool on = false;
    inline uint32_t now = 0;                       // pictures drawn so far
    SDL_Texture* fetch(std::string& file, bool silhouette, int* w = nullptr, int* h = nullptr);   // a file that is not there is asked for once
}

struct SpriteBank {
    mutable SDL_Texture* texWest = nullptr;
    mutable SDL_Texture* texOrig = nullptr;
    mutable std::string from[2];                   // files (Eastern, West); only where memory is little
    bool wantsSil = false;
    std::vector<SpriteRect> frames;

    // Solid-colour silhouette of the same sheet (white RGB, original alpha), tinted with the colour mod:
    // GRPEGC 0x05 with a colour in the high nibble of bh draws only the mask in that colour (0x7D5 -> 0x927).
    mutable SDL_Texture* silWest = nullptr;
    mutable SDL_Texture* silOrig = nullptr;

    // The West bosses once more with every colour turned into its opposite: a blow that lands swaps the palette for a moment, as on the NES
    SDL_Texture* negWest = nullptr;
    static inline bool negative = false;
    bool canTurn(bool western) const { return negWest || (western && platform::traits().turnColours); }
    bool byCard(bool western, uint8_t alpha) const { return negative && western && !negWest && alpha == 255 && platform::traits().turnColours; }      // no second sheet: the card turns them

    void destroy() {
        SDL_Texture* const all[] = { texWest, texOrig, silWest, silOrig };
        for (int i = 0; i < 4; ++i) { bool twice = false; for (int k = 0; k < i; ++k) twice |= all[k] == all[i]; if (all[i] && !twice) SDL_DestroyTexture(all[i]); }
        texWest = texOrig = silWest = silOrig = nullptr; frames.clear();
    }

    SDL_Texture* tex(bool western) const {
        if (negative && western && negWest) return negWest;
        SDL_Texture*& t = western ? texWest : texOrig;
        if (!t && !from[western].empty()) t = lean::fetch(from[western], false);
        return t;
    }
    SDL_Texture* sil(bool western) const {
        SDL_Texture*& t = western ? silWest : silOrig;
        if (!t && wantsSil && !from[western].empty()) t = lean::fetch(from[western], true);
        return t;
    }
    void draw(SDL_Renderer* r, bool western, int frame, int dx, int dy, bool flipX = false,
              uint8_t modR = 255, uint8_t modG = 255, uint8_t modB = 255, uint8_t alpha = 255) const;
    void drawSilhouette(SDL_Renderer* r, bool western, int frame, int dx, int dy,
                        uint8_t cr, uint8_t cg, uint8_t cb, bool flipX = false) const;
    void drawSilhouetteEx(SDL_Renderer* r, bool western, int frame, float centerX, float centerY,
                          float scale, double angleDeg, bool flipX, uint8_t cr, uint8_t cg, uint8_t cb) const;
    // SNES Mode 7 / PS1 affine scaling, rotation, and additive-blend sprite rendering!
    void drawRotSmooth(SDL_Renderer* r, bool western, int frame, float centerX, float centerY, double angleDeg, float scaleY = 1.0f) const;
    void drawEx(SDL_Renderer* r, bool western, int frame, float centerX, float centerY,
                float scaleX, float scaleY, double angleDeg, bool flipX = false,
                uint8_t modR = 255, uint8_t modG = 255, uint8_t modB = 255, uint8_t alpha = 255,
                bool additive = false) const;
};

struct DualTexture {
    mutable SDL_Texture* texWest = nullptr;
    mutable SDL_Texture* texOrig = nullptr;
    int w = 0, h = 0;
    mutable std::string from[2];
    mutable uint32_t seen = 0;
    bool dots = false;                             // a sheet of the map, drawn dot for dot; the others are whole pictures
    SDL_Texture* tex(bool western) const {
        SDL_Texture*& t = western ? texWest : texOrig;
        if (lean::on) { seen = lean::now; if (!t && !from[western].empty()) { t = lean::fetch(from[western], false); if (t && !dots && platform::traits().shrinksPictures) SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear); } }
        return t;
    }
};

struct StageMap {
    int width = 0;
    int height = 0;
    std::vector<uint8_t> tiles;  // width * height (tile ID 0..255, each 32x16 px)
    std::vector<uint8_t> flags;  // width * height (PC-98 L2 collision flags)

    uint8_t tileAt(int tx, int ty) const;
    uint8_t flagAt(int tx, int ty) const;
    // Exact JO.EXE 0x3928 2x2 quadrant solid check (four 16x8 quadrants per 32x16 tile: 0x08=TL, 0x04=TR, 0x02=BL, 0x01=BR)
    bool isPixelSolid(float wx, float wy) const;
    bool isSolid(int tx, int ty) const;
    bool isPlatformTrack(int tx, int ty) const; // 0x10 (non-solid lift track)
    bool isLadder(int tx, int ty) const;        // 0x20 (climbable ladder/chain)
    bool isForeground(int tx, int ty) const;    // 0x40 (drawn over player/sprites!)
    bool isHazard(int tx, int ty) const;        // 0x80 (spikes/lava/acid)
};

// A fade in the manner of a palette: the entry itself goes to black in INK steps, 5 bits a channel in West and 4 in Eastern, and the
// dots stay solid. For letters (their alpha is that step, see BitmapFont and CardFont) and for a picture's colour mod (inkLevel).
constexpr int INK = 32;                                             // as many as five bits have; Eastern's 16 come out of them by themselves
int inkStep(float amount);                                          // 0..INK
SDL_Color inkFade(SDL_Color c, int step, bool west);
void inkLevel(SDL_Texture* t, int step, bool west);                 // give it INK again after the drawing

class BitmapFont {
public:
    bool load(SDL_Renderer* r, const std::string& rgbaPath, const std::string& charsPath);
    void destroy();
    void drawText(SDL_Renderer* r, const std::string& utf8, int x, int y,
                  SDL_Color color = {255, 255, 255, 255}, int scale = 1, bool centered = false) const;
    void drawWrapped(SDL_Renderer* r, const std::string& utf8, int x, int y, int maxWidth,
                     SDL_Color color = {255, 255, 255, 255}, int scale = 1, int lineSpacing = 16,
                     int revealChars = -1) const; // revealChars >= 0: typewriter (layout from the FULL text)
    static int utf8Length(const std::string& s);
    bool loadJapanese(SDL_Renderer* r, const std::string& rgbaPath, const std::string& charsPath);   // tools/build_japanese_font.py
    bool loadWest(SDL_Renderer* r, const std::string& rgbaPath);   // tools/build_west_font.py: the old letters and shadow, the fill in three bands of tone
    bool west = false;                                              // West modes: that fill
    mutable bool glass = false;                                     // letters one looks through (the touch buttons over the game): their alpha is alpha
    mutable bool shrunk = false;                                    // a page of 640 x 400 is being drawn at 0.6 on a small screen: the letters stay whole, see TrueDots
    int measureWidth(const std::string& utf8, int scale = 1) const;
    std::vector<std::string> wrap(const std::string& utf8, int maxWidth, int scale = 1) const;
    int wrapLineCount(const std::string& utf8, int maxWidth, int scale = 1) const;   // lines drawWrapped would use

private:
    SDL_Texture* tex_ = nullptr;
    SDL_Texture* westTex_ = nullptr;
    SDL_Texture* jaTex_ = nullptr;
    std::unordered_map<uint32_t, int> jaMap_;
    int jaSheetH_ = 0;
public:
    void drawPlain(SDL_Renderer* r, const std::string& utf8, int x, int y, SDL_Color flat, int scale = 1) const;   // ink alone: paper, the cards of the opening
private:
    bool jaCell(uint32_t cp, int sheet, SDL_Rect& src) const;
    int stepOf(uint32_t cp, int scale) const;   // how far the pen goes after a letter
    SDL_Texture* signTex_ = nullptr;           // buttons as little pictures
    int westSheetH_ = 0;
    int cellW_ = 10;
    int cellH_ = 14;
    int cols_ = 16;
    std::unordered_map<uint32_t, int> glyphMap_;
    static std::vector<uint32_t> decodeUtf8(const std::string& s);
public:
    static std::vector<uint32_t> decodeUtf8Public(const std::string& s) { return decodeUtf8(s); }
};

// On a page of 640 x 400 shown at 0.6 on the small screen (platform twoScreens): while this lives, places are true dots of that screen,
// 400 x 240, and letters lie dot for dot as they do in the game. Elsewhere it does nothing.
struct TrueDots {
    static constexpr int W = 400, H = 240, SIDE = 8;               // the page stands SIDE dots from the edge
    TrueDots(SDL_Renderer* r, const BitmapFont& f) : r_(r), f_(f), on(f.shrunk && !SDL_GetRenderTarget(r)) { if (on) { f_.shrunk = false; platform::upper(r_); } }
    ~TrueDots() { if (on) { f_.shrunk = true; platform::upper(r_, (float)SIDE, 0.0f, 0.6f, 0.6f); } }
    TrueDots(const TrueDots&) = delete;
    explicit operator bool() const { return on; }
private:
    SDL_Renderer* r_; const BitmapFont& f_;
    const bool on;
};

// Proportional 1-bit lettering in the face of the C-lab staff cards (atlas from tools/build_card_font.py).
// Lines are laid out in code at run time; y is the baseline.
class CardFont {
public:
    bool load(SDL_Renderer* r, const std::string& rgbaPath, const std::string& metaPath);
    void destroy();
    enum Align { LEFT, CENTER, RIGHT };
    void drawText(SDL_Renderer* r, const std::string& utf8, int x, int baseline,
                  SDL_Color color = {255, 255, 255, 255}, Align align = LEFT, int track = 0) const;   // track: dots more between small letters
    int measureWidth(const std::string& utf8) const;
    void inkSpan(const std::string& utf8, int& left, int& right) const;   // drawn pixels from the pen start: a line is centred by these
    bool ok() const { return tex_ != nullptr; }
    static inline const BitmapFont* japanese = nullptr;    // draws a line this lettering has no signs for
    const CardFont* brush = nullptr;                     // the letters this one uses for Japanese, if it has its own
    bool has(const std::string& utf8) const;
    void setScaleMode(SDL_ScaleMode m) const { if (tex_) SDL_SetTextureScaleMode(tex_, m); }

private:
    struct Glyph { int x = 0, y = 0, w = 0, h = 0, xoff = 0, yoff = 0, adv = 0; };
    SDL_Texture* tex_ = nullptr;
    std::unordered_map<uint32_t, Glyph> glyphs_;
    std::unordered_map<uint64_t, int> kern_;
    int ascent_ = 0, lineH_ = 0;
};

class Assets {
public:
    bool loadAll(SDL_Renderer* r, const std::string& baseDir);
    void speakJapanese(SDL_Renderer* r, const std::string& baseDir, bool on);
    bool loadStageAssets(SDL_Renderer* r, const std::string& baseDir, int stageNum);
    DualTexture* getCutsceneTex(SDL_Renderer* r, const std::string& baseDir, const std::string& name);
    SDL_Texture* openingTex(SDL_Renderer* r, const std::string& baseDir, int idx, bool western);
    void clearOpeningCache();
    SDL_Texture* loadPicture(SDL_Renderer* r, const std::string& path, bool silhouette = false, int* w = nullptr, int* h = nullptr) { return loadRgbaTexture(r, path, w, h, silhouette); }   // the caller keeps it
    int loadedStageNum() const { return loadedStageNum_; }
    bool uhrEnabled() const { return uhrEnabled_; }
    void setUhrFlag(bool on) { uhrEnabled_ = on; }
    void setUhrEnabled(SDL_Renderer* r, const std::string& baseDir, bool on);
    void setTones(SDL_Renderer* r, const std::string& baseDir, bool on);     // the tiles of West without the dots of the PC-98 (tones.h)
    void prefetchStageImages(const std::string& baseDir, int stageNum);
    struct Ahead { std::string file; bool dots = false; };         // dots: the game itself wants the dots, not a picture on the card
    void readAhead(std::vector<Ahead> list);                       // by a thread of its own, while the player looks at something else
    bool loadDots(const std::string& path, ImageFile& im) { return loadStageImage(path, im); }
    void cancelPrefetch();
    void dropStage();              // the pictures of the map alone; the next loadStageAssets reads them again
    bool makeRoom();               // no memory for a picture: lets go of what is not on the screen now; false: there was nothing
    void nothingShown() { ++lean::now; }                           // what was on the screen is gone: a map is about to be read
    bool mendStage(SDL_Renderer* r, const std::string& baseDir, int map);   // the map is played, but pictures of it are missing: reads them again
    std::function<bool()> stageIdle;                               // the game says whether the map in memory is out of use
    void destroy();
    void sweep(bool western);       // once a picture, before it is drawn: with little memory lets go of what is not in use
    bool ensureEdition(SDL_Renderer* r, const std::string& baseDir, bool western);   // true: something was read

    SpriteBank page0;     // Rusty player sprites
    SDL_Texture* page0Slant = nullptr;  // Ultra-HiRez: the whip thrown at a slant (up, up in the air, down, down in the air, down kneeling), left / right
    int whipSheetH = 1;
    SDL_Texture* whipUhr = nullptr;     // Ultra-HiRez: the whip of each level (tools/uhr_whip.py)
    struct WhipPic { int x, y, w, h, ox, oy; };       // on the sheet, and the place of the glove in it
    std::vector<WhipPic> whipPics;                    // level x flame phase x stroke
    struct WhipHand { int left, right, y; };          // glove from her centre (facing left / right) and from her feet, lines of the 400
    std::vector<WhipHand> whipHands;                  // PAGE0 20..22, 25..30, 78..81, the five slanted cels
    SDL_Texture* page0Idle = nullptr;   // Ultra-HiRez: cels of rest (breath 0..2 x hair 0..1 x eyes shut), left / right
    SDL_Texture* death = nullptr;       // West: her defeat, five cels of 208 x 48, facing left and below them right (tools/uhr_death.py)
    SpriteBank slant;     // the whip thrown at a slant in the 200-line pictures: Rusty 0..9, the lash 10..27 (tools/build_slant_cels.py)
    SpriteBank page1;     // Whip & Owl familiar
    SpriteBank page2;     // Items, HUD icons, explosions
    SpriteBank page3_1L;  // Active stage enemies facing RIGHT (PC-98 PAGE3_*L convention!)
    SpriteBank page3_1R;  // Active stage enemies facing LEFT  (PC-98 PAGE3_*R convention!)
    SpriteBank page3_1M;  // Active stage Bank 5 non-directional enemies/effects (PAGE3_1M..9M!)
    SpriteBank heroine[3];                 // who plays in that game: herself, her weapon, her joy (heroine.h)
    bool loadSheet(SDL_Renderer* r, SpriteBank& b, const std::string& dir, const std::string& name) { return loadBank(r, b, dir, name); }   // the caller keeps it
    bool loadHeroine(SDL_Renderer* r, const std::string& baseDir, const std::string& name);
    std::string heroineNow_;
    SpriteBank actors[6]; // another game's enemies, by the numbers its programs use: 2 items and blasts, 3 facing left, 4 right, 5 the rest (guest.h)
    SpriteBank boss1;     // Active stage Boss (left/primary bank)
    SpriteBank boss1R;    // Active stage Boss right-facing bank (for BOSS2..11 split banks!)
    SpriteBank boss1M;    // Active stage Boss Bank 5 misc/main bank (BOSS2_M..11_M!)
    SpriteBank bg5_2Spr;  // Stage 5-2 shaft elevator & boulders (BG5_2SPR)
    SpriteBank bg5_3Spr;  // Stage 5-3 mine cart & BOSS5 Arachne (BG5_3SPR)
    SpriteBank kime;      // Victory pose sprites (KIME)
    SpriteBank clearBank; // Stage clear maiden/cutscene sprites (CLEAR1..10)

    DualTexture bg1Tiles;          // 100% solid opaque building/interior tiles
    DualTexture bg1TilesSky;       // Sky-cutout tiles used ONLY on BFS-verified open-sky map cells!
    DualTexture title;
    DualTexture vs1;
    DualTexture vs1Portraits[4];   // VS1_01..04.MAG transparent overlays (VISUAL.COM slots 0..3!)
    DualTexture vs2Bg;             // Boss 1 Outro Crypt BG (VS2_00.MAG)
    DualTexture vs2Vamp;           // Boss 1 Outro Vampire Portrait (VS2_01.MAG)
    DualTexture vs2Rusty;          // Boss 1 Outro Rusty Portrait (VS2_02.MAG Orig + AI West!)
    DualTexture openingScenes[53]; // Full 1:1 byte-exact PC-98 OP.COM 2-act MGX scenes (41 frames op_00..op_40!)
    std::unordered_map<std::string, DualTexture> cutsceneCache; // Dynamic VS3..VS6 + ED01..ED11 textures!
    DualTexture objectsSheet;      // 256x32 pixel-art Rusty objects: 4-frame Torch, Key, Padlock, Brazier!
    DualTexture girl1;
    DualTexture mapcas;
    DualTexture worldMap;
    DualTexture clabLogo;
    DualTexture ucLogo;     // UltimaChip R boot logo (tools/build_ultimachip_logo.py)
    DualTexture bezel43;           // 854x480 stylized 4:3 CRT bezel (Gothic Castlevania / NEC PC-9801)

    StageMap bg1Map;
    // Scripted map collapse read 1:1 from STORYn.COM (tools/build_game_assets.py export_map_patches):
    // hand-drawn frames pasted over the map (JO API 0x2A) at 14.1 steps/s, frame = seq[step >> 1].
    struct MapCollapse {
        int frames = 0, w = 0, h = 0, dstCol = 0, dstRow = 0;
        int trigKind = 0;   // 0 = player zone column, 1 = scroll column (left edge of the 640 px view)
        int trigCol = 0;
        std::vector<uint8_t> seq;                 // frame index per step pair
        std::vector<std::pair<int, int>> quake;   // x in 8 px units, y in px
        std::vector<uint8_t> data;                // frames x (tiles[w*h], attrs[w*h], u16 sky[w*h])
        size_t frameBytes() const { return (size_t)4 * w * h; }
        const uint8_t* tiles(int f) const { return data.data() + (size_t)f * frameBytes(); }
        const uint8_t* attrs(int f) const { return tiles(f) + (size_t)w * h; }
        uint16_t sky(int f, size_t i) const {
            const uint8_t* p = tiles(f) + (size_t)2 * w * h + i * 2;
            return (uint16_t)(p[0] | (p[1] << 8));
        }
    };
    MapCollapse bg1Collapse;
    StageMap pristineMap_;                // bg1Map / bg1SkyMask as loaded, before play changes them
    std::vector<uint16_t> pristineSky_;
    // Western sky cut-out per map cell: 0 = opaque tile, k >= 1 = slot k-1 of bg1SkyVar (32x16 west tile with
    // per-pixel alpha, tools/build_game_assets.py pixel_sky_mask). Slot 0 is a fully transparent cell.
    SDL_Texture* bg1SkyVar = nullptr;
    // what lies far away behind the map of another game, each plane at its own pace (game.cfg: back<map>=sky, back<map>_<k>=picture,share,drift,line)
    struct FarPlane { SDL_Texture* art; int w, h; float share, drift; int line; };
    std::vector<FarPlane> farPlanes;
    SDL_Color farSky{ 0, 0, 0, 255 };
    void loadFarPlanes(SDL_Renderer* r, const std::string& baseDir, int stageNum);
    SDL_Texture* giant[4] = {};      // map 20, West: arms, wing, bats and fire of the last boss (tools/build_giant_sprites.py), the moon that burns out (tools/build_moon_eclipse.py)
    // Ultra-HiRez: the whole map converted as one picture and cut into cells (64 per row), so that no seams show
    SDL_Texture* uhrCells = nullptr;
    SDL_Texture* westLight = nullptr;          // the same for 200-line tiles: rows of 3 + 3 pictures 96 x 64 (1:2 pixels, square)
    SDL_Texture* uhrLight = nullptr;           // the walls lit by each candle: rows in file order, 3 phases of 96 x 96
    SDL_Texture* earth[2] = {};                // West map 3: the ground under the turf (tools/west_earth.py), one line and two lines per line of the map
    std::vector<int16_t> earthTop;             // per column of the map: the line where the ground begins, and the same made even
    SDL_Texture* fire = nullptr;       // Ultra-HiRez: 3 fires of 8 steps, cels 48 x 48 (tools/uhr_fire.py)
    SDL_Texture* saveStone = nullptr;   // West checkpoint: stele untouched / reached, below it 8 turns of the crystal in both colours
    SDL_Texture* throwArt = nullptr;             // the port's own cross and holy water in flight, 32 x 16 each
    SDL_Texture* westKeys = nullptr;             // West: coloured keys and locks (tools/west_keys.py)
    SDL_Texture* subItems = nullptr;             // holy water and cross as items (tools/west_keys.py): PC-98, West, 400 lines
    SDL_Texture* westKeysHi = nullptr;           // the same on 400 lines
    SDL_Texture* doorLeaf[3] = {};               // door leaves from the front: PC-98, West, West on 400 lines (tools/west_door.py)
    SDL_Texture* hudIcons = nullptr;             // West status bar: keys, whips, items, 32 lines high
    std::vector<uint16_t> uhrCellOf;           // per map cell; used while the cell still has the tile it was loaded with
    // Cells whose tile the STORY script draws anew: drawn with the whole map around them for every phase, so that a wheel of
    // nine tiles has no seams. uhrTurnPhase = phase of each tick of the period, uhrTurnSlot = place among them, per map cell.
    std::vector<uint32_t> uhrTurnPhase;
    std::vector<int> uhrTurnSlot;
    std::vector<uint16_t> uhrTurnOf;
    int uhrTurnCells = 0;
    int uhrCellAt(size_t ci, uint8_t tid, uint16_t sky, int tick) const {
        if (tileAnimOf[tid] >= 0) {
            if (!uhr::on || !uhrCells || ci >= uhrTurnSlot.size() || uhrTurnSlot[ci] < 0 || (glassOn && glassTile[tid]) || pristineMap_.tiles[ci] != tid || pristineSky_[ci] != sky) return -1;
            return uhrTurnOf[(size_t)uhrTurnPhase[(size_t)tick % uhrTurnPhase.size()] * uhrTurnCells + uhrTurnSlot[ci]];
        }
        return uhr::on && uhrCells && ci < uhrCellOf.size() && !(glassOn && glassTile[tid]) && pristineMap_.tiles[ci] == tid && pristineSky_[ci] == sky ? uhrCellOf[ci] : -1;
    }
    // West: the map's own backdrop, a stack of layers (tools/build_west_backdrops.py), painted once for each pixel grid:
    // BD<map>.bin has 384 lines of square pixels, BD<map>t.bin 192 lines for the 1:2 mode; empty = none drawn yet
    std::vector<SDL_Texture*> westBackdrop, westBackdropTall;
    // The first planes (sky, moons, clouds) also as palette numbers: lightning moves their colours up the plane's own
    // ramp instead of adding light, as the palette flashes of the time did.
    struct BackdropInk {
        static constexpr int PLANES = 7, STEPS = 3;
        int w = 0, h = 0;
        std::vector<uint8_t> px[PLANES];
        std::vector<uint32_t> ramp[PLANES][STEPS + 1];         // palette number -> colour, 0..3 steps lighter
        SDL_Texture* lit[PLANES][STEPS + 1] = {};
        uint32_t sky = 0;                                      // the commonest colour of the sky's first line: goes on above it
        void clear();
        bool dropLit();                                        // memory is wanted for something the game cannot do without
        bool noLit = false;                                    // there was none for the lighter planes of this map: a strike goes without
        SDL_Texture* plane(SDL_Renderer* r, int layer, int step);   // the whole plane, made at the first call
    };
    BackdropInk westInk, westInkTall;
    // Map 20: a second palette for every plane (tools/build_west_backdrops.py, MOONLIT). The runs of the file stay in memory, a plane
    // is painted anew for every step from the night (0) to the picture as it is (STEPS).
    struct BackdropNight {
        static constexpr int STEPS = 16;
        int w = 0, h = 0, skyAt = -1;
        std::vector<uint32_t> day;
        std::vector<std::vector<uint32_t>> night;
        std::vector<std::vector<uint8_t>> runs;
        std::vector<int> step;
        void clear() { day.clear(); night.clear(); runs.clear(); step.clear(); skyAt = -1; }
    };
    BackdropNight westNight, westNightTall;
    bool tintBackdrop(SDL_Renderer* r, bool tall, int layer, int step);   // true: the plane was painted
    void loadWestBackdrop(SDL_Renderer* r, const std::string& path, std::vector<SDL_Texture*>& out, BackdropInk& ink, int map = 0);
    // F7 extra: stained glass with semi-transparent panes (tools/make_glass_tiles.py); glassTile[t] marks its tiles.
    SDL_Texture* bg1Glass = nullptr;
    SDL_Texture* uhrCellsNeg = nullptr;         // map 20: the cells of the giant in turned colours
    SDL_Texture* negativeOf(SDL_Renderer* r, const std::string& path);
    SDL_Texture* marquisFall = nullptr, *hallRuin = nullptr;   // West, maps 19 and 20 (tools/build_marquis_fall.py, build_hall_ruin.py)
    SDL_Texture* bones = nullptr;               // West, map 14: the Great Skeleton cut along its joints (tools/build_skeleton_bones.py)
    bool glassTile[256] = {};
    bool glassOn = false;                       // F7 effects: the panes come from bg1Glass, also on 400 lines
    std::vector<uint16_t> skyByTile;             // sky slot of every tile (inner maps with a backdrop), else empty
    // the cut-out of a cell: its own while the map's tile still lies there (tools/room_cuts.py), else the tile's
    uint16_t skyOf(size_t cell, uint8_t tid) const {
        const uint16_t own = cell < bg1SkyMask.size() ? bg1SkyMask[cell] : 0;
        return skyByTile.empty() || (cell < pristineMap_.tiles.size() && pristineMap_.tiles[cell] == tid) ? own : skyByTile[tid];
    }
    std::vector<uint16_t> bg1SkyMask; // 400x24 BFS map sky exposure mask (0 = 100% opaque building, 1 = open sky!)
    // Animated map tiles (tools/extract_tile_anims.py, STORYn per-tick UploadTileGfx / UploadTileFromBank):
    // tile id -> source (0 = tileAnim atlas, 1 = stage PAGE3 M bank, 2 = BG5_3SPR) and the frame for each tick.
    struct TileAnim { int src = 0; std::vector<int> seq; };
    std::vector<TileAnim> tileAnims;
    int16_t tileAnimOf[256];
    DualTexture tileAnim;
    // Western animated cells composed at load (buildAnimCells): tile << 16 | sky slot -> first 32x16 cell in
    // animCells (16 per row) and the animation frame each following cell shows.
    SDL_Texture* animCells = nullptr;
    struct AnimCell { int first = 0; std::vector<int> frames; };
    std::map<uint32_t, AnimCell> animCellOf;
    BitmapFont font;
    CardFont bookJa;        // the journal in Japanese (the same tool)
    CardFont cardsJa;       // the same cards in Japanese (tools/build_japanese_font.py)
    CardFont gothicFont;    // the story cards of the opening (tools/build_gothic_font.py)
    CardFont cardFont;      // staff-card style lettering (port credits)
    SDL_Texture* clabMark = nullptr;     // the C-Lab letters as a white mask, for the last card of the staff roll
    CardFont creditsFont, creditsBold;   // letters of the staff roll (tools/build_credits_font.py)

private:
    void loadWestStage(SDL_Renderer* r, const std::string& baseDir, int stageNum);   // what only West has of a map
    void dropWestStage();
    std::vector<SpriteBank*> banks();
    int edition_ = -1;                             // the one the sheets are kept for (oneEdition)
    void buildAnimCells(SDL_Renderer* r, const std::string& baseDir, int stageNum, const std::string& bankM);
    void attachTwin(SDL_Renderer* r, SDL_Texture* tex, const std::string& westPath, bool silhouette = false);
    void attachBankTwins(SDL_Renderer* r, SpriteBank& b, const std::string& baseDir, const std::string& name);
    void detachBankTwins(SpriteBank& b);
    void loadGlobalUhr(SDL_Renderer* r, const std::string& baseDir);
    void unloadGlobalUhr();
    void loadStageUhr(SDL_Renderer* r, const std::string& baseDir, int stageNum);
    void unloadStageUhr();
    bool loadStageImage(const std::string& path, ImageFile& im);
    std::vector<DualTexture*> wholePictures();
    bool uhrEnabled_ = true;
    int loadedStageNum_ = 0;
    uint32_t stageAt_ = 0, mendAt_ = 0;             // when it was read (lean::now); not before then the next try
    bool westGaps_ = false;                         // a picture of loadWestStage found no memory
    std::string loadedCast_;
    std::string loadedEnemyBase_;
    std::string loadedBossL_, loadedBossR_, loadedBossM_;
    std::string loadedClear_, loadedGirl_;
    int loadedBackdropId_ = -1;
    // Step 3: background PNG pre-decoder running on Core 2 during World Map (SDL textures created strictly on main thread)
    SDL_Thread* prefetchThread_ = nullptr;
    SDL_mutex* prefetchMtx_ = nullptr;
    std::atomic<bool> prefetchCancel_{false};
    int prefetchStage_ = 0;
    std::string prefetchDir_;
    bool prefetchUhr_ = true;
    std::vector<Ahead> prefetchList_;
    std::unordered_map<std::string, std::vector<char>> prefetchedRaw_;      // backdrops, as they lie on the disk
    std::unordered_map<std::string, ImageFile> prefetched_;
    static int SDLCALL prefetchWorker(void* user);
    struct OpeningSlot { int idx = -1; DualTexture dt{}; uint64_t use = 0; };
    std::vector<OpeningSlot> openingLru_;
    uint64_t openingUseTick_ = 0;
    SDL_Texture* loadRgbaTexture(SDL_Renderer* r, const std::string& path, int* outW = nullptr, int* outH = nullptr,
                                 bool silhouette = false);
    void loadRgbaTexturePair(SDL_Renderer* r, const std::string& path, SDL_Texture*& outTex, SDL_Texture*& outSil);
    bool loadDual(SDL_Renderer* r, DualTexture& dst, const std::string& baseDir, const std::string& file);
    bool loadBank(SDL_Renderer* r, SpriteBank& dst, const std::string& baseDir, const std::string& name);
    bool loadMap(StageMap& map, const std::string& path);
};
