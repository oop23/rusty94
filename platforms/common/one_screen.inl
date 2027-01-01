// Answers for a machine with one screen.
#include "platform.h"

namespace platform {
void upper(SDL_Renderer*, float, float, float, float, SDL_Texture*) {}
void panel(SDL_Renderer*) {}
void screensDone(SDL_Renderer*) {}
SDL_Texture* smallTarget(SDL_Renderer*, int, int) { return nullptr; }
bool panelTouch(const SDL_Event&, int&, int&) { return false; }
}
