#pragma once
// Native New Nintendo 3DS PICA200 (citro2d + citro3d + libctru) backend shim
// Implements the exact 2D rendering & event subset used by Rusty N3DS Port with
// ZERO SDL2 dependency, 100% native hardware dual-screen C2D targets (Top 400x240 + Bottom 320x240),
// Morton Z-swizzled GPU_RGBA5551/GPU_RGBA4444 textures, and locked 60 FPS VSync!
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <cstdint>
#include <cstddef>
#include <vector>

typedef uint8_t  Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef uint64_t Uint64;
typedef int16_t  Sint16;
typedef int32_t  Sint32;

typedef int SDL_bool;
#define SDL_FALSE 0
#define SDL_TRUE  1

struct N3Perf { unsigned draws = 0, tex = 0, flush = 0, ups = 0; uint64_t upTicks = 0, waitTicks = 0; void* last = nullptr; unsigned off = 0; double area = 0; uint64_t mark = 0, sec[8] = {}; unsigned md = 0, secd[8] = {};
  void begin() { mark = svcGetSystemTick(); md = draws; } void end(int s) { uint64_t n = svcGetSystemTick(); sec[s] += n - mark; secd[s] += draws - md; mark = n; md = draws; } };
extern N3Perf g_perf;
struct SDL_Rect   { int x, y, w, h; };
struct SDL_FRect  { float x, y, w, h; };
struct SDL_Point  { int x, y; };
struct SDL_FPoint { float x, y; };
struct SDL_Color  { Uint8 r, g, b, a; };
struct SDL_Vertex { SDL_FPoint position; SDL_Color color; SDL_FPoint tex_coord; };

typedef enum {
    SDL_FLIP_NONE = 0,
    SDL_FLIP_HORIZONTAL = 1,
    SDL_FLIP_VERTICAL = 2
} SDL_RendererFlip;

typedef enum {
    SDL_BLENDMODE_NONE = 0,
    SDL_BLENDMODE_BLEND = 1,
    SDL_BLENDMODE_ADD = 2,
    SDL_BLENDMODE_PREMUL = 3,
    SDL_BLENDMODE_MOD = 4,
    SDL_BLENDMODE_MUL = 5,
    SDL_BLENDMODE_INVERT = 6      // white turns every colour into its opposite
} SDL_BlendMode;

enum {
    SDL_BLENDFACTOR_ZERO = 0,
    SDL_BLENDFACTOR_ONE_MINUS_DST_COLOR = 3,
    SDL_BLENDFACTOR_ONE = 1,
    SDL_BLENDFACTOR_ONE_MINUS_SRC_ALPHA = 2,
    SDL_BLENDOPERATION_ADD = 1
};
struct SDL_RendererInfo { Uint32 flags = 0; };
inline int SDL_GetRendererInfo(struct SDL_Renderer*, SDL_RendererInfo*) { return -1; }      // nothing to tell: it is the card that draws
inline SDL_BlendMode SDL_ComposeCustomBlendMode(int src, int, int, int, int, int) { return src == SDL_BLENDFACTOR_ONE_MINUS_DST_COLOR ? SDL_BLENDMODE_INVERT : SDL_BLENDMODE_PREMUL; }

typedef enum {
    SDL_ScaleModeNearest = 0,
    SDL_ScaleModeLinear = 1
} SDL_ScaleMode;

typedef enum {
    SDL_TEXTUREACCESS_STATIC = 0,
    SDL_TEXTUREACCESS_STREAMING = 1,
    SDL_TEXTUREACCESS_TARGET = 2
} SDL_TextureAccess;

enum {
    SDL_PIXELFORMAT_ABGR8888 = 1,
    SDL_PIXELFORMAT_RGBA8888 = 2,
    SDL_PIXELFORMAT_ARGB8888 = 3,
    SDL_PIXELFORMAT_RGBA5551 = 4,
    SDL_PIXELFORMAT_RGBA4444 = 5,
    SDL_PIXELFORMAT_RGBA32 = 1 // little-endian bytes R,G,B,A == ABGR8888
};

enum {
    SDL_INIT_VIDEO = 1,
    SDL_INIT_AUDIO = 2,
    SDL_INIT_GAMECONTROLLER = 4
};

enum {
    SDL_WINDOW_SHOWN = 1,
    SDL_WINDOW_HIDDEN = 2,
    SDL_WINDOW_RESIZABLE = 4,
    SDL_WINDOW_FULLSCREEN = 8,
    SDL_WINDOW_FULLSCREEN_DESKTOP = 16,
    SDL_WINDOW_MINIMIZED = 32,
    SDL_WINDOW_MAXIMIZED = 64,
    SDL_WINDOWPOS_CENTERED = 0,
    SDL_RENDERER_ACCELERATED = 1,
    SDL_RENDERER_PRESENTVSYNC = 2,
    SDL_RENDERER_SOFTWARE = 4
};
#define SDL_MESSAGEBOX_ERROR 0x10
struct SDL_DisplayMode { int w = 400, h = 240, refresh_rate = 60; };
struct SDL_Surface { int w = 0, h = 0, pitch = 0; Uint32 format = SDL_PIXELFORMAT_RGBA32; void* pixels = nullptr; bool owned = false; };

#define SDL_HINT_RENDER_SCALE_QUALITY "SCALE_QUALITY"
#define SDL_HINT_RENDER_DRIVER "RENDER_DRIVER"
#define SDL_BUTTON_LEFT 1

typedef int SDL_Keycode;
typedef int SDL_Scancode;

enum {
    SDLK_UNKNOWN = 0,
    SDLK_TAB = 9,
    SDLK_RETURN = 13,
    SDLK_ESCAPE = 27,
    SDLK_SPACE = 32,
    SDLK_a = 'a', SDLK_b = 'b', SDLK_c = 'c', SDLK_d = 'd', SDLK_e = 'e', SDLK_f = 'f',
    SDLK_g = 'g', SDLK_h = 'h', SDLK_i = 'i', SDLK_j = 'j', SDLK_k = 'k', SDLK_l = 'l',
    SDLK_m = 'm', SDLK_n = 'n', SDLK_o = 'o', SDLK_p = 'p', SDLK_q = 'q', SDLK_r = 'r',
    SDLK_s = 's', SDLK_t = 't', SDLK_u = 'u', SDLK_v = 'v', SDLK_w = 'w', SDLK_x = 'x',
    SDLK_y = 'y', SDLK_z = 'z',
    SDLK_UP = 256, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT,
    SDLK_KP_ENTER,
    SDLK_F1, SDLK_F2, SDLK_F3, SDLK_F4, SDLK_F5, SDLK_F6, SDLK_F7, SDLK_F8, SDLK_F9, SDLK_F10, SDLK_F11, SDLK_F12,
    SDLK_LSHIFT, SDLK_RSHIFT, SDLK_LCTRL, SDLK_RCTRL, SDLK_LALT, SDLK_RALT, SDLK_BACKSPACE, SDLK_AC_BACK
};

enum {
    SDL_SCANCODE_UNKNOWN = 0,
    SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_UP, SDL_SCANCODE_DOWN,
    SDL_SCANCODE_A, SDL_SCANCODE_B, SDL_SCANCODE_C, SDL_SCANCODE_D, SDL_SCANCODE_E, SDL_SCANCODE_F,
    SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L,
    SDL_SCANCODE_M, SDL_SCANCODE_N, SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_Q, SDL_SCANCODE_R,
    SDL_SCANCODE_S, SDL_SCANCODE_T, SDL_SCANCODE_U, SDL_SCANCODE_V, SDL_SCANCODE_W, SDL_SCANCODE_X,
    SDL_SCANCODE_Y, SDL_SCANCODE_Z,
    SDL_SCANCODE_SPACE, SDL_SCANCODE_RETURN, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_TAB, SDL_SCANCODE_BACKSPACE,
    SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL,
    SDL_SCANCODE_F1, SDL_SCANCODE_F2, SDL_SCANCODE_F3, SDL_SCANCODE_F4, SDL_SCANCODE_F5,
    SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F8, SDL_SCANCODE_F9, SDL_SCANCODE_F10, SDL_SCANCODE_F11, SDL_SCANCODE_F12,
    SDL_SCANCODE_KP_8, SDL_SCANCODE_KP_2,
    SDL_NUM_SCANCODES = 64
};

enum {
    SDL_QUIT = 1,
    SDL_KEYDOWN = 2,
    SDL_KEYUP = 3,
    SDL_MOUSEBUTTONDOWN = 4,
    SDL_CONTROLLERDEVICEADDED = 5,
    SDL_CONTROLLERBUTTONDOWN = 6,
    SDL_CONTROLLERBUTTONUP, SDL_CONTROLLERAXISMOTION, SDL_CONTROLLERDEVICEREMOVED,
    SDL_FINGERDOWN, SDL_FINGERMOTION, SDL_FINGERUP,
    SDL_APP_WILLENTERBACKGROUND, SDL_APP_DIDENTERBACKGROUND, SDL_APP_WILLENTERFOREGROUND, SDL_APP_DIDENTERFOREGROUND
};

typedef enum {
    SDL_CONTROLLER_BUTTON_INVALID = -1,
    SDL_CONTROLLER_BUTTON_A = 0, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
    SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_GUIDE, SDL_CONTROLLER_BUTTON_START,
    SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK,
    SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,
    SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN,
    SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
    SDL_CONTROLLER_BUTTON_MAX
} SDL_GameControllerButton;
typedef int SDL_JoystickID;
enum { SDL_CONTROLLER_AXIS_LEFTX = 0, SDL_CONTROLLER_AXIS_LEFTY = 1, SDL_CONTROLLER_AXIS_RIGHTY = 3, SDL_CONTROLLER_AXIS_TRIGGERLEFT = 4, SDL_CONTROLLER_AXIS_TRIGGERRIGHT = 5 };

struct SDL_Keysym { SDL_Scancode scancode; SDL_Keycode sym; };
struct SDL_KeyboardEvent { Uint32 type; Uint8 repeat; SDL_Keysym keysym; };
struct SDL_MouseButtonEvent { Uint32 type; Uint8 button; int x, y; };
struct SDL_ControllerButtonEvent { Uint32 type; SDL_JoystickID which; Uint8 button; };
struct SDL_ControllerAxisEvent { Uint32 type; SDL_JoystickID which; Uint8 axis; Sint16 value; };
struct SDL_TouchFingerEvent { Uint32 type; int64_t touchId, fingerId; float x, y; };
struct SDL_ControllerDeviceEvent { Uint32 type; int which; };
struct SDL_Event {
    Uint32 type;
    SDL_KeyboardEvent key;
    SDL_MouseButtonEvent button;
    SDL_ControllerButtonEvent cbutton;
    SDL_ControllerDeviceEvent cdevice;
    SDL_ControllerAxisEvent caxis;
    SDL_TouchFingerEvent tfinger;
};

struct SDL_Window;
struct SDL_GameController { int n = 0; };

struct SDL_Texture {
    C3D_Tex c3dTex;
    C3D_RenderTarget* rt = nullptr;
    bool hasTex = false;
    float targetScaleY = 1.0f;                            // rows kept of every row drawn (N3DS_CreatePageTarget)
    bool isTarget = false;
    int w = 0, h = 0;
    int pow2W = 0, pow2H = 0;
    int fold = 0;      // logical w 1025..2048: the right half lies this many rows below the left one (the chip takes 1024 across)
    int cutTop = -1;   // >= 0: only `fold` rows from this one on are stored, all the others are empty
    int scaleDivX = 1; // (only if that finds no room) 2 when logical w > 1024 (PICA200 hardware max 1024px)
    Uint32 format = SDL_PIXELFORMAT_RGBA5551;
    bool given16 = false;  // the game hands its dots over in 16 bits
    SDL_BlendMode blend = SDL_BLENDMODE_BLEND;
    SDL_ScaleMode scaleMode = SDL_ScaleModeNearest;
    Uint8 modR = 255, modG = 255, modB = 255, modA = 255;
    void* userData = nullptr;
    // Large sheets: a bit for every 8x8 square, HOLE_WORDS words a row; does it hold anything, is it without holes. Empty = not known.
    static constexpr int HOLE_WORDS = 9;
    std::vector<uint32_t> any, full;
    std::vector<uint8_t> copy;                            // the picture as the game gave it, once it changes only a part
    SDL_Rect locked{ 0, 0, 0, 0 };
    bool filled = false;                                  // something was put into all of it
    bool changing = false;                                // painted again and again: its holes are not looked for
};

// Between these two calls the pictures are collected; at the end only what can be seen of the large ones is drawn.
void N3DS_LayersBegin(struct SDL_Renderer* r);
void N3DS_TurnColours(struct SDL_Renderer* r, bool on);
void N3DS_LayersEnd(struct SDL_Renderer* r);

struct SDL_Renderer {
    C3D_RenderTarget* topTarget = nullptr;
    C3D_RenderTarget* botTarget = nullptr;
    SDL_Texture* activeTarget = nullptr;
    int activeScreen = 0; // 0 = Top 400x240, 1 = Bottom 320x240
    bool inFrame = false;
    Uint8 drawR = 0, drawG = 0, drawB = 0, drawA = 255;
    SDL_BlendMode drawBlend = SDL_BLENDMODE_BLEND;
    SDL_BlendMode activeBlend = SDL_BLENDMODE_BLEND;
    float viewScaleX = 1.0f, viewScaleY = 1.0f;
    float viewOffX = 0.0f, viewOffY = 0.0f;
    int topW = 400;                       // dots across the upper screen: 800 in its wide mode (dots half as wide as high)
    float savedTopScaleX = 1.0f, savedTopScaleY = 1.0f;
    float savedTopOffX = 0.0f, savedTopOffY = 0.0f;
    bool hasSavedTopView = false;
    bool clipEnabled = false;
    SDL_Rect clipRect{ 0, 0, 400, 240 };
};

// Lifecycle & Dual-Screen Frame Control
int SDL_Init(Uint32 flags);
void SDL_Quit();
const char* SDL_GetError();
void SDL_SetHint(const char*, const char*);
#define SDLCALL
typedef int (*SDL_EventFilter)(void*, SDL_Event*);
inline void SDL_SetEventFilter(SDL_EventFilter, void*) {}
inline void SDL_PumpEvents() {}
SDL_Window* SDL_CreateWindow(const char*, int, int, int, int, Uint32);
void SDL_DestroyWindow(SDL_Window*);
void SDL_SetWindowSize(SDL_Window*, int, int);
inline void SDL_GetWindowSize(SDL_Window*, int* w, int* h) { if (w) *w = 400; if (h) *h = 240; }
inline void SDL_GetWindowMinimumSize(SDL_Window*, int*, int*) {}       // no window here
inline void SDL_SetWindowMinimumSize(SDL_Window*, int, int) {}
SDL_Renderer* SDL_CreateRenderer(SDL_Window*, int, Uint32);
void SDL_DestroyRenderer(SDL_Renderer*);
void SDL_RenderSetLogicalSize(SDL_Renderer*, int, int);

// Native 3DS Frame Begin/End & View Transform helpers
void N3DS_BeginFrame(SDL_Renderer* r);
void N3DS_SelectTopScreen(SDL_Renderer* r, float offX = 0.0f, float offY = 0.0f, float scaleX = 1.0f, float scaleY = 1.0f);
void N3DS_SelectBottomScreen(SDL_Renderer* r);
void N3DS_SelectTarget(SDL_Renderer* r, SDL_Texture* t, float offX = 0.0f, float offY = 0.0f, float scaleX = 1.0f, float scaleY = 1.0f);
void N3DS_SwizzleIndices8x8(const uint8_t* src, uint8_t* dstMorton, int w, int h, int pow2W, int pow2H);
void N3DS_ApplyPalette5551(SDL_Texture* t, const uint8_t* idxMorton, const uint16_t* pal5551);
void SDL_RenderPresent(SDL_Renderer* r);

// Textures & Surfaces
SDL_Texture* SDL_CreateTexture(SDL_Renderer* r, Uint32 format, int access, int w, int h);
bool N3DS_SwapLast(SDL_Texture* was, SDL_Texture* now, const SDL_FRect& dst);   // the picture just collected is taken from another sheet instead
SDL_Texture* N3DS_CreatePageTarget();                    // a target drawn and read as 640x400, 240 rows of it kept
SDL_Texture* N3DS_CreateLayer(SDL_Renderer* r, int w, int h, int first, int last);   // a 5551 picture whose rows outside first..last-1 are empty
SDL_Surface* SDL_CreateRGBSurfaceWithFormat(Uint32 flags, int w, int h, int depth, Uint32 format);
SDL_Surface* SDL_CreateRGBSurfaceWithFormatFrom(void* pixels, int w, int h, int depth, int pitch, Uint32 format);
void SDL_FreeSurface(SDL_Surface* s);
SDL_Texture* SDL_CreateTextureFromSurface(SDL_Renderer* r, SDL_Surface* s);
void SDL_DestroyTexture(SDL_Texture* t);
int SDL_QueryTexture(SDL_Texture* t, Uint32* format, int* access, int* w, int* h);
int SDL_UpdateTexture(SDL_Texture* t, const SDL_Rect* rect, const void* pixels, int pitch);
int SDL_LockTexture(SDL_Texture* t, const SDL_Rect* rect, void** pixels, int* pitch);
void SDL_UnlockTexture(SDL_Texture* t);
bool N3DS_ReadTexture(SDL_Texture* t, std::vector<uint32_t>& px);   // a picture back from the card's memory (ABGR), w x h
int SDL_SetTextureBlendMode(SDL_Texture* t, SDL_BlendMode mode);
int SDL_GetTextureBlendMode(SDL_Texture* t, SDL_BlendMode* mode);
int SDL_SetTextureColorMod(SDL_Texture* t, Uint8 r, Uint8 g, Uint8 b);
int SDL_GetTextureColorMod(SDL_Texture* t, Uint8* r, Uint8* g, Uint8* b);
int SDL_SetTextureAlphaMod(SDL_Texture* t, Uint8 a);
int SDL_GetTextureAlphaMod(SDL_Texture* t, Uint8* a);
int SDL_SetTextureScaleMode(SDL_Texture* t, SDL_ScaleMode mode);
int SDL_GetTextureScaleMode(SDL_Texture* t, SDL_ScaleMode* mode);
int SDL_SetTextureUserData(SDL_Texture* t, void* userdata);
void* SDL_GetTextureUserData(SDL_Texture* t);
int SDL_SetRenderTarget(SDL_Renderer* r, SDL_Texture* t);
SDL_Texture* SDL_GetRenderTarget(SDL_Renderer* r);

// Drawing
int SDL_SetRenderDrawColor(SDL_Renderer* r, Uint8 cr, Uint8 cg, Uint8 cb, Uint8 ca);
int SDL_GetRenderDrawColor(SDL_Renderer* r, Uint8* cr, Uint8* cg, Uint8* cb, Uint8* ca);
int SDL_SetRenderDrawBlendMode(SDL_Renderer* r, SDL_BlendMode mode);
int SDL_RenderClear(SDL_Renderer* r);
int SDL_RenderFlush(SDL_Renderer* r);
int SDL_RenderSetClipRect(SDL_Renderer* r, const SDL_Rect* rect);
bool SDL_RenderIsClipEnabled(SDL_Renderer* r);
void SDL_RenderGetClipRect(SDL_Renderer* r, SDL_Rect* rect);
bool SDL_IntersectRect(const SDL_Rect* a, const SDL_Rect* b, SDL_Rect* result);
int SDL_RenderFillRect(SDL_Renderer* r, const SDL_Rect* rect);
int SDL_RenderFillRectF(SDL_Renderer* r, const SDL_FRect* rect);
int SDL_RenderFillRects(SDL_Renderer* r, const SDL_Rect* rects, int count);
int SDL_RenderDrawRect(SDL_Renderer* r, const SDL_Rect* rect);
int SDL_RenderDrawRectF(SDL_Renderer* r, const SDL_FRect* rect);
int SDL_RenderSetViewport(SDL_Renderer* r, const SDL_Rect* rect);
void SDL_RenderGetViewport(SDL_Renderer* r, SDL_Rect* rect);
int SDL_RenderDrawLine(SDL_Renderer* r, int x1, int y1, int x2, int y2);
int SDL_RenderDrawLineF(SDL_Renderer* r, float x1, float y1, float x2, float y2);
int SDL_RenderDrawLinesF(SDL_Renderer* r, const SDL_FPoint* pts, int count);
int SDL_RenderDrawPoint(SDL_Renderer* r, int x, int y);
int SDL_RenderDrawPointF(SDL_Renderer* r, float x, float y);
int SDL_RenderCopy(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect* dst);
int SDL_RenderCopyF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect* dst);
int SDL_RenderCopyEx(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_Rect* dst,
                     double angleDeg, const SDL_Point* center, SDL_RendererFlip flip);
int SDL_RenderCopyExF(SDL_Renderer* r, SDL_Texture* t, const SDL_Rect* src, const SDL_FRect* dst,
                      double angleDeg, const SDL_FPoint* center, SDL_RendererFlip flip);
int SDL_RenderGeometry(SDL_Renderer* r, SDL_Texture* t, const SDL_Vertex* vertices, int num_vertices,
                       const int* indices, int num_indices);

// Window/Display/Misc stubs for PC shared code
inline SDL_Window* SDL_RenderGetWindow(SDL_Renderer*) { return nullptr; }
inline Uint32 SDL_GetWindowFlags(SDL_Window*) { return SDL_WINDOW_SHOWN; }
inline int SDL_SetWindowFullscreen(SDL_Window*, Uint32) { return 0; }
inline void SDL_SetWindowPosition(SDL_Window*, int, int) {}
inline void SDL_MaximizeWindow(SDL_Window*) {}
inline void SDL_SetWindowIcon(SDL_Window*, SDL_Surface*) {}
inline int SDL_GetWindowDisplayIndex(SDL_Window*) { return 0; }
inline int SDL_GetDesktopDisplayMode(int, SDL_DisplayMode* m) { if (m) *m = SDL_DisplayMode{}; return 0; }
inline int SDL_GetRendererOutputSize(SDL_Renderer*, int* w, int* h) { if (w) *w = 400; if (h) *h = 240; return 0; }
inline void SDL_RenderGetLogicalSize(SDL_Renderer*, int* w, int* h) { if (w) *w = 400; if (h) *h = 240; }
inline int SDL_RenderSetScale(SDL_Renderer*, float, float) { return 0; }
inline void SDL_RenderGetScale(SDL_Renderer*, float* x, float* y) { if (x) *x = 1.0f; if (y) *y = 1.0f; }
inline int SDL_RenderSetIntegerScale(SDL_Renderer*, SDL_bool) { return 0; }
inline SDL_bool SDL_RenderGetIntegerScale(SDL_Renderer*) { return SDL_FALSE; }
inline int SDL_RenderReadPixels(SDL_Renderer*, const SDL_Rect*, Uint32, void*, int) { return -1; }
inline int SDL_SaveBMP(SDL_Surface*, const char*) { return -1; }
inline int SDL_ShowSimpleMessageBox(Uint32, const char*, const char*, SDL_Window*) { return 0; }

// Input & Timer stubs
int SDL_PollEvent(SDL_Event* e);
const Uint8* SDL_GetKeyboardState(int* numkeys);
SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode key);
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode sc);
const char* SDL_GetScancodeName(SDL_Scancode sc);
int SDL_NumJoysticks();
SDL_GameController* SDL_GameControllerFromInstanceID(SDL_JoystickID id);
bool SDL_IsGameController(int);
SDL_GameController* SDL_GameControllerOpen(int);
void SDL_GameControllerClose(SDL_GameController*);
const char* SDL_GameControllerName(SDL_GameController*);
Sint16 SDL_GameControllerGetAxis(SDL_GameController*, int);
Uint8 SDL_GameControllerGetButton(SDL_GameController*, int);
Uint32 SDL_GetTicks();
Uint64 SDL_GetPerformanceCounter();
Uint64 SDL_GetPerformanceFrequency();

// Threads, locks, sound (sdl_rest.cpp)
struct SDL_mutex;
SDL_mutex* SDL_CreateMutex();
void SDL_DestroyMutex(SDL_mutex* m);
int SDL_LockMutex(SDL_mutex* m);
int SDL_UnlockMutex(SDL_mutex* m);
int SDL_TryLockMutex(SDL_mutex* m);       // 0 = taken
struct SDL_Thread;
typedef int (*SDL_ThreadFunction)(void*);
SDL_Thread* SDL_CreateThread(SDL_ThreadFunction fn, const char* name, void* data);
void SDL_WaitThread(SDL_Thread* t, int* status);
void SDL_Delay(Uint32 ms);

typedef int SDL_AudioDeviceID;
typedef Uint16 SDL_AudioFormat;
typedef void (*SDL_AudioCallback)(void* userdata, Uint8* stream, int len);
#define AUDIO_U8 0x0008
#define AUDIO_S16LSB 0x8010
struct SDL_AudioSpec { int freq = 0; SDL_AudioFormat format = 0; Uint8 channels = 0; Uint8 silence = 0; Uint16 samples = 0; Uint32 size = 0; SDL_AudioCallback callback = nullptr; void* userdata = nullptr; };
struct SDL_AudioCVT { int needed = 0; SDL_AudioFormat from = 0; int fromChannels = 0; Uint8* buf = nullptr; int len = 0, len_cvt = 0, len_mult = 1; };
SDL_AudioDeviceID SDL_OpenAudioDevice(const char* device, int capture, const SDL_AudioSpec* want, SDL_AudioSpec* have, int changes);
void SDL_PauseAudioDevice(SDL_AudioDeviceID dev, int pause);
void SDL_CloseAudioDevice(SDL_AudioDeviceID dev);
SDL_AudioSpec* SDL_LoadWAV(const char* file, SDL_AudioSpec* spec, Uint8** buf, Uint32* len);
void SDL_FreeWAV(Uint8* buf);
int SDL_BuildAudioCVT(SDL_AudioCVT* cvt, SDL_AudioFormat from, Uint8 fromChannels, int fromRate, SDL_AudioFormat to, Uint8 toChannels, int toRate);   // to s16 stereo only, the rate stays
int SDL_ConvertAudio(SDL_AudioCVT* cvt);

// What the machine did since the last call: into the queue SDL_PollEvent reads (n3ds.cpp)
void N3DS_PushEvent(const SDL_Event& e);
