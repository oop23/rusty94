// The rest of SDL2 the game asks for: the pad and the glass as events, threads, locks and the sound, all on libctru.
#include "sdl_c2d_shim.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>

// ---- the pad (the Circle Pad is its stick), the glass ----------------------------------------------------------------
namespace {
std::deque<SDL_Event> queue;
SDL_GameController pad;
u32 heldKeys = 0;
circlePosition stick{};
bool touched = false, padTold = false;
touchPosition lastTouch{};

struct Key { u32 key; int button; };
// By the letters printed on them (A, the right one, says yes here); buttons.cpp gives every deed its button.
const Key kKeys[] = {
    { KEY_A, SDL_CONTROLLER_BUTTON_A }, { KEY_B, SDL_CONTROLLER_BUTTON_B }, { KEY_X, SDL_CONTROLLER_BUTTON_X }, { KEY_Y, SDL_CONTROLLER_BUTTON_Y },
    { KEY_SELECT, SDL_CONTROLLER_BUTTON_BACK }, { KEY_START, SDL_CONTROLLER_BUTTON_START },
    { KEY_L, SDL_CONTROLLER_BUTTON_LEFTSHOULDER }, { KEY_R, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
    { KEY_ZL, SDL_CONTROLLER_BUTTON_LEFTSTICK }, { KEY_ZR, SDL_CONTROLLER_BUTTON_RIGHTSTICK },
    { KEY_DUP, SDL_CONTROLLER_BUTTON_DPAD_UP }, { KEY_DDOWN, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
    { KEY_DLEFT, SDL_CONTROLLER_BUTTON_DPAD_LEFT }, { KEY_DRIGHT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
};
Sint16 axis(int v) { return (Sint16)std::clamp(v * 210, -32767, 32767); }   // about 156 at the rim

void scan() {
    if (!padTold) {
        padTold = true;
        SDL_Event e{}; e.type = SDL_CONTROLLERDEVICEADDED; e.cdevice.type = e.type; e.cdevice.which = 0; queue.push_back(e);
    }
    hidScanInput();
    const u32 now = hidKeysHeld(), down = hidKeysDown(), up = hidKeysUp();
    heldKeys = now;
    for (const Key& k : kKeys) {
        if (!((down | up) & k.key)) continue;
        SDL_Event e{};
        e.type = down & k.key ? SDL_CONTROLLERBUTTONDOWN : SDL_CONTROLLERBUTTONUP;
        e.cbutton.type = e.type; e.cbutton.which = 0; e.cbutton.button = (Uint8)k.button;
        queue.push_back(e);
    }
    circlePosition c{};
    hidCircleRead(&c);
    for (int a = 0; a < 2; ++a) {
        const int v = a ? -c.dy : c.dx, was = a ? -stick.dy : stick.dx;
        if (std::abs(v - was) < 6 && !(std::abs(v) < 20 && std::abs(was) >= 20)) continue;
        SDL_Event e{};
        e.type = SDL_CONTROLLERAXISMOTION; e.caxis.type = e.type; e.caxis.which = 0; e.caxis.axis = (Uint8)a; e.caxis.value = axis(v);
        queue.push_back(e);
        if (a) stick.dy = c.dy; else stick.dx = c.dx;
    }
    const bool t = now & KEY_TOUCH;
    if (t) hidTouchRead(&lastTouch);
    if (t != touched) {
        SDL_Event e{};
        e.type = t ? SDL_FINGERDOWN : SDL_FINGERUP; e.tfinger.type = e.type; e.tfinger.touchId = 0; e.tfinger.fingerId = 0;
        e.tfinger.x = lastTouch.px / 320.0f; e.tfinger.y = lastTouch.py / 240.0f;
        queue.push_back(e);
        touched = t;
    }
}
bool polling = false;
}
void N3DS_PushEvent(const SDL_Event& e) { queue.push_back(e); }

int SDL_PollEvent(SDL_Event* e) {
    if (!polling) { polling = true; scan(); }             // once a picture: the game reads until nothing is left
    if (queue.empty()) { polling = false; return 0; }
    *e = queue.front(); queue.pop_front();
    return 1;
}
const Uint8* SDL_GetKeyboardState(int*) { static Uint8 none[SDL_NUM_SCANCODES] = {}; return none; }
SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode) { return SDL_SCANCODE_UNKNOWN; }
SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode) { return SDLK_UNKNOWN; }
const char* SDL_GetScancodeName(SDL_Scancode) { return ""; }
int SDL_NumJoysticks() { return 1; }
bool SDL_IsGameController(int) { return true; }
SDL_GameController* SDL_GameControllerOpen(int) { return &pad; }
SDL_GameController* SDL_GameControllerFromInstanceID(SDL_JoystickID) { return &pad; }
void SDL_GameControllerClose(SDL_GameController*) {}
const char* SDL_GameControllerName(SDL_GameController*) { return "Nintendo 3DS"; }
Sint16 SDL_GameControllerGetAxis(SDL_GameController*, int a) {
    if (a == SDL_CONTROLLER_AXIS_RIGHTY) {   // the small C stick of the New 3DS; hidScanInput keeps it fresh, 0 on the old one
        // It does not move: it feels how hard it is pushed, and that is never the same twice. So a light push counts as the whole way
        // at once, and only when the finger has really gone it is over.
        circlePosition c{}; irrstCstickRead(&c);
        static int way = 0;
        const int up = c.dy, across = std::abs((int)c.dx);
        if (way && up * way < 10) way = 0;
        if (!way && std::abs(up) >= 24 && std::abs(up) * 2 > across) way = up > 0 ? 1 : -1;
        return (Sint16)(-way * 32767);
    }
    return a == SDL_CONTROLLER_AXIS_LEFTX ? axis(stick.dx) : a == SDL_CONTROLLER_AXIS_LEFTY ? axis(-stick.dy) : 0;
}
Uint8 SDL_GameControllerGetButton(SDL_GameController*, int b) {
    for (const Key& k : kKeys) if (k.button == b) return (heldKeys & k.key) != 0;
    return 0;
}

// ---- threads and locks -----------------------------------------------------------------------------------------------
struct SDL_mutex { RecursiveLock l; };
SDL_mutex* SDL_CreateMutex() { auto* m = new SDL_mutex; RecursiveLock_Init(&m->l); return m; }
void SDL_DestroyMutex(SDL_mutex* m) { delete m; }
int SDL_LockMutex(SDL_mutex* m) { if (m) RecursiveLock_Lock(&m->l); return 0; }
int SDL_UnlockMutex(SDL_mutex* m) { if (m) RecursiveLock_Unlock(&m->l); return 0; }
int SDL_TryLockMutex(SDL_mutex* m) { return !m || RecursiveLock_TryLock(&m->l) == 0 ? 0 : 1; }

struct SDL_Thread { Thread t = nullptr; SDL_ThreadFunction fn = nullptr; void* data = nullptr; int result = 0; };
SDL_Thread* SDL_CreateThread(SDL_ThreadFunction fn, const char*, void* data) {
    auto* t = new SDL_Thread;
    t->fn = fn; t->data = data;
    t->t = threadCreate([](void* a) { auto* t = (SDL_Thread*)a; t->result = t->fn(t->data); }, t, 64 * 1024, 0x31, -2, false);   // below the game: works while that waits
    if (!t->t) { delete t; return nullptr; }
    return t;
}
void SDL_WaitThread(SDL_Thread* t, int* status) {
    if (!t) return;
    threadJoin(t->t, U64_MAX); threadFree(t->t);
    if (status) *status = t->result;
    delete t;
}
void SDL_Delay(Uint32 ms) { svcSleepThread((s64)ms * 1000000); }

// ---- sound: one stereo channel of the DSP, three blocks taken in turn --------------------------------------------------
namespace {
constexpr int kBlocks = 3;
struct Sound {
    SDL_AudioSpec spec;
    int16_t* mem = nullptr;
    ndspWaveBuf wave[kBlocks];
    LightEvent wake;
    Thread thread = nullptr;
    std::atomic<bool> run{ false }, paused{ true };
};
Sound* sound = nullptr;
void soundThread(void* a) {
    auto* s = (Sound*)a;
    const int bytes = s->spec.samples * 4;
    while (s->run.load()) {
        bool queued = false;
        if (!s->paused.load()) for (int b = 0; b < kBlocks; ++b) {
            if (s->wave[b].status != NDSP_WBUF_DONE && s->wave[b].status != NDSP_WBUF_FREE) continue;
            int16_t* dst = s->mem + b * s->spec.samples * 2;
            s->spec.callback(s->spec.userdata, (Uint8*)dst, bytes);
            DSP_FlushDataCache(dst, bytes);
            ndspChnWaveBufAdd(0, &s->wave[b]);
            queued = true;
        }
        if (!queued) LightEvent_WaitTimeout(&s->wake, 8000000LL);
    }
}
}
SDL_AudioDeviceID SDL_OpenAudioDevice(const char*, int, const SDL_AudioSpec* want, SDL_AudioSpec* have, int) {
    if (sound || !want) return 0;
    Result rc = ndspInit();
    if (R_FAILED(rc)) {      // no DSP firmware dumped to the card: a stub is enough where the DSP is imitated (Azahar)
        alignas(4) static uint8_t stub[0x300] = {};
        std::memcpy(stub + 0x100, "DSP1", 4); stub[0x105] = 0x03;
        ndspUseComponent(stub, sizeof(stub), 0xFF, 0xFF);
        rc = ndspInit();
    }
    if (R_FAILED(rc)) return 0;
    auto* s = new Sound;
    s->spec = *want;
    s->mem = (int16_t*)linearAlloc((size_t)want->samples * 4 * kBlocks);
    if (!s->mem) { ndspExit(); delete s; return 0; }
    std::memset(s->mem, 0, (size_t)want->samples * 4 * kBlocks);
    for (int b = 0; b < kBlocks; ++b) {
        std::memset(&s->wave[b], 0, sizeof(ndspWaveBuf));
        s->wave[b].data_vaddr = s->mem + b * want->samples * 2;
        s->wave[b].nsamples = want->samples;
        s->wave[b].status = NDSP_WBUF_DONE;
    }
    LightEvent_Init(&s->wake, RESET_ONESHOT);
    ndspSetMasterVol(1.0f);
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, (float)want->freq);
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float vol[12] = { 1.0f, 1.0f };
    ndspChnSetMix(0, vol);
    ndspSetCallback([](void* a) { LightEvent_Signal(&((Sound*)a)->wake); }, s);
    s->run.store(true);
    s->thread = threadCreate(soundThread, s, 64 * 1024, 0x18, 2, false);         // the third core is the program's own on a New 3DS
    if (!s->thread) { APT_SetAppCpuTimeLimit(80); s->thread = threadCreate(soundThread, s, 64 * 1024, 0x18, 1, false); }
    if (!s->thread) s->thread = threadCreate(soundThread, s, 64 * 1024, 0x18, -2, false);
    sound = s;
    if (have) *have = *want;
    return 1;
}
void SDL_PauseAudioDevice(SDL_AudioDeviceID, int pause) { if (sound) { sound->paused.store(pause != 0); LightEvent_Signal(&sound->wake); } }
void SDL_CloseAudioDevice(SDL_AudioDeviceID) {
    if (!sound) return;
    sound->run.store(false);
    LightEvent_Signal(&sound->wake);
    if (sound->thread) { threadJoin(sound->thread, U64_MAX); threadFree(sound->thread); }
    ndspSetCallback(nullptr, nullptr);
    ndspChnWaveBufClear(0);
    ndspExit();
    linearFree(sound->mem);
    delete sound; sound = nullptr;
}

SDL_AudioSpec* SDL_LoadWAV(const char* file, SDL_AudioSpec* spec, Uint8** buf, Uint32* len) {
    std::FILE* f = std::fopen(file, "rb");
    if (!f) return nullptr;
    uint8_t h[12];
    bool pcm = false;
    uint8_t* data = nullptr;
    uint32_t size = 0;
    if (std::fread(h, 1, 12, f) == 12 && !std::memcmp(h, "RIFF", 4) && !std::memcmp(h + 8, "WAVE", 4)) while (std::fread(h, 1, 8, f) == 8) {
        uint32_t n; std::memcpy(&n, h + 4, 4);
        if (!std::memcmp(h, "fmt ", 4) && n >= 16) {
            uint8_t w[16];
            if (std::fread(w, 1, 16, f) != 16) break;
            uint16_t tag, ch, bits; uint32_t rate;
            std::memcpy(&tag, w, 2); std::memcpy(&ch, w + 2, 2); std::memcpy(&rate, w + 4, 4); std::memcpy(&bits, w + 14, 2);
            pcm = (tag == 1 || tag == 0xFFFE) && (bits == 8 || bits == 16) && (ch == 1 || ch == 2);
            spec->freq = (int)rate; spec->channels = (Uint8)ch; spec->format = bits == 16 ? AUDIO_S16LSB : AUDIO_U8;
            std::fseek(f, (long)(n - 16 + (n & 1)), SEEK_CUR);
        } else if (!std::memcmp(h, "data", 4)) {
            const long at = std::ftell(f);
            std::fseek(f, 0, SEEK_END);
            size = std::min(n, (uint32_t)(std::ftell(f) - at));
            std::fseek(f, at, SEEK_SET);
            if (pcm && size && (data = (uint8_t*)std::malloc(size)) != nullptr) size = (uint32_t)std::fread(data, 1, size, f);
            break;
        } else std::fseek(f, (long)(n + (n & 1)), SEEK_CUR);
    }
    std::fclose(f);
    if (!data) return nullptr;
    *buf = data; *len = size;
    return spec;
}
void SDL_FreeWAV(Uint8* buf) { std::free(buf); }
int SDL_BuildAudioCVT(SDL_AudioCVT* c, SDL_AudioFormat from, Uint8 ch, int, SDL_AudioFormat, Uint8, int) {
    *c = SDL_AudioCVT{};
    c->from = from; c->fromChannels = ch;
    c->needed = from != AUDIO_S16LSB || ch != 2;
    c->len_mult = (from == AUDIO_U8 ? 2 : 1) * (ch == 1 ? 2 : 1);
    return c->needed;
}
int SDL_ConvertAudio(SDL_AudioCVT* c) {
    const int n = c->len / ((c->from == AUDIO_U8 ? 1 : 2) * c->fromChannels);
    auto* out = (int16_t*)c->buf;
    for (int i = n; i-- > 0;) {                           // from the end: the result lies in the same memory and is never shorter
        int16_t v[2];
        for (int k = 0; k < 2; ++k) {
            const int at = i * c->fromChannels + (c->fromChannels == 2 ? k : 0);
            if (c->from == AUDIO_U8) v[k] = (int16_t)((c->buf[at] - 128) << 8); else std::memcpy(&v[k], c->buf + at * 2, 2);
        }
        out[i * 2] = v[0]; out[i * 2 + 1] = v[1];
    }
    c->len_cvt = n * 4;
    return 0;
}
