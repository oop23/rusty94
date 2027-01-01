#pragma once
// Sound cores of UltimaChip R to choose from. One file of this folder = one core; every build takes them all (README.md here).
// libsvgm (third_party/svgm) stays as its authors made it: our cores are added through its own door, svgm_register_backend.
#include <string>
#include <vector>
extern "C" {
#include "svgm.h"
#include "svgm_backend.h"
}

namespace cores {
struct Core {
    const char* chip;             // "ym2608", "dmg", "sdsp"
    std::string name;             // "fmgen": how it is asked for
    const svgm_chip_ops* ops;
};

// The last line of a core's file:  static cores::Add me("ym2608", "fmgen", &ops);
struct Add { Add(const char* chip, const char* name, const svgm_chip_ops* ops); };

std::vector<Core> all();                 // those of this folder, then the ones inside libsvgm (ymfm, libvgm, blargg)

// "ym2608=fmgen dmg=direct": from the next tune on. A chip that is not named is played by libsvgm's own first choice.
// false, and nothing changed, when a name is unknown. Call it from the thread that makes the players, or under its lock.
bool use(const std::string& wanted);
std::string used();                      // the same way of writing, every chip named

extern std::string data;                 // folder with the rhythm samples of the YM2608 (2608_*.WAV), with a slash at its end
}
