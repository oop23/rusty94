// What Windows, Linux and Android have in common.
#include "sdl2.inl"
#include "plain_pad.inl"

namespace platform {
bool ownTouch(const SDL_Event&) { return true; }
void ownThread(Work) {}
void worked(double) {}
int finish(int code) { return code; }
#ifdef _WIN32
std::FILE* pipeTo(const char* command) { return _popen(command, "wb"); }
void pipeEnd(std::FILE* f) { _pclose(f); }
#else
std::FILE* pipeTo(const char* command) { return popen(command, "w"); }
void pipeEnd(std::FILE* f) { pclose(f); }
#endif
}
