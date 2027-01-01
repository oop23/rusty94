// Answers for a machine whose buttons are its own: there is nothing to find out or to choose.
#include "platform.h"

namespace platform {
void padSeen(SDL_GameController*) {}
const char* padStyle(int) { return nullptr; }
void choosePadStyle(int) {}
}
