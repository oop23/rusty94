#pragma once
#include <SDL.h>
#include <atomic>

// The size of the window is the player's: a maximized or full-screen one is never made smaller by the game. F11 is noted as it is pressed
// (the event filter of main.cpp) and served by the main loop and by the loading picture alike, so a key pressed while the game
// reads its files does not wait, and a second, impatient press does not undo the first.
namespace winsize {
inline std::atomic<int> asked{ 0 };                        // F11 pressed and not served yet
enum Big { WINDOW = 0, MAXIMIZED = 1, FULL = 2, HIDDEN = -1 };

inline int now(SDL_Window* w) {
    if (!w) return HIDDEN;
    const Uint32 f = SDL_GetWindowFlags(w);
    if (f & SDL_WINDOW_MINIMIZED) return HIDDEN;           // its size says nothing now
    return f & SDL_WINDOW_FULLSCREEN ? FULL : f & SDL_WINDOW_MAXIMIZED ? MAXIMIZED : WINDOW;
}
inline void toggleFull(SDL_Window* w) { if (w) SDL_SetWindowFullscreen(w, (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP); }
inline void serve(SDL_Window* w) { if (asked.exchange(0) & 1) toggleFull(w); }
}
