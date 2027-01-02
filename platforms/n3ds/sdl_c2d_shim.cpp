#ifdef __3DS__
#include "sdl_c2d_shim.h"
#include <algorithm>
#include <cmath>
#include <cstring>

N3Perf g_perf;
namespace {
constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

int nextPow2(int v) {
    int p = 8;
    while (p < v && p < 1024) p <<= 1;
    return p;
}

inline uint32_t morton8x8(int x, int y) {
    return ((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3));
}

// Precomputed 8x8 Morton inverse LUT: index m (0..63) -> local (x, y) inside 8x8 tile for sequential cache writes!
static constexpr uint8_t kMortonX[64] = {
    0,1,0,1,2,3,2,3, 0,1,0,1,2,3,2,3, 4,5,4,5,6,7,6,7, 4,5,4,5,6,7,6,7,
    0,1,0,1,2,3,2,3, 0,1,0,1,2,3,2,3, 4,5,4,5,6,7,6,7, 4,5,4,5,6,7,6,7
};
static constexpr uint8_t kMortonY[64] = {
    0,0,1,1,0,0,1,1, 2,2,3,3,2,2,3,3, 0,0,1,1,0,0,1,1, 2,2,3,3,2,2,3,3,
    4,4,5,5,4,4,5,5, 6,6,7,7,6,6,7,7, 4,4,5,5,4,4,5,5, 6,6,7,7,6,6,7,7
};

inline uint32_t tiledOffset(int x, int y, int pow2W, int pow2H) {
    (void)pow2H;
    int tileX = x >> 3;
    int tileY = y >> 3;
    return (((tileY * (pow2W >> 3)) + tileX) << 6) | morton8x8(x & 7, y & 7);
}

// The world lies on the glass half as wide as it is counted (400 dots for 640), so a picture turned in its own numbers would come
// out slanted. Turned pictures are drawn on the square dots of the glass; the view stays changed until something else is drawn.
bool squareView = false;
bool cardClip = false; SDL_Rect cardRect{};                // the cut the card really has: while pieces are collected a new one is only noted
C3D_Mtx worldView;
void plainView() { if (squareView) { C2D_ViewRestore(&worldView); squareView = false; } }
float viewRatio(SDL_Renderer* r) {                           // how much taller than wide a dot of the world is on the glass
    const float k = r->activeTarget || r->activeScreen ? 1.0f : (float)r->topW / 400.0f;
    return r->viewScaleX > 0.0f ? r->viewScaleY / (r->viewScaleX / k) : 1.0f;
}
void turnedView(float ratio) { if (!squareView) { C2D_ViewSave(&worldView); C2D_ViewScale(1.0f, 1.0f / ratio); squareView = true; } }

constexpr SDL_BlendMode kTakeAway = (SDL_BlendMode)0x7D;        // what is there less the picture
int turning = 0;                                                // opposite colours: 1 the pieces wait, 2 their shapes in white, 3 their colours taken away from it
void ensureBlendMode(SDL_Renderer* r, SDL_BlendMode mode) {
    if (!r || r->activeBlend == mode) return;
    r->activeBlend = mode;
    ++g_perf.flush;
    C2D_Flush();
    if (mode == SDL_BLENDMODE_ADD) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_SRC_ALPHA, GPU_ONE);
    } else if (mode == SDL_BLENDMODE_NONE) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    } else if (mode == SDL_BLENDMODE_MOD) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ZERO, GPU_SRC_COLOR, GPU_ZERO, GPU_ONE);
    } else if (mode == SDL_BLENDMODE_MUL) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_DST_COLOR, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
    } else if (mode == SDL_BLENDMODE_INVERT) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE_MINUS_DST_COLOR, GPU_ZERO, GPU_ZERO, GPU_ONE);
    } else if (mode == kTakeAway) {
        C3D_AlphaBlend(GPU_BLEND_REVERSE_SUBTRACT, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    } else if (mode == SDL_BLENDMODE_PREMUL) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA);
    } else {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    }
}
} // namespace

int SDL_Init(Uint32) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2);
    C2D_Init(8192);
    C2D_Prepare();
    C2D_SetTintMode(C2D_TintMult);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);   // all lies in one plane: no depth to read and write for every dot
    return 0;
}

void SDL_Quit() {
    C2D_Fini();
    C3D_Fini();
    gfxExit();
}

const char* SDL_GetError() { return "3DS citro2d"; }
void SDL_SetHint(const char*, const char*) {}

struct SDL_Window { int dummy; };
SDL_Window* SDL_CreateWindow(const char*, int, int, int, int, Uint32) { return new SDL_Window{0}; }
void SDL_DestroyWindow(SDL_Window* w) { delete w; }
void SDL_SetWindowSize(SDL_Window*, int, int) {}

SDL_Renderer* SDL_CreateRenderer(SDL_Window*, int, Uint32) {
    auto* r = new SDL_Renderer();
    // The wide mode of the upper screen: 800 x 240, each dot half as wide as it is high, which is just what a dot of the PC-98's
    // 640 x 200 picture is. The game then draws dot for dot. Views are still given in units of the 400-wide screen.
    u8 model = 0;
    cfguInit();
    if (R_FAILED(CFGU_GetSystemModel(&model))) model = 4;
    cfguExit();
    if (model != 3) { gfxSetWide(true); r->topW = 800; }     // (3 = the old 2DS, whose panel cannot)
    r->topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    r->botTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    return r;
}

void SDL_DestroyRenderer(SDL_Renderer* r) {
    if (!r) return;
    if (r->inFrame) {
        C3D_FrameEnd(0);
        r->inFrame = false;
    }
    delete r;
}

void SDL_RenderSetLogicalSize(SDL_Renderer*, int, int) {}

void N3DS_BeginFrame(SDL_Renderer* r) {
    if (!r || r->inFrame) return;
    { u64 w0 = svcGetSystemTick(); C3D_FrameBegin(C3D_FRAME_SYNCDRAW); g_perf.waitTicks += svcGetSystemTick() - w0; }
    r->inFrame = true;
}

void N3DS_SelectTopScreen(SDL_Renderer* r, float offX, float offY, float scaleX, float scaleY) {
    if (!r) return;
    if (!r->inFrame) N3DS_BeginFrame(r);
    r->activeScreen = 0;
    const float k = (float)r->topW / 400.0f;              // citro2d counts 400 across in both modes, the sums here in true dots
    r->viewOffX = offX * k; r->viewOffY = offY;
    r->activeTarget = nullptr;
    r->viewScaleX = scaleX * k; r->viewScaleY = scaleY;
    r->clipEnabled = false;
    r->activeBlend = SDL_BLENDMODE_BLEND;
    C2D_SceneBegin(r->topTarget);
    C2D_ViewReset(); squareView = false; cardClip = false;
    if (offX != 0.0f || offY != 0.0f) C2D_ViewTranslate(offX, offY);
    if (scaleX != 1.0f || scaleY != 1.0f) C2D_ViewScale(scaleX, scaleY);
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

void N3DS_SelectBottomScreen(SDL_Renderer* r) {
    if (!r) return;
    if (!r->inFrame) N3DS_BeginFrame(r);
    r->activeScreen = 1;
    r->activeTarget = nullptr;
    r->viewOffX = 0.0f; r->viewOffY = 0.0f;
    r->viewScaleX = 1.0f; r->viewScaleY = 1.0f;
    r->clipEnabled = false;
    r->activeBlend = SDL_BLENDMODE_BLEND;
    C2D_SceneBegin(r->botTarget);
    C2D_ViewReset(); squareView = false; cardClip = false;
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

void N3DS_SelectTarget(SDL_Renderer* r, SDL_Texture* t, float offX, float offY, float scaleX, float scaleY) {
    if (!r || !t || !t->rt) return;
    if (!r->inFrame) N3DS_BeginFrame(r);
    r->activeTarget = t;
    r->viewOffX = offX; r->viewOffY = offY;
    r->viewScaleX = scaleX; r->viewScaleY = scaleY;
    r->clipEnabled = false;
    r->activeBlend = SDL_BLENDMODE_BLEND;
    C2D_SceneBegin(t->rt);
    C2D_ViewReset(); squareView = false; cardClip = false;
    if (offX != 0.0f || offY != 0.0f) C2D_ViewTranslate(offX, offY);
    if (scaleX != 1.0f || scaleY != 1.0f) C2D_ViewScale(scaleX, scaleY);
    C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

void SDL_RenderPresent(SDL_Renderer* r) {
    if (!r || !r->inFrame) return;
    C2D_Flush();
    C3D_FrameEnd(0);
    r->inFrame = false;
    r->activeTarget = nullptr;
}

// ---- Layers. The backdrops are six or seven planes as large as the screen, mostly holes or hidden behind walls. The graphics
// chip pays for every pixel of them all the same (ten screens a frame), so the planes are cut to their visible squares.
namespace {
struct Item { SDL_Texture* t; SDL_Rect src; SDL_FRect dst; SDL_RendererFlip flip; double angle; SDL_FPoint centre; bool hasCentre, fill; SDL_BlendMode blend; Uint8 r, g, b, a; bool clip = false; SDL_Rect clipR{}; };
std::vector<Item> items;
bool collecting = false;
int drawNow(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect* dst, double angleDeg, const SDL_FPoint* center, SDL_RendererFlip flip);

std::vector<Item> turned;

void findHoles(SDL_Texture* t) {
    t->any.clear(); t->full.clear();
    if (t->isTarget || t->pow2W < 256 || t->pow2H < 64) return;
    constexpr int HW = SDL_Texture::HOLE_WORDS;
    const int across = (t->fold ? t->w + 7 : t->pow2W) >> 3, down = (t->fold ? t->fold : t->pow2H) >> 3, dv = t->scaleDivX;
    t->any.assign((size_t)down * HW, 0u); t->full.assign((size_t)down * HW, 0u);
    const bool wide = t->c3dTex.fmt == GPU_RGBA8;
    const uint32_t mask = wide ? 0xFFu : t->c3dTex.fmt == GPU_RGBA4 ? 0xFu : 1u;
    const uint32_t* p32 = static_cast<const uint32_t*>(t->c3dTex.data);
    const uint16_t* p16 = static_cast<const uint16_t*>(t->c3dTex.data);
    for (int y = 0; y < down; ++y) for (int x = 0; x < across; ++x) {
        const int i = t->fold ? (y + (x >> 7) * (t->fold >> 3)) * 128 + (x & 127) : y * across + x;
        uint32_t any = 0, all = mask;
        for (int k = 0; k < 64; ++k) { const uint32_t v = (wide ? p32[i * 64 + k] : p16[i * 64 + k]) & mask; any |= v; all &= v; }
        for (int b = x * dv; b < (x + 1) * dv; ++b) {           // a sheet stored at half its width: two squares of the picture
            if (any) t->any[(size_t)y * HW + (b >> 5)] |= 1u << (b & 31);
            if (all == mask) t->full[(size_t)y * HW + (b >> 5)] |= 1u << (b & 31);
        }
    }
}

constexpr int RW = 4, CELLS = RW * 32;
struct Row { uint32_t w[RW] = {}; };                      // 128 squares of the screen
inline void bitsFrom(const uint32_t* row, int first, uint32_t* out) {   // RW words from bit `first` on, nothing outside
    for (int k = 0; k < RW; ++k, first += 32) {
        const int q = first >> 5, s = first & 31;
        const uint32_t lo = q >= 0 && q < SDL_Texture::HOLE_WORDS ? row[q] : 0u, hi = q + 1 >= 0 && q + 1 < SDL_Texture::HOLE_WORDS ? row[q + 1] : 0u;
        out[k] = s ? lo >> s | hi << (32 - s) : lo;
    }
}
inline Row span(int from, int to) {                       // bits from .. to-1
    Row r;
    for (int k = 0; k < RW; ++k) {
        const int a = std::clamp(from - k * 32, 0, 32), b = std::clamp(to - k * 32, 0, 32);
        if (b > a) r.w[k] = (b - a == 32 ? ~0u : ((1u << (b - a)) - 1u) << a);
    }
    return r;
}

bool sameCut(bool on, const SDL_Rect& q) { return on == cardClip && (!on || std::memcmp(&q, &cardRect, sizeof q) == 0); }
void setCut(SDL_Renderer* r, bool on, SDL_Rect q) {
    if (sameCut(on, q)) { r->clipEnabled = on; if (on) r->clipRect = q; return; }
    const bool was = collecting; collecting = false;
    SDL_RenderSetClipRect(r, on ? &q : nullptr);
    collecting = was;
}
void drawItems(SDL_Renderer* r) {
    if (items.empty()) { setCut(r, r->clipEnabled, r->clipRect); return; }
    static std::vector<Item> list;
    list.clear();
    list.swap(items);
    const bool was = collecting;
    collecting = false;
    constexpr int CH = 54, HW = SDL_Texture::HOLE_WORDS;  // squares of 8x8 units (1000x400 at most), on the grid of the map's tiles
    static Row hidden[CH];
    for (Row& h : hidden) h = Row{};
    const int VW = (int)std::ceil((r->activeTarget ? 400.0f : r->activeScreen ? 320.0f : (float)r->topW) / r->viewScaleX), VH = (int)std::ceil(240.0f / r->viewScaleY);
    const bool plain = VW <= (CELLS - 2) * 8 && VH <= 408;            // (an offset only moves the picture in: what lies past it is cut by the chip)
    int gx = 0, gy = 0;                                   // the grid's shift, -8..0
    auto small = [](const Item& i) { return i.dst.w == 32.0f && i.dst.h == 16.0f; };
    if (plain) for (const Item& i : list) if (!i.fill && small(i)) { gx = ((int)i.dst.x & 7) - 8; gy = ((int)i.dst.y & 7) - 8; break; }
    struct Cut { SDL_Rect src; SDL_FRect dst; };
    static std::vector<Cut> cuts;
    static std::vector<std::pair<int, int>> part;         // per item: first cut and how many, -1 = whole
    cuts.clear(); part.assign(list.size(), { 0, -1 });
    const bool endClip = r->clipEnabled;
    const SDL_Rect endRect = r->clipRect;
    if (plain) for (size_t n = list.size(); n-- > 0;) {   // from the front to the back
        const Item& i = list[n];
        int clipX0 = 0, clipY0 = 0, clipX1 = VW, clipY1 = VH;
        if (i.clip) { clipX0 = std::max(0, i.clipR.x); clipY0 = std::max(0, i.clipR.y); clipX1 = std::min(VW, i.clipR.x + i.clipR.w); clipY1 = std::min(VH, i.clipR.y + i.clipR.h); }
        if (i.fill || !i.t || i.t->any.empty() || i.blend != SDL_BLENDMODE_BLEND || i.angle != 0.0 || i.flip != SDL_FLIP_NONE) continue;
        const int dx = (int)i.dst.x, dy = (int)i.dst.y;
        if (dx != i.dst.x || dy != i.dst.y) continue;
        const SDL_Rect& s = i.src;
        if (s.x < 0 || s.y < 0 || s.x + s.w > i.t->w || s.y + s.h > i.t->h) continue;
        if (small(i)) {
            if (i.a != 255 || i.clip || ((dx - gx) & 7) || ((dy - gy) & 7)) continue;
            bool full = true;
            const int b0 = s.x >> 3, b1 = (s.x + s.w - 1) >> 3;
            for (int y = s.y >> 3; full && y <= (s.y + s.h - 1) >> 3; ++y)
                for (int b = b0; full && b <= b1; ++b) full = i.t->full[(size_t)y * HW + (b >> 5)] >> (b & 31) & 1u;
            if (!full) continue;
            const int cx = (dx - gx) >> 3, cy = (dy - gy) >> 3;
            const Row m = span(cx, cx + 4);
            for (int y = std::max(0, cy); y < std::min(CH, cy + 2); ++y) for (int k = 0; k < RW; ++k) hidden[y].w[k] |= m.w[k];
            continue;
        }
        if (i.dst.w != (float)s.w || i.dst.h != (float)s.h || s.w * s.h < 8192) {   // a small or scaled piece: whole or not at all
            const int x0 = std::max(dx, clipX0), x1 = std::min((int)std::ceil(i.dst.x + i.dst.w), clipX1), y0 = std::max(dy, clipY0), y1 = std::min((int)std::ceil(i.dst.y + i.dst.h), clipY1);
            bool show = false;
            if (x0 < x1 && y0 < y1) {
                const Row m = span((x0 - gx) >> 3, ((x1 - 1 - gx) >> 3) + 1);
                for (int cy = (y0 - gy) >> 3; !show && cy <= (y1 - 1 - gy) >> 3; ++cy) for (int k = 0; k < RW; ++k) show |= (m.w[k] & ~hidden[cy].w[k]) != 0;
                if (show) {
                    show = false;
                    for (int y = s.y >> 3; !show && y <= (s.y + s.h - 1) >> 3; ++y) for (int b = s.x >> 3; !show && b <= (s.x + s.w - 1) >> 3; ++b) show = i.t->any[(size_t)y * HW + (b >> 5)] >> (b & 31) & 1u;
                }
            }
            if (!show) part[n].second = 0;
            continue;
        }
        const int sx = dx - s.x, sy = dy - s.y;           // where the sheet's corner would lie
        const int left = std::max(dx, clipX0), right = std::min(dx + s.w, clipX1), top = std::max(dy, clipY0), bottom = std::min(dy + s.h, clipY1);
        part[n] = { (int)cuts.size(), 0 };
        if (left >= right || top >= bottom) continue;
        const int cx0 = (left - gx) >> 3, cx1 = ((right - 1 - gx) >> 3) + 1, cy0 = (top - gy) >> 3, cy1 = ((bottom - 1 - gy) >> 3) + 1;
        const Row touch = span(cx0, cx1), inside = span((left - gx + 7) >> 3, right >= VW ? CELLS : (right - gx) >> 3);
        const int bx = (gx - sx) >> 3, off = (gx - sx) & 7;
        const int down = (int)i.t->any.size() / HW;
        static Row seen[CH + 1];
        for (int cy = cy0; cy < cy1; ++cy) {
            const int py = gy + cy * 8 - sy, v0 = py >> 3, v1 = (py + 7) >> 3;
            uint32_t any[RW] = {}, full[RW] = { ~0u, ~0u, ~0u, ~0u }, w[RW];
            for (int v = v0; v <= v1; ++v) {
                const bool in = v >= 0 && v < down;
                for (int o = 0; o <= (off ? 1 : 0); ++o) {
                    if (in) { bitsFrom(&i.t->any[(size_t)v * HW], bx + o, w); for (int k = 0; k < RW; ++k) any[k] |= w[k]; bitsFrom(&i.t->full[(size_t)v * HW], bx + o, w); }
                    else for (uint32_t& q : w) q = 0u;
                    for (int k = 0; k < RW; ++k) full[k] &= w[k];
                }
            }
            const bool whole = i.a == 255 && gy + cy * 8 >= top && (gy + cy * 8 + 8 <= bottom || bottom >= VH);
            for (int k = 0; k < RW; ++k) {
                seen[cy].w[k] = any[k] & touch.w[k] & ~hidden[cy].w[k];
                if (whole) hidden[cy].w[k] |= full[k] & inside.w[k];
            }
        }
        // two rows of squares at a time; short gaps are drawn along, and a run inside the one above only makes that one taller
        constexpr int GAP = 4;
        size_t above = cuts.size(), aboveEnd = above;
        for (int cy = cy0; cy < cy1; cy += 2) {
            Row v = seen[cy];
            const int yb = std::min(cy + 2, cy1);
            if (yb == cy + 2) for (int k = 0; k < RW; ++k) v.w[k] |= seen[cy + 1].w[k];
            const int py0 = std::max(top, gy + cy * 8), py1 = std::min(bottom, gy + yb * 8);
            const size_t rowBegin = cuts.size();
            bool grown = false;
            auto next = [&](int from, bool set) {         // the next square that is (not) to be seen
                for (int k = from >> 5; k < RW; ++k) {
                    uint32_t b = set ? v.w[k] : ~v.w[k];
                    if (k == from >> 5) b &= ~0u << (from & 31);
                    if (b) return k * 32 + __builtin_ctz(b);
                }
                return CELLS;
            };
            for (int x = next(0, true); x < CELLS;) {
                int e = next(x, false), more = e < CELLS ? next(e, true) : CELLS;
                while (more < CELLS && more - e <= GAP) { e = next(more, false); more = e < CELLS ? next(e, true) : CELLS; }
                const int px0 = std::max(left, gx + x * 8), px1 = std::min(right, gx + e * 8);
                x = more;
                bool joined = false;
                for (size_t c = above; c < aboveEnd; ++c) {
                    Cut& u = cuts[c];
                    const int ux = (int)u.dst.x;
                    if ((int)u.dst.y + u.src.h == py0 && ux <= px0 && ux + u.src.w >= px1 && u.src.w - (px1 - px0) <= 48) {
                        u.src.h += py1 - py0; u.dst.h = (float)u.src.h; joined = grown = true; break;
                    }
                }
                if (!joined) cuts.push_back({ { px0 - sx, py0 - sy, px1 - px0, py1 - py0 }, { (float)px0, (float)py0, (float)(px1 - px0), (float)(py1 - py0) } });
            }
            if (!grown) above = rowBegin;
            aboveEnd = cuts.size();
        }
        part[n].second = (int)cuts.size() - part[n].first;
    }
    const SDL_BlendMode oldFill = r->drawBlend;
    const Uint8 fr = r->drawR, fg = r->drawG, fb = r->drawB, fa = r->drawA;
    for (size_t n = 0; n < list.size(); ++n) {
        const Item& i = list[n];
        if (part[n].second == 0) continue;
        setCut(r, i.clip, i.clipR);
        if (i.fill) {
            r->drawBlend = i.blend; r->drawR = i.r; r->drawG = i.g; r->drawB = i.b; r->drawA = i.a;
            SDL_RenderFillRectF(r, &i.dst);
            continue;
        }
        SDL_Texture* t = i.t;
        const Uint8 mr = t->modR, mg = t->modG, mb = t->modB, ma = t->modA; const SDL_BlendMode bl = t->blend;
        t->modR = i.r; t->modG = i.g; t->modB = i.b; t->modA = i.a; t->blend = i.blend;
        if (part[n].second < 0) drawNow(r, t, &i.src, &i.dst, i.angle, i.hasCentre ? &i.centre : nullptr, i.flip);
        else for (int c = 0; c < part[n].second; ++c) { const Cut& u = cuts[(size_t)(part[n].first + c)]; drawNow(r, t, &u.src, &u.dst, 0.0, nullptr, SDL_FLIP_NONE); }
        t->modR = mr; t->modG = mg; t->modB = mb; t->modA = ma; t->blend = bl;
    }
    setCut(r, endClip, endRect);
    r->drawBlend = oldFill; r->drawR = fr; r->drawG = fg; r->drawB = fb; r->drawA = fa;
    collecting = was;
}
}
void N3DS_TurnColours(SDL_Renderer* r, bool on) {
    if (!r || on == (turning != 0)) return;
    if (on) { if (collecting) drawItems(r); turned.clear(); turning = 1; return; }
    for (turning = 2; turning <= 3 && !turned.empty(); ++turning) {
        C2D_Flush();
        C2D_SetTintMode(turning == 2 ? C2D_TintSolid : C2D_TintMult);
        for (const Item& i : turned) drawNow(r, i.t, &i.src, &i.dst, i.angle, i.hasCentre ? &i.centre : nullptr, i.flip);
    }
    C2D_Flush();
    C2D_SetTintMode(C2D_TintMult);
    turning = 0;
}
void N3DS_LayersBegin(SDL_Renderer*) { items.clear(); collecting = true; }
void N3DS_LayersEnd(SDL_Renderer* r) { collecting = false; if (r) drawItems(r); }

SDL_Texture* SDL_CreateTexture(SDL_Renderer*, Uint32 format, int access, int w, int h) {
    if (access == SDL_TEXTUREACCESS_TARGET) {
        // Support lightweight <= 400x240 PICA200 VRAM render targets (SNES mosaic fade!); skip legacy 640/712 PC FBOs
        if (w > 400 || h > 240 || w < 8 || h < 8) return nullptr;
        int pw = nextPow2(w);
        int ph = nextPow2(h);
        auto* t = new SDL_Texture();
        t->w = w; t->h = h;
        t->pow2W = pw; t->pow2H = ph;
        t->format = SDL_PIXELFORMAT_RGBA8888;
        t->isTarget = true;
        if (!C3D_TexInitVRAM(&t->c3dTex, (u16)pw, (u16)ph, GPU_RGBA8)) {
            delete t;
            return nullptr;
        }
        C3D_TexSetFilter(&t->c3dTex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&t->c3dTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        t->rt = C3D_RenderTargetCreateFromTex(&t->c3dTex, GPU_TEXFACE_2D, 0, -1);
        if (!t->rt) {
            C3D_TexDelete(&t->c3dTex);
            delete t;
            return nullptr;
        }
        t->hasTex = true;
        return t;
    }
    if (w > 1024 && w <= 2048 && h <= 512 && (h & 7) == 0) {
        auto* f = new SDL_Texture();
        f->w = w; f->h = h; f->fold = h;
        f->pow2W = 1024; f->pow2H = nextPow2(h * 2);
        f->format = format;
        f->given16 = format == SDL_PIXELFORMAT_RGBA5551 || format == SDL_PIXELFORMAT_RGBA4444;
        if (C3D_TexInit(&f->c3dTex, 1024, (u16)f->pow2H, format == SDL_PIXELFORMAT_RGBA4444 ? GPU_RGBA4 : GPU_RGBA5551)) {
            C3D_TexSetFilter(&f->c3dTex, GPU_NEAREST, GPU_NEAREST);
            C3D_TexSetWrap(&f->c3dTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
            std::memset(f->c3dTex.data, 0, f->c3dTex.size);
            f->hasTex = true;
            return f;
        }
        delete f;                                          // no room: half as many dots across
    }
    int divX = (w > 1024) ? 2 : 1;
    int physW = std::max(1, (w + divX - 1) / divX);
    int pw = nextPow2(std::clamp(physW, 8, 1024));
    int ph = nextPow2(std::clamp(h, 8, 1024));
    GPU_TEXCOLOR gfmt = GPU_RGBA5551;
    if (format == SDL_PIXELFORMAT_RGBA4444) gfmt = GPU_RGBA4;
    // a large still picture takes 15 bits a dot: West has no more colours, and the memory is small
    else if (divX == 1 && (access != SDL_TEXTUREACCESS_STATIC || w * h < 65536) && (format == SDL_PIXELFORMAT_ABGR8888 || format == SDL_PIXELFORMAT_RGBA8888 || format == SDL_PIXELFORMAT_ARGB8888))
        gfmt = GPU_RGBA8;

    auto* t = new SDL_Texture();
    t->w = w; t->h = h;
    t->pow2W = pw; t->pow2H = ph;
    t->scaleDivX = divX;
    t->format = format;
    t->given16 = format == SDL_PIXELFORMAT_RGBA5551 || format == SDL_PIXELFORMAT_RGBA4444;
    if (!C3D_TexInit(&t->c3dTex, (u16)pw, (u16)ph, gfmt)) {
        delete t;
        return nullptr;
    }
    C3D_TexSetFilter(&t->c3dTex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&t->c3dTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    t->hasTex = true;
    return t;
}

SDL_Texture* N3DS_CreatePageTarget() {
    auto* t = new SDL_Texture();
    t->w = 640; t->h = 400;
    t->pow2W = 1024; t->pow2H = 427;                      // 256 true rows stand for 427: the coordinates stay those of 640x400
    t->targetScaleY = 256.0f / 427.0f;
    t->format = SDL_PIXELFORMAT_RGBA5551;
    t->isTarget = true;
    if (!C3D_TexInitVRAM(&t->c3dTex, 1024, 256, GPU_RGBA5551)) { delete t; return nullptr; }
    C3D_TexSetFilter(&t->c3dTex, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&t->c3dTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    t->rt = C3D_RenderTargetCreateFromTex(&t->c3dTex, GPU_TEXFACE_2D, 0, -1);
    if (!t->rt) { C3D_TexDelete(&t->c3dTex); delete t; return nullptr; }
    t->hasTex = true;
    return t;
}

SDL_Texture* N3DS_CreateLayer(SDL_Renderer* r, int w, int h, int first, int last) {
    first &= ~7;
    const int rows = (std::max(last, first + 8) - first + 7) & ~7;
    if (w > 1024 && w <= 2048 && h <= 512 && first + rows <= h && nextPow2(rows * 2) < nextPow2(h * 2)) {
        auto* f = new SDL_Texture();
        f->w = w; f->h = h; f->fold = rows; f->cutTop = first;
        f->pow2W = 1024; f->pow2H = nextPow2(rows * 2);
        f->format = SDL_PIXELFORMAT_RGBA5551;
        f->given16 = true;
        if (C3D_TexInit(&f->c3dTex, 1024, (u16)f->pow2H, GPU_RGBA5551)) {
            C3D_TexSetFilter(&f->c3dTex, GPU_NEAREST, GPU_NEAREST);
            C3D_TexSetWrap(&f->c3dTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
            std::memset(f->c3dTex.data, 0, f->c3dTex.size);
            f->hasTex = true;
            return f;
        }
        delete f;
    }
    return SDL_CreateTexture(r, SDL_PIXELFORMAT_RGBA5551, SDL_TEXTUREACCESS_STATIC, w, h);
}

void SDL_DestroyTexture(SDL_Texture* t) {
    if (!t) return;
    for (Item& i : items) if (i.t == t) { i.t = nullptr; i.fill = true; i.dst.w = 0.0f; }
    if (t->rt) C3D_RenderTargetDelete(t->rt);
    if (t->hasTex) C3D_TexDelete(&t->c3dTex);
    delete t;
}

static int updTex(SDL_Texture* t, const void* pixels, int pitch);
static bool updPart(SDL_Texture* t, const SDL_Rect& q, const void* pixels, int pitch);
static int dotBytes(const SDL_Texture* t) { return t->given16 ? 2 : 4; }
int SDL_UpdateTexture(SDL_Texture* t, const SDL_Rect* rect, const void* pixels, int pitch) {
    if (!t || !t->hasTex || !pixels) return -1;
    const u64 w0 = svcGetSystemTick();
    if (rect && (rect->x || rect->y || rect->w != t->w || rect->h != t->h)) {      // a part: into the copy, and the whole of it to the card
        const int b = dotBytes(t), full = t->w * b;
        if (t->copy.empty() && updPart(t, *rect, pixels, pitch)) {
            t->changing = true; t->any.clear(); t->full.clear();
            g_perf.upTicks += svcGetSystemTick() - w0; ++g_perf.ups;
            return 0;
        }
        if (t->copy.empty()) t->copy.assign((size_t)full * t->h, 0);
        for (int y = 0; y < rect->h; ++y) if (rect->y + y >= 0 && rect->y + y < t->h)
            std::memcpy(&t->copy[(size_t)(rect->y + y) * full + (size_t)rect->x * b], static_cast<const uint8_t*>(pixels) + (size_t)y * pitch, (size_t)std::min(rect->w, t->w - rect->x) * b);
        pixels = t->copy.data(); pitch = full; t->changing = true;
    }
    const int k = updTex(t, pixels, pitch);
    t->filled = k == 0;
    if (k == 0) { if (t->changing) { t->any.clear(); t->full.clear(); } else findHoles(t); }
    g_perf.upTicks += svcGetSystemTick() - w0; ++g_perf.ups;
    return k;
}
int SDL_LockTexture(SDL_Texture* t, const SDL_Rect* rect, void** pixels, int* pitch) {
    if (!t || !t->hasTex || !pixels || !pitch) return -1;
    const int b = dotBytes(t), full = t->w * b;
    if (t->copy.empty()) t->copy.assign((size_t)full * t->h, 0);
    t->changing = true;
    *pitch = full;
    *pixels = &t->copy[rect ? (size_t)rect->y * full + (size_t)rect->x * b : 0];
    return 0;
}
void SDL_UnlockTexture(SDL_Texture* t) { if (t && !t->copy.empty()) SDL_UpdateTexture(t, nullptr, t->copy.data(), t->w * dotBytes(t)); }

bool N3DS_ReadTexture(SDL_Texture* t, std::vector<uint32_t>& px) {
    if (!t || !t->hasTex || t->isTarget || !t->c3dTex.data || t->scaleDivX > 1) return false;
    px.assign((size_t)t->w * t->h, 0u);
    const uint16_t* p16 = static_cast<const uint16_t*>(t->c3dTex.data);
    const uint32_t* p32 = static_cast<const uint32_t*>(t->c3dTex.data);
    const auto wide5 = [](int v) { return (uint32_t)(v << 3 | v >> 2); };
    for (int y = 0; y < t->h; ++y) {
        int ty = y - std::max(0, t->cutTop);
        if (t->fold && (ty < 0 || ty >= t->fold)) continue;
        if (y >= t->pow2H) break;
        for (int x = 0; x < t->w; ++x) {
            const int px0 = t->fold ? x & 1023 : x, py0 = t->fold ? ty + (x >> 10) * t->fold : y;
            const size_t o = tiledOffset(px0, py0, t->pow2W, t->pow2H);
            uint32_t& out = px[(size_t)y * t->w + x];
            if (t->c3dTex.fmt == GPU_RGBA8) { const uint32_t v = p32[o]; out = v >> 24 | (v >> 8 & 0xFF00u) | (v << 8 & 0xFF0000u) | v << 24; }
            else if (t->c3dTex.fmt == GPU_RGBA4) { const uint32_t v = p16[o]; out = (v >> 12) * 17u | ((v >> 8 & 15u) * 17u) << 8 | ((v >> 4 & 15u) * 17u) << 16 | ((v & 15u) * 17u) << 24; }
            else { const uint32_t v = p16[o]; out = wide5(v >> 11) | wide5(v >> 6 & 31) << 8 | wide5(v >> 1 & 31) << 16 | (v & 1u ? 0xFF000000u : 0u); }
        }
    }
    return true;
}
// a part of a picture straight into its place on the card, without a copy of the whole; false: not this kind of picture
static bool updPart(SDL_Texture* t, const SDL_Rect& q, const void* pixels, int pitch) {
    if (t->fold || t->scaleDivX > 1 || t->isTarget || !t->c3dTex.data) return false;
    const int x0 = std::max(0, q.x), y0 = std::max(0, q.y), x1 = std::min({ q.x + q.w, t->w, t->pow2W }), y1 = std::min({ q.y + q.h, t->h, t->pow2H });
    if (!t->filled) { std::memset(t->c3dTex.data, 0, t->c3dTex.size); GSPGPU_FlushDataCache(t->c3dTex.data, t->c3dTex.size); t->filled = true; }
    if (x1 <= x0 || y1 <= y0) return true;
    const bool argb = t->format == SDL_PIXELFORMAT_ARGB8888, wide = t->c3dTex.fmt == GPU_RGBA8;
    uint16_t* d16 = static_cast<uint16_t*>(t->c3dTex.data);
    uint32_t* d32 = static_cast<uint32_t*>(t->c3dTex.data);
    for (int y = y0; y < y1; ++y) {
        const uint8_t* row = static_cast<const uint8_t*>(pixels) + (size_t)(y - q.y) * pitch;
        for (int x = x0; x < x1; ++x) {
            const uint32_t o = tiledOffset(x, y, t->pow2W, t->pow2H);
            if (t->given16) { d16[o] = reinterpret_cast<const uint16_t*>(row)[x - q.x]; continue; }
            const uint32_t c = reinterpret_cast<const uint32_t*>(row)[x - q.x];
            if (wide) d32[o] = argb ? c << 8 | c >> 24 : __builtin_bswap32(c);
            else { const uint32_t r = argb ? c >> 16 : c, b = argb ? c : c >> 16; d16[o] = (uint16_t)((r >> 3 & 31u) << 11 | (c >> 11 & 31u) << 6 | (b >> 3 & 31u) << 1 | c >> 31); }
        }
    }
    const size_t line = (size_t)t->pow2W * 8 * (wide ? 4 : 2);                      // a row of 8x8 squares
    GSPGPU_FlushDataCache(static_cast<uint8_t*>(t->c3dTex.data) + (size_t)(y0 >> 3) * line, (u32)((size_t)(((y1 - 1) >> 3) - (y0 >> 3) + 1) * line));
    return true;
}
static int updTex(SDL_Texture* t, const void* pixels, int pitch) {
    if (!t || !t->hasTex || !pixels) return -1;
    const uint8_t* srcBase = static_cast<const uint8_t*>(pixels);

    if (t->fold) {
        uint16_t* dst = static_cast<uint16_t*>(t->c3dTex.data);
        const bool in16 = t->format == SDL_PIXELFORMAT_RGBA5551 || t->format == SDL_PIXELFORMAT_RGBA4444, argb = t->format == SDL_PIXELFORMAT_ARGB8888;
        if (in16 && !(t->fold & 7)) {                          // square by square, as the card keeps them
            for (int half = 0; half * 1024 < t->w; ++half) for (int ty = 0; ty < t->fold >> 3; ++ty) for (int tx = 0; tx < 128; ++tx) {
                const int left = half * 1024 + tx * 8;
                if (left >= t->w) break;
                uint16_t* td = dst + ((size_t)(ty + half * (t->fold >> 3)) * (t->pow2W >> 3) + tx) * 64;
                const uint16_t* s = reinterpret_cast<const uint16_t*>(srcBase + (size_t)(ty * 8 + std::max(0, t->cutTop)) * pitch) + left;
                const int n = t->w - left;
                for (int m = 0; m < 64; ++m) td[m] = kMortonX[m] < n ? s[(size_t)kMortonY[m] * (pitch >> 1) + kMortonX[m]] : 0;
            }
            GSPGPU_FlushDataCache(t->c3dTex.data, t->c3dTex.size);
            return 0;
        }
        for (int y = 0; y < t->fold; ++y) for (int half = 0; half * 1024 < t->w; ++half) {
            const uint8_t* row = srcBase + (y + std::max(0, t->cutTop)) * pitch + half * 1024 * (in16 ? 2 : 4);
            const int py = y + half * t->fold, n = std::min(1024, t->w - half * 1024);
            for (int x = 0; x < n; ++x) {
                const uint8_t* p = row + x * (in16 ? 2 : 4);
                dst[tiledOffset(x, py, t->pow2W, t->pow2H)] = in16 ? *reinterpret_cast<const uint16_t*>(p)
                    : (uint16_t)((p[argb ? 2 : 0] >> 3) << 11 | (p[1] >> 3) << 6 | (p[argb ? 0 : 2] >> 3) << 1 | (p[3] >= 128 ? 1 : 0));
            }
        }
        GSPGPU_FlushDataCache(t->c3dTex.data, t->c3dTex.size);
        return 0;
    }

    // Downsampled 2:1 horizontal path for >1024px-wide backdrops (2048x384 -> 1024x384 RGBA5551)
    if (t->scaleDivX > 1) {
        int cw = std::min((t->w + 1) / 2, t->pow2W);
        int ch = std::min(t->h, t->pow2H);
        uint16_t* dst = static_cast<uint16_t*>(t->c3dTex.data);
        for (int y = 0; y < ch; ++y) {
            const uint8_t* row = srcBase + y * pitch;
            for (int x = 0; x < cw; ++x) {
                const uint8_t* p = row + (x * 2) * 4;
                uint16_t v = (uint16_t)(((p[0] >> 3) << 11) | ((p[1] >> 3) << 6) | ((p[2] >> 3) << 1) | (p[3] >= 128 ? 1 : 0));
                dst[tiledOffset(x, y, t->pow2W, t->pow2H)] = v;
            }
        }
        GSPGPU_FlushDataCache(t->c3dTex.data, t->c3dTex.size);
        return 0;
    }

    int cw = std::min(t->w, t->pow2W);
    int ch = std::min(t->h, t->pow2H);

    if (!t->given16 && t->c3dTex.fmt == GPU_RGBA5551) {      // 32 bits given, 16 kept
        const bool argb = t->format == SDL_PIXELFORMAT_ARGB8888;
        uint16_t* dst = static_cast<uint16_t*>(t->c3dTex.data);
        const int tilesX = t->pow2W >> 3;
        for (int ty = 0; ty < (ch + 7) >> 3; ++ty) for (int tx = 0; tx < (cw + 7) >> 3; ++tx) {
            uint16_t* td = dst + (ty * tilesX + tx) * 64;
            for (int m = 0; m < 64; ++m) {
                const int x = (tx << 3) + kMortonX[m], y = (ty << 3) + kMortonY[m];
                if (x >= cw || y >= ch) { td[m] = 0; continue; }
                const uint32_t c = reinterpret_cast<const uint32_t*>(srcBase + (size_t)y * pitch)[x];
                const uint32_t r = argb ? c >> 16 : c, b = argb ? c : c >> 16;
                td[m] = (uint16_t)((r >> 3 & 31u) << 11 | (c >> 11 & 31u) << 6 | (b >> 3 & 31u) << 1 | c >> 31);
            }
        }
    } else if (t->given16) {
        // Ultra-fast sequential 8x8 tile-order Morton swizzle (writes 64 contiguous halfwords per L1 cache burst!)
        uint16_t* dst = static_cast<uint16_t*>(t->c3dTex.data);
        const int tilesX = t->pow2W >> 3;
        const int fullTX = cw >> 3;
        const int fullTY = ch >> 3;
        const int pitch16 = pitch >> 1;
        const uint16_t* src16 = reinterpret_cast<const uint16_t*>(srcBase);

        for (int ty = 0; ty < fullTY; ++ty) {
            const uint16_t* rowBase = src16 + (ty << 3) * pitch16;
            uint16_t* tileRowDst = dst + (ty * tilesX) * 64;
            for (int tx = 0; tx < fullTX; ++tx) {
                const uint16_t* s = rowBase + (tx << 3);
                uint16_t* td = tileRowDst + tx * 64;
                for (int m = 0; m < 64; ++m) {
                    td[m] = s[kMortonY[m] * pitch16 + kMortonX[m]];
                }
            }
            if (cw & 7) {
                const int tx = fullTX;
                const int remX = cw - (tx << 3);
                const uint16_t* s = rowBase + (tx << 3);
                uint16_t* td = tileRowDst + tx * 64;
                for (int m = 0; m < 64; ++m) {
                    int lx = kMortonX[m];
                    td[m] = (lx < remX) ? s[kMortonY[m] * pitch16 + lx] : 0;
                }
            }
        }
        if (ch & 7) {
            const int ty = fullTY;
            const int remY = ch - (ty << 3);
            const uint16_t* rowBase = src16 + (ty << 3) * pitch16;
            uint16_t* tileRowDst = dst + (ty * tilesX) * 64;
            const int usedTX = (cw + 7) >> 3;
            for (int tx = 0; tx < usedTX; ++tx) {
                const int remX = std::min(8, cw - (tx << 3));
                const uint16_t* s = rowBase + (tx << 3);
                uint16_t* td = tileRowDst + tx * 64;
                for (int m = 0; m < 64; ++m) {
                    int lx = kMortonX[m], ly = kMortonY[m];
                    td[m] = (lx < remX && ly < remY) ? s[ly * pitch16 + lx] : 0;
                }
            }
        }
    } else if (t->format == SDL_PIXELFORMAT_ARGB8888) {
        // Input uint32 = 0xAARRGGBB -> PICA200 GPU_RGBA8 uint32 = 0xRRGGBBAA
        uint32_t* dst = static_cast<uint32_t*>(t->c3dTex.data);
        for (int y = 0; y < ch; ++y) {
            const uint32_t* row = reinterpret_cast<const uint32_t*>(srcBase + y * pitch);
            for (int x = 0; x < cw; ++x) {
                uint32_t p = row[x];
                dst[tiledOffset(x, y, t->pow2W, t->pow2H)] = (p << 8) | (p >> 24);
            }
        }
    } else {
        // SDL_PIXELFORMAT_ABGR8888 = bytes [R, G, B, A] -> PICA200 GPU_RGBA8 uint32 = (R<<24)|(G<<16)|(B<<8)|A
        uint32_t* dst = static_cast<uint32_t*>(t->c3dTex.data);
        for (int y = 0; y < ch; ++y) {
            const uint8_t* row = srcBase + y * pitch;
            for (int x = 0; x < cw; ++x) {
                uint32_t r = row[x * 4 + 0], g = row[x * 4 + 1], b = row[x * 4 + 2], a = row[x * 4 + 3];
                dst[tiledOffset(x, y, t->pow2W, t->pow2H)] = (r << 24) | (g << 16) | (b << 8) | a;
            }
        }
    }
    GSPGPU_FlushDataCache(t->c3dTex.data, t->c3dTex.size);
    return 0;
}

void N3DS_SwizzleIndices8x8(const uint8_t* src, uint8_t* dstMorton, int w, int h, int pow2W, int pow2H) {
    const int tilesX = pow2W >> 3;
    const int totalTiles = tilesX * (pow2H >> 3);
    std::memset(dstMorton, 0, (size_t)totalTiles * 64);
    const int usedTY = (h + 7) >> 3;
    const int usedTX = (w + 7) >> 3;
    for (int ty = 0; ty < usedTY; ++ty) {
        const int y0 = ty << 3;
        for (int tx = 0; tx < usedTX; ++tx) {
            const int x0 = tx << 3;
            uint8_t* td = dstMorton + (ty * tilesX + tx) * 64;
            for (int m = 0; m < 64; ++m) {
                int sx = x0 + kMortonX[m];
                int sy = y0 + kMortonY[m];
                td[m] = (sx < w && sy < h) ? src[(size_t)sy * w + sx] : 0;
            }
        }
    }
}

void N3DS_ApplyPalette5551(SDL_Texture* t, const uint8_t* idxMorton, const uint16_t* pal5551) {
    if (!t || !t->hasTex || !t->c3dTex.data || !idxMorton || !pal5551) return;
    if (t->format != SDL_PIXELFORMAT_RGBA5551) return;
    t->any.clear(); t->full.clear();
    uint16_t* dst = static_cast<uint16_t*>(t->c3dTex.data);
    const size_t n = (size_t)t->pow2W * (size_t)t->pow2H;
    for (size_t i = 0; i < n; ++i) dst[i] = pal5551[idxMorton[i]];
    GSPGPU_FlushDataCache(t->c3dTex.data, t->c3dTex.size);
}

int SDL_SetTextureBlendMode(SDL_Texture* t, SDL_BlendMode mode) { if (t) t->blend = mode; return 0; }
int SDL_GetTextureBlendMode(SDL_Texture* t, SDL_BlendMode* mode) { if (t && mode) *mode = t->blend; return 0; }
int SDL_SetTextureColorMod(SDL_Texture* t, Uint8 r, Uint8 g, Uint8 b) { if (t) { t->modR = r; t->modG = g; t->modB = b; } return 0; }
int SDL_GetTextureColorMod(SDL_Texture* t, Uint8* r, Uint8* g, Uint8* b) { if (t) { if (r) *r = t->modR; if (g) *g = t->modG; if (b) *b = t->modB; } return 0; }
int SDL_SetTextureAlphaMod(SDL_Texture* t, Uint8 a) { if (t) t->modA = a; return 0; }
int SDL_GetTextureAlphaMod(SDL_Texture* t, Uint8* a) { if (t && a) *a = t->modA; return 0; }
int SDL_SetTextureScaleMode(SDL_Texture* t, SDL_ScaleMode mode) {
    if (t && t->hasTex && t->scaleMode != mode) {
        C2D_Flush();                                       // what is waiting keeps the old way
        t->scaleMode = mode;
        GPU_TEXTURE_FILTER_PARAM f = (mode == SDL_ScaleModeLinear) ? GPU_LINEAR : GPU_NEAREST;
        C3D_TexSetFilter(&t->c3dTex, f, f);
        C2D_Prepare();                                     // the card reads the filter only when a sheet is bound: bind anew
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    }
    return 0;
}
int SDL_GetTextureScaleMode(SDL_Texture* t, SDL_ScaleMode* mode) { if (t && mode) *mode = t->scaleMode; return 0; }
int SDL_SetTextureUserData(SDL_Texture* t, void* userdata) { if (t) t->userData = userdata; return 0; }
void* SDL_GetTextureUserData(SDL_Texture* t) { return t ? t->userData : nullptr; }
int SDL_QueryTexture(SDL_Texture* t, Uint32* format, int* access, int* w, int* h) {
    if (!t) return -1;
    if (format) *format = t->format;
    if (access) *access = t->isTarget ? SDL_TEXTUREACCESS_TARGET : SDL_TEXTUREACCESS_STATIC;
    if (w) *w = t->w;
    if (h) *h = t->h;
    return 0;
}
SDL_Surface* SDL_CreateRGBSurfaceWithFormat(Uint32, int w, int h, int, Uint32 format) {
    auto* s = new SDL_Surface();
    s->w = w; s->h = h; s->pitch = w * 4; s->format = format;
    s->pixels = std::calloc((size_t)w * h, 4);
    s->owned = true;
    return s;
}
SDL_Surface* SDL_CreateRGBSurfaceWithFormatFrom(void* pixels, int w, int h, int, int pitch, Uint32 format) {
    auto* s = new SDL_Surface();
    s->w = w; s->h = h; s->pitch = pitch; s->format = format;
    s->pixels = pixels; s->owned = false;
    return s;
}
void SDL_FreeSurface(SDL_Surface* s) {
    if (!s) return;
    if (s->owned && s->pixels) std::free(s->pixels);
    delete s;
}
SDL_Texture* SDL_CreateTextureFromSurface(SDL_Renderer* r, SDL_Surface* s) {
    if (!r || !s || !s->pixels || s->w <= 0 || s->h <= 0) return nullptr;
    SDL_Texture* t = SDL_CreateTexture(r, s->format, SDL_TEXTUREACCESS_STATIC, s->w, s->h);
    if (t) SDL_UpdateTexture(t, nullptr, s->pixels, s->pitch);
    return t;
}

int SDL_SetRenderTarget(SDL_Renderer* r, SDL_Texture* t) {
    if (!r) return -1;
    if (collecting) drawItems(r);
    if (t && t->rt) {
        if (!r->activeTarget && r->activeScreen == 0) {
            r->savedTopOffX = r->viewOffX * 400.0f / (float)r->topW;
            r->savedTopOffY = r->viewOffY;
            r->savedTopScaleX = r->viewScaleX * 400.0f / (float)r->topW;
            r->savedTopScaleY = r->viewScaleY;
            r->hasSavedTopView = true;
        }
        N3DS_SelectTarget(r, t, 0.0f, 0.0f, 1.0f, t->targetScaleY);
        return 0;
    }
    if (r->hasSavedTopView) {
        r->hasSavedTopView = false;
        N3DS_SelectTopScreen(r, r->savedTopOffX, r->savedTopOffY, r->savedTopScaleX, r->savedTopScaleY);
    } else {
        N3DS_SelectTopScreen(r);
    }
    return 0;
}
SDL_Texture* SDL_GetRenderTarget(SDL_Renderer* r) { return r ? r->activeTarget : nullptr; }

int SDL_SetRenderDrawColor(SDL_Renderer* r, Uint8 cr, Uint8 cg, Uint8 cb, Uint8 ca) {
    if (r) { r->drawR = cr; r->drawG = cg; r->drawB = cb; r->drawA = ca; }
    return 0;
}

int SDL_GetRenderDrawColor(SDL_Renderer* r, Uint8* cr, Uint8* cg, Uint8* cb, Uint8* ca) {
    if (!r) return -1;
    *cr = r->drawR; *cg = r->drawG; *cb = r->drawB; *ca = r->drawA;
    return 0;
}

int SDL_SetRenderDrawBlendMode(SDL_Renderer* r, SDL_BlendMode mode) {
    if (r) r->drawBlend = mode;
    return 0;
}

int SDL_RenderClear(SDL_Renderer* r) {
    if (!r) return -1;
    if (collecting) drawItems(r);
    C3D_RenderTarget* tgt = (r->activeTarget && r->activeTarget->rt)
        ? r->activeTarget->rt
        : ((r->activeScreen == 1) ? r->botTarget : r->topTarget);
    if (tgt) C2D_TargetClear(tgt, C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA));
    return 0;
}

int SDL_RenderSetClipRect(SDL_Renderer* r, const SDL_Rect* rect) {
    if (!r) return -1;
    if (collecting) {                                    // kept with every piece, so that the backdrop and the map stay one list
        r->clipEnabled = rect != nullptr;
        if (rect) r->clipRect = *rect;
        return 0;
    }
    ++g_perf.flush;
    C2D_Flush();
    cardClip = rect != nullptr; if (rect) cardRect = *rect;
    if (!rect) {
        r->clipEnabled = false;
        C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
        return 0;
    }
    r->clipEnabled = true;
    r->clipRect = *rect;
    if (r->activeTarget) {
        // Offscreen C3D_RenderTargetCreateFromTex is NOT rotated 90 deg CCW (tilt == false)
        int tw = r->activeTarget->pow2W;
        int th = r->activeTarget->pow2H;
        int sx0 = std::clamp((int)(r->viewOffX + rect->x * r->viewScaleX), 0, tw);
        int sy0 = std::clamp((int)(r->viewOffY + rect->y * r->viewScaleY), 0, th);
        int sx1 = std::clamp((int)(r->viewOffX + (rect->x + rect->w) * r->viewScaleX), 0, tw);
        int sy1 = std::clamp((int)(r->viewOffY + (rect->y + rect->h) * r->viewScaleY), 0, th);
        C3D_SetScissor(GPU_SCISSOR_NORMAL, (u32)sx0, (u32)(th - sy1), (u32)sx1, (u32)(th - sy0));
        return 0;
    }
    // Note: 3DS LCD framebuffers are physically rotated 90 deg CCW (240 wide x 400/320 tall)
    int scrW = (r->activeScreen == 1) ? 320 : r->topW;
    int scrH = 240;
    int sx0 = std::clamp((int)(r->viewOffX + rect->x * r->viewScaleX), 0, scrW);
    int sy0 = std::clamp((int)(r->viewOffY + rect->y * r->viewScaleY), 0, scrH);
    int sx1 = std::clamp((int)(r->viewOffX + (rect->x + rect->w) * r->viewScaleX), 0, scrW);
    int sy1 = std::clamp((int)(r->viewOffY + (rect->y + rect->h) * r->viewScaleY), 0, scrH);
    C3D_SetScissor(GPU_SCISSOR_NORMAL, (u32)(scrH - sy1), (u32)(scrW - sx1), (u32)(scrH - sy0), (u32)(scrW - sx0));   // both axes run backwards on the turned panel
    return 0;
}

bool SDL_RenderIsClipEnabled(SDL_Renderer* r) {
    return r ? r->clipEnabled : false;
}

void SDL_RenderGetClipRect(SDL_Renderer* r, SDL_Rect* rect) {
    if (r && rect) *rect = r->clipRect;
}

bool SDL_IntersectRect(const SDL_Rect* a, const SDL_Rect* b, SDL_Rect* res) {
    if (!a || !b) return false;
    int x0 = std::max(a->x, b->x);
    int y0 = std::max(a->y, b->y);
    int x1 = std::min(a->x + a->w, b->x + b->w);
    int y1 = std::min(a->y + a->h, b->y + b->h);
    if (x1 <= x0 || y1 <= y0) return false;
    if (res) *res = SDL_Rect{ x0, y0, x1 - x0, y1 - y0 };
    return true;
}

int SDL_RenderFlush(SDL_Renderer* r) { if (collecting && r) drawItems(r); C2D_Flush(); return 0; }

int SDL_RenderDrawPoint(SDL_Renderer* r, int x, int y) {
    SDL_Rect dot{ x, y, 1, 1 };
    return SDL_RenderFillRect(r, &dot);
}

int SDL_RenderDrawPointF(SDL_Renderer* r, float x, float y) {
    SDL_FRect dot{ x, y, 1.0f, 1.0f };
    return SDL_RenderFillRectF(r, &dot);
}

int SDL_RenderFillRect(SDL_Renderer* r, const SDL_Rect* rect) {
    if (!r || !rect || rect->w <= 0 || rect->h <= 0) return 0;
    if (collecting) { const SDL_FRect f{ (float)rect->x, (float)rect->y, (float)rect->w, (float)rect->h }; return SDL_RenderFillRectF(r, &f); }
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    C2D_DrawRectSolid((float)rect->x, (float)rect->y, 0.5f, (float)rect->w, (float)rect->h, col);
    return 0;
}

int SDL_RenderFillRectF(SDL_Renderer* r, const SDL_FRect* rect) {
    if (!r || !rect || rect->w <= 0.0f || rect->h <= 0.0f) return 0;
    if (collecting) { items.push_back({ nullptr, {}, *rect, SDL_FLIP_NONE, 0.0, {}, false, true, r->drawBlend, r->drawR, r->drawG, r->drawB, r->drawA, r->clipEnabled, r->clipRect }); return 0; }
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    C2D_DrawRectSolid(rect->x, rect->y, 0.5f, rect->w, rect->h, col);
    return 0;
}

int SDL_RenderFillRects(SDL_Renderer* r, const SDL_Rect* rects, int count) {
    if (!r || !rects || count <= 0) return 0;
    if (collecting) drawItems(r);
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    for (int i = 0; i < count; ++i) {
        if (rects[i].w > 0 && rects[i].h > 0)
            C2D_DrawRectSolid((float)rects[i].x, (float)rects[i].y, 0.5f, (float)rects[i].w, (float)rects[i].h, col);
    }
    return 0;
}

int SDL_RenderDrawRect(SDL_Renderer* r, const SDL_Rect* rect) {
    if (!r || !rect || rect->w <= 0 || rect->h <= 0) return 0;
    if (collecting) drawItems(r);
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    float x = (float)rect->x, y = (float)rect->y, w = (float)rect->w, h = (float)rect->h;
    C2D_DrawRectSolid(x, y, 0.5f, w, 1.0f, col);
    C2D_DrawRectSolid(x, y + h - 1.0f, 0.5f, w, 1.0f, col);
    C2D_DrawRectSolid(x, y, 0.5f, 1.0f, h, col);
    C2D_DrawRectSolid(x + w - 1.0f, y, 0.5f, 1.0f, h, col);
    return 0;
}

int SDL_RenderDrawRectF(SDL_Renderer* r, const SDL_FRect* q) {
    if (!q) return -1;
    const SDL_FRect side[4] = { { q->x, q->y, q->w, 1 }, { q->x, q->y + q->h - 1, q->w, 1 }, { q->x, q->y, 1, q->h }, { q->x + q->w - 1, q->y, 1, q->h } };
    for (const SDL_FRect& s : side) SDL_RenderFillRectF(r, &s);
    return 0;
}

int SDL_RenderSetViewport(SDL_Renderer*, const SDL_Rect*) { return 0; }
void SDL_RenderGetViewport(SDL_Renderer* r, SDL_Rect* v) { if (!v) return; *v = SDL_Rect{ 0, 0, 0, 0 }; SDL_GetRendererOutputSize(r, &v->w, &v->h); }      // never set: the whole picture

int SDL_RenderDrawLine(SDL_Renderer* r, int x1, int y1, int x2, int y2) {
    if (!r) return 0;
    if (collecting) drawItems(r);
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    C2D_DrawLine((float)x1, (float)y1, col, (float)x2, (float)y2, col, 1.0f, 0.5f);
    return 0;
}

int SDL_RenderDrawLineF(SDL_Renderer* r, float x1, float y1, float x2, float y2) {
    if (!r) return 0;
    if (collecting) drawItems(r);
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    C2D_DrawLine(x1, y1, col, x2, y2, col, 1.0f, 0.5f);
    return 0;
}

int SDL_RenderDrawLinesF(SDL_Renderer* r, const SDL_FPoint* pts, int count) {
    if (!r || !pts || count < 2) return 0;
    if (collecting) drawItems(r);
    plainView();
    ensureBlendMode(r, r->drawBlend);
    u32 col = C2D_Color32(r->drawR, r->drawG, r->drawB, r->drawA);
    for (int i = 0; i + 1 < count; ++i)
        C2D_DrawLine(pts[i].x, pts[i].y, col, pts[i + 1].x, pts[i + 1].y, col, 1.0f, 0.5f);
    return 0;
}

int SDL_RenderCopyExF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect* dst,
                      double angleDeg, const SDL_FPoint* center, SDL_RendererFlip flip) {
    if (!r || !t || !t->hasTex) return 0;
    if (t->cutTop >= 0) {                                 // a layer without its empty rows: the picture is cut to those there are
        SDL_Rect q = src ? *src : SDL_Rect{ 0, 0, t->w, t->h };
        SDL_FRect d = dst ? *dst : SDL_FRect{ 0.0f, 0.0f, (float)q.w, (float)q.h };
        const int a = std::max(q.y, t->cutTop), b = std::min(q.y + q.h, t->cutTop + t->fold);
        if (a >= b) return 0;
        const float k = d.h / (float)q.h;
        d.y += (float)(a - q.y) * k; d.h = (float)(b - a) * k;
        q.h = b - a; q.y = a - t->cutTop;
        if (!collecting || turning) return drawNow(r, t, &q, &d, angleDeg, center, flip);
        items.push_back({ t, q, d, flip, angleDeg, center ? *center : SDL_FPoint{}, center != nullptr, false, t->blend, t->modR, t->modG, t->modB, t->modA, r->clipEnabled, r->clipRect });
        return 0;
    }
    if (!collecting || turning) return drawNow(r, t, src, dst, angleDeg, center, flip);
    const SDL_Rect s = src ? *src : SDL_Rect{ 0, 0, t->w, t->h };
    items.push_back({ t, s, dst ? *dst : SDL_FRect{ 0.0f, 0.0f, (float)s.w, (float)s.h }, flip, angleDeg, center ? *center : SDL_FPoint{}, center != nullptr, false, t->blend, t->modR, t->modG, t->modB, t->modA, r->clipEnabled, r->clipRect });
    return 0;
}
bool N3DS_SwapLast(SDL_Texture* was, SDL_Texture* now, const SDL_FRect& dst) {
    if (!collecting || items.empty()) return false;
    Item& i = items.back();
    if (i.t != was || i.fill || i.dst.x != dst.x || i.dst.y != dst.y || i.dst.w != dst.w || i.dst.h != dst.h) return false;
    i.t = now;
    return true;
}
namespace {
int drawNow(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect* dst, double angleDeg, const SDL_FPoint* center, SDL_RendererFlip flip) {
    int sx = src ? src->x : 0;
    int sy = src ? src->y : 0;
    int sw = src ? src->w : t->w;
    int sh = src ? src->h : t->h;
    if (sw <= 0 || sh <= 0) return 0;
    if (turning == 1) { turned.push_back({ t, { sx, sy, sw, sh }, dst ? *dst : SDL_FRect{ 0.0f, 0.0f, (float)sw, (float)sh }, flip, angleDeg, center ? *center : SDL_FPoint{}, center != nullptr, false, t->blend, 255, 255, 255, 255 }); return 0; }
    if (t->fold && sx < 1024 && sx + sw > 1024 && angleDeg == 0.0) {     // over the fold: two pieces
        const SDL_FRect d = dst ? *dst : SDL_FRect{ 0.0f, 0.0f, (float)sw, (float)sh };
        const SDL_Rect a{ sx, sy, 1024 - sx, sh }, b{ 1024, sy, sx + sw - 1024, sh };
        const float cut = d.w * (float)a.w / (float)sw;
        const bool turned = (flip & SDL_FLIP_HORIZONTAL) != 0;
        const SDL_FRect da{ turned ? d.x + d.w - cut : d.x, d.y, cut, d.h }, db{ turned ? d.x : d.x + cut, d.y, d.w - cut, d.h };
        drawNow(r, t, &a, &da, 0.0, nullptr, flip);
        return drawNow(r, t, &b, &db, 0.0, nullptr, flip);
    }
    if (t->fold && sx >= 1024) { sx -= 1024; sy += t->fold; }
    ++g_perf.draws; if (g_perf.last != t) { g_perf.last = t; ++g_perf.tex; }

    float dx = dst ? dst->x : 0.0f;
    float dy = dst ? dst->y : 0.0f;
    float dw = dst ? dst->w : (float)sw;
    float dh = dst ? dst->h : (float)sh;
    if (dw <= 0.0f || dh <= 0.0f) return 0;
    if (!r->activeTarget) { const float W = r->activeScreen ? 320 : r->topW; float x0 = r->viewOffX + dx * r->viewScaleX, y0 = r->viewOffY + dy * r->viewScaleY, x1 = x0 + dw * r->viewScaleX, y1 = y0 + dh * r->viewScaleY;
      if (angleDeg == 0.0 && (x1 <= 0 || y1 <= 0 || x0 >= W || y0 >= 240)) ++g_perf.off;
      else g_perf.area += std::max(0.0f, std::min(x1, W) - std::max(x0, 0.0f)) * std::max(0.0f, std::min(y1, 240.0f) - std::max(y0, 0.0f)); }

    Tex3DS_SubTexture sub{};
    float invPowW = 1.0f / (float)(t->pow2W * t->scaleDivX);
    sub.width  = (u16)std::max(1, sw / t->scaleDivX);
    sub.height = (u16)sh;
    sub.left   = (float)sx * invPowW;
    sub.right  = (float)(sx + sw) * invPowW;
    sub.top    = 1.0f - (float)sy / (float)t->pow2H;
    sub.bottom = 1.0f - (float)(sy + sh) / (float)t->pow2H;
    if (r->viewScaleX != 1.0f || r->viewScaleY != 1.0f) {   // 640 dots on 400: every fifth sample falls between two dots and would take either
        const float e = 0.03f / (float)t->pow2W, f = 0.03f / (float)t->pow2H;
        sub.left += e; sub.right += e; sub.top -= f; sub.bottom -= f;
    }
    if (flip & SDL_FLIP_HORIZONTAL) std::swap(sub.left, sub.right);

    C2D_Image img{ &t->c3dTex, &sub };
    C2D_DrawParams params{};
    params.depth = 0.5f;
    if (angleDeg != 0.0) {
        float cx = center ? center->x : (dw * 0.5f);
        float cy = center ? center->y : (dh * 0.5f);
        params.pos.x = dx + cx;
        params.pos.y = dy + cy;
        params.pos.w = dw;
        params.pos.h = dh;
        params.center.x = cx;
        params.center.y = cy;
        params.angle = (float)(angleDeg * kDegToRad);
    } else {
        params.pos.x = dx;
        params.pos.y = dy;
        params.pos.w = dw;
        params.pos.h = dh;
        params.center.x = 0.0f;
        params.center.y = 0.0f;
        params.angle = 0.0f;
    }

    if (flip & SDL_FLIP_VERTICAL) params.pos.h = -params.pos.h;      // (top below bottom would mean a picture stored on its side: another piece of the sheet)

    bool needTint = turning ? turning == 2 : (t->modR != 255 || t->modG != 255 || t->modB != 255 || t->modA != 255);
    C2D_ImageTint tint{};
    if (needTint) C2D_PlainImageTint(&tint, turning ? C2D_Color32(255, 255, 255, 255) : C2D_Color32(t->modR, t->modG, t->modB, t->modA), 1.0f);

    plainView();
    ensureBlendMode(r, turning == 2 ? SDL_BLENDMODE_BLEND : turning == 3 ? kTakeAway : t->blend);
    C2D_DrawImage(img, &params, needTint ? &tint : nullptr);
    return 0;
}
}

int SDL_RenderCopyF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect* dst) {
    return SDL_RenderCopyExF(r, t, src, dst, 0.0, nullptr, SDL_FLIP_NONE);
}

int SDL_RenderCopyEx(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect* dst,
                     double angleDeg, const SDL_Point* center, SDL_RendererFlip flip) {
    SDL_FRect fd{};
    if (dst) fd = { (float)dst->x, (float)dst->y, (float)dst->w, (float)dst->h };
    SDL_FPoint fc{};
    if (center) fc = { (float)center->x, (float)center->y };
    return SDL_RenderCopyExF(r, t, src, dst ? &fd : nullptr, angleDeg, center ? &fc : nullptr, flip);
}

int SDL_RenderCopy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect* dst) {
    return SDL_RenderCopyEx(r, t, src, dst, 0.0, nullptr, SDL_FLIP_NONE);
}

int SDL_RenderGeometry(SDL_Renderer* r, SDL_Texture* t, const SDL_Vertex* verts, int numVerts,
                       const int* indices, int numIndices) {
    if (!r || !verts || numVerts < 3) return 0;
    if (collecting) drawItems(r);
    if (!t || !t->hasTex) {
        plainView();
        ensureBlendMode(r, r->drawBlend);
        int tris = (indices && numIndices >= 3) ? (numIndices / 3) : (numVerts / 3);
        for (int i = 0; i < tris; ++i) {
            const SDL_Vertex& a = indices ? verts[indices[i * 3 + 0]] : verts[i * 3 + 0];
            const SDL_Vertex& b = indices ? verts[indices[i * 3 + 1]] : verts[i * 3 + 1];
            const SDL_Vertex& c = indices ? verts[indices[i * 3 + 2]] : verts[i * 3 + 2];
            C2D_DrawTriangle(a.position.x, a.position.y, C2D_Color32(a.color.r, a.color.g, a.color.b, a.color.a),
                             b.position.x, b.position.y, C2D_Color32(b.color.r, b.color.g, b.color.b, b.color.a),
                             c.position.x, c.position.y, C2D_Color32(c.color.r, c.color.g, c.color.b, c.color.a), 0.5f);
        }
        return 0;
    }
    // Textured quad fast path: handles both CW (0=TL,1=TR,2=BR,3=BL) and strip (0=TL,1=TR,2=BL,3=BR)
    if (numVerts >= 4) {
        bool isCW = (indices && numIndices >= 6 && indices[3] == 0 && indices[4] == 2 && indices[5] == 3);
        const SDL_Vertex& v0 = verts[0];
        const SDL_Vertex& v1 = verts[1];
        const SDL_Vertex& vBL = isCW ? verts[3] : verts[2];
        const SDL_Vertex& vBR = isCW ? verts[2] : verts[3];
        float dx = v1.position.x - v0.position.x, dy = v1.position.y - v0.position.y;
        float ex = vBL.position.x - v0.position.x, ey = vBL.position.y - v0.position.y;
        const float ratio = std::fabs(dy) + std::fabs(ex) > 0.01f ? viewRatio(r) : 1.0f;
        const bool square = std::fabs(ratio - 1.0f) > 0.01f;
        if (square) { dy *= ratio; ey *= ratio; }
        float w = std::hypot(dx, dy);
        float h = std::hypot(ex, ey);
        if (w <= 0.1f || h <= 0.1f) return 0;
        float ang = std::atan2(dy, dx);
        float cx = 0.25f * (v0.position.x + v1.position.x + vBL.position.x + vBR.position.x);
        float cy = 0.25f * (v0.position.y + v1.position.y + vBL.position.y + vBR.position.y) * (square ? ratio : 1.0f);

        float uMin = std::min(std::min(v0.tex_coord.x, v1.tex_coord.x), std::min(vBL.tex_coord.x, vBR.tex_coord.x));
        float uMax = std::max(std::max(v0.tex_coord.x, v1.tex_coord.x), std::max(vBL.tex_coord.x, vBR.tex_coord.x));
        float tvMin = std::min(std::min(v0.tex_coord.y, v1.tex_coord.y), std::min(vBL.tex_coord.y, vBR.tex_coord.y));
        float tvMax = std::max(std::max(v0.tex_coord.y, v1.tex_coord.y), std::max(vBL.tex_coord.y, vBR.tex_coord.y));
        bool flipX = (v1.tex_coord.x < v0.tex_coord.x);
        bool flipY = (vBL.tex_coord.y < v0.tex_coord.y);

        float physW = (float)(t->w / t->scaleDivX);
        float foldV = 0.0f;
        if (t->fold && uMin * physW >= 1024.0f) { uMin -= 1024.0f / physW; uMax -= 1024.0f / physW; foldV = (float)t->fold / (float)t->pow2H; }
        Tex3DS_SubTexture sub{};
        sub.width  = (u16)std::max(1.0f, (uMax - uMin) * physW);
        sub.height = (u16)std::max(1.0f, (tvMax - tvMin) * (float)t->h);
        sub.left   = (uMin * physW) / (float)t->pow2W;
        sub.right  = (uMax * physW) / (float)t->pow2W;
        sub.top    = 1.0f - (tvMin * (float)t->h) / (float)t->pow2H - foldV;
        sub.bottom = 1.0f - (tvMax * (float)t->h) / (float)t->pow2H - foldV;
        if (flipX) std::swap(sub.left, sub.right);

        C2D_Image img{ &t->c3dTex, &sub };
        C2D_DrawParams params{};
        params.depth = 0.5f;
        params.pos.x = cx;
        params.pos.y = cy;
        params.pos.w = w;
        params.pos.h = flipY ? -h : h;
        params.center.x = w * 0.5f;
        params.center.y = h * 0.5f;
        params.angle = ang;

        bool needTint = (v0.color.r != 255 || v0.color.g != 255 || v0.color.b != 255 || v0.color.a != 255);
        C2D_ImageTint tint{};
        if (needTint) C2D_PlainImageTint(&tint, C2D_Color32(v0.color.r, v0.color.g, v0.color.b, v0.color.a), 1.0f);
        if (square) turnedView(ratio); else plainView();
        ensureBlendMode(r, t->blend);
        C2D_DrawImage(img, &params, needTint ? &tint : nullptr);
    }
    return 0;
}

Uint32 SDL_GetTicks() { return (Uint32)osGetTime(); }
Uint64 SDL_GetPerformanceCounter() { return svcGetSystemTick(); }
Uint64 SDL_GetPerformanceFrequency() { return SYSCLOCK_ARM11; }

// libctru gives pictures 32 MB at most and the rest to the program, which needs 30 of its 90: the full-width backdrops want more.
extern "C" {
extern char *fake_heap_start, *fake_heap_end;
extern u32 __ctru_heap, __ctru_linear_heap, __ctru_heap_size, __ctru_linear_heap_size;
void mappableInit(u32 addrMin, u32 addrMax);
u32 n3dsRoom = 0;                                         // what the console gave the program
void __system_allocateHeaps(void) {
    Handle limits = 0;
    s64 most = 0, used = 0;
    ResourceLimitType kind = RESLIMIT_COMMIT;
    svcGetResourceLimit(&limits, CUR_PROCESS_HANDLE);
    svcGetResourceLimitLimitValues(&most, limits, &kind, 1);
    svcGetResourceLimitCurrentValues(&used, limits, &kind, 1);
    svcCloseHandle(limits);
    const u32 MB = 1024 * 1024, room = (u32)(most - used) & ~0xFFFu;
    u32 linear = std::min(std::max(std::min(room / 2, 32 * MB), room > 54 * MB ? room - 54 * MB : 0), 52 * MB);   // the program itself takes 36, up to 50 with a CD song and files read ahead
    linear &= ~0xFFFu;
    __ctru_linear_heap_size = linear;
    __ctru_heap_size = room - linear;
    n3dsRoom = room;
    u32 at = 0;
    __ctru_heap = OS_HEAP_AREA_BEGIN;
    if (R_FAILED(svcControlMemory(&at, __ctru_heap, 0, __ctru_heap_size, MEMOP_ALLOC, (MemPerm)(MEMPERM_READ | MEMPERM_WRITE)))) svcBreak(USERBREAK_PANIC);
    if (R_FAILED(svcControlMemory(&__ctru_linear_heap, 0, 0, __ctru_linear_heap_size, MEMOP_ALLOC_LINEAR, (MemPerm)(MEMPERM_READ | MEMPERM_WRITE)))) svcBreak(USERBREAK_PANIC);
    mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END);
    fake_heap_start = (char*)__ctru_heap;
    fake_heap_end = fake_heap_start + __ctru_heap_size;
}
}
#endif
