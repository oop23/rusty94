// A browser (Emscripten). The page (web.js) fetches the data, mounts the saves (/save, kept in the browser) and only then calls main.
#include "../common/desktop.inl"
#include "../common/one_screen.inl"
#include <emscripten.h>
#include <emscripten/heap.h>

EM_JS(int, pageWide, (), { return Math.max(1, Math.round(innerWidth * Math.min(devicePixelRatio || 1, 2))); });
EM_JS(int, pageTall, (), { return Math.max(1, Math.round(innerHeight * Math.min(devicePixelRatio || 1, 2))); });
EM_JS(int, fingersOnly, (), { return matchMedia('(pointer: coarse)').matches && navigator.maxTouchPoints > 0 ? 1 : 0; });
EM_JS(int, songHere, (const char* path), { return window.rustySong ? window.rustySong(UTF8ToString(path)) : -1; });
EM_JS(void, pageEnd, (), { if (window.rustyEnd) window.rustyEnd(); });

namespace platform {
const Traits& traits() {
    static const Traits t = [] {
        Traits a;
        a.touch = fingersOnly() != 0;
        a.keyboard = !a.touch;
        a.pageKeys = true;
        a.keepsAllArt = !a.touch;
        a.window = false;             // the page has the size and the full screen
        a.threads = false;            // they would need headers many servers do not send
        a.soundBlock = 2048;
        a.windowW = pageWide(); a.windowH = pageTall();
        a.saveFolder = "/save/";
        a.fetched = songHere;         // the long CD songs come when they are to be played
        a.firstMusic = 2;             // the player may still change to CD or PC-98
        return a;
    }();
    return t;
}
void start() {
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_ASYNCIFY, "0");
    SDL_SetHint(SDL_HINT_RENDER_VSYNC, "0");                  // the browser waits for the screen; SDL would wait a second time, turning on the spot
}
bool enterDataFolder() { return true; }
bool prepareData(SDL_Renderer*, SDL_Window*) { return true; }
void usage(double& cpuSec, float& ramMb) { cpuSec = 0.0; ramMb = (float)((double)emscripten_get_heap_size() / 1048576.0); }

// The browser calls a picture at a time, and main never comes back from here (its variables stay where they are).
static std::function<bool()> picture;
void run(const std::function<bool()>& frame) {
    picture = frame;
    emscripten_set_main_loop([] {
        if (SDL_Window* w = SDL_GetWindowFromID(1)) {
            int ww = 0, wh = 0; SDL_GetWindowSize(w, &ww, &wh);
            if (const int pw = pageWide(), ph = pageTall(); pw != ww || ph != wh) SDL_SetWindowSize(w, pw, ph);
        }
        if (!picture()) { emscripten_cancel_main_loop(); pageEnd(); }
    }, 0, 1);
}
}
