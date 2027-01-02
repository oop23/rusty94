// PS Vita: vitasdk with its SDL2 (vitagxm)
#include "../common/sdl2.inl"
#include "../common/one_screen.inl"
#include "pak.h"
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/power.h>
#include <malloc.h>
#include <atomic>

// 192 MB for the program and 1 MB for the stack of the first thread
extern "C" {
unsigned int _newlib_heap_size_user = 192 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1024 * 1024;
}

namespace platform {
static std::atomic<uint64_t> gWorkUs{0};      // of the game and of the sound together

const Traits& traits() {
    static const Traits t = [] {
        Traits a;
        a.keyboard = false;
        a.window = false;
        planesInPlace = true;
        a.mapTap = true;
        a.keepsAllArt = false;
        a.writesBehind = true;
        a.readsPicture = false;
        // SDL_RenderPresent only queues the picture (three buffers), so the time between two of them jitters by some ms while the
        // screen still shows each for exactly one refresh
        a.steadyFrames = true;
        a.cores = "ym2608=fmgen dmg=direct";       // the exact ones are too heavy here
        a.coresChoice = false;
        a.logoFilm = true;
        a.windowFlags = SDL_WINDOW_SHOWN;
        a.windowW = 960; a.windowH = 544;
        a.dataFolder = "app0:assets";
        a.saveFolder = "ux0:data/RustyWesternReboot/";
        return a;
    }();
    return t;
}
void start() {
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceIoMkdir("ux0:data", 0777);
    sceIoMkdir("ux0:data/RustyWesternReboot", 0777);
    vitaPakInit("app0:assets.pak");
}
bool enterDataFolder() { return true; }
bool prepareData(SDL_Renderer*, SDL_Window*) { return true; }
void usage(double& cpuSec, float& ramMb) {
    cpuSec = (double)gWorkUs.load(std::memory_order_relaxed) * 1e-6;
    struct mallinfo mi = mallinfo();
    ramMb = (float)((double)mi.uordblks / 1048576.0);
}
void worked(double seconds) { gWorkUs.fetch_add((uint64_t)(seconds * 1e6), std::memory_order_relaxed); }
bool ownTouch(const SDL_Event& e) { return e.type == SDL_FINGERDOWN && e.tfinger.touchId == SDL_GetTouchDevice(0); }   // the panel on the back lies under the fingers that hold the machine

// The game has the first core for itself, the sound the second, reading ahead the third
void ownThread(Work w) {
    sceKernelChangeThreadCpuAffinityMask(0, w == Work::SOUND ? SCE_KERNEL_CPU_MASK_USER_1 : SCE_KERNEL_CPU_MASK_USER_2);
    sceKernelChangeThreadPriority(0, w == Work::SOUND ? 64 : 110);
}

std::FILE* pipeTo(const char*) { return nullptr; }
void pipeEnd(std::FILE*) {}
int finish(int code) {
    vitaPakShutdown();
    sceKernelExitProcess(code);
    return code;
}
}
