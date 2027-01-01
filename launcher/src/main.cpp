#include "dos.h"

// Rusty '94 for PC: a computer of 1994 that starts, installs the game, sets it up and runs it. The machine is in machine.h, its start
// in boot.h, the programs in install.h, setup.h and dos.h. The game itself is a program of its own and knows nothing of this one.
int main(int, char**) {
    SDL_SetMainReady();
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0 && SDL_Init(SDL_INIT_VIDEO) != 0) return 1;
    std::error_code ec;
    if (!std::filesystem::exists("assets", ec)) if (char* b = SDL_GetBasePath()) { std::filesystem::current_path(b, ec); SDL_free(b); }
    if (!std::filesystem::exists("assets/launcher", ec)) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Rusty '94", "The folder \"assets\" was not found beside this program.", nullptr); return 1; }
    Pc p;
    p.readFiles();
    p.m.noise.on = p.set("noises") != 0; p.m.noise.keys = p.set("keys") != 0;
    if (!p.m.open("Rusty '94", p.set("full") != 0)) return 1;
    p.prepareSound();
    p.m.each = [&p](float dt) { p.tick(dt); };
    try { Dos(p).run(); } catch (const Quit&) {}
    p.m.each = nullptr;
    p.sound().shutdown();
    p.m.close();
    SDL_Quit();
    return 0;
}
