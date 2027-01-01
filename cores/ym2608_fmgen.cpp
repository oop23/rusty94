// YM2608 by fmgen (cisco), the core that plays the PC-98 songs too: made right at the output rate, whole numbers only.
// Far lighter than ymfm, which makes every sample of the chip at 55.5 kHz first. For the PS Vita, the New 3DS and other slow machines.
// The levels are those of ymfm, measured on all the tunes (tools/cores_test.cpp).
#include "cores.h"
#include <cstring>
#include <new>
#include "../third_party/pmdmini/src/fmgen/opna.h"

namespace {
struct Opna {
    FM::OPNA chip;
    Opna(uint32_t clock, uint32_t rate) {
        chip.Init(clock ? clock : 7987200u, rate, false, cores::data.c_str());
        chip.SetUnipolarPSG(true);                     // as on the chip; the PC-98 songs keep fmgen's own way
        levels();
    }
    void levels() { chip.SetVolumeFM(-12); chip.SetVolumePSG(-5); chip.SetVolumeRhythmTotal(-12); chip.SetVolumeADPCM(-12); }
};
Opna* of(void* st) { return static_cast<Opna*>(st); }

size_t size(const svgm_chip_desc_t*) { return sizeof(Opna); }
int init(void* st, const svgm_chip_desc_t* d, uint32_t rate, const svgm_bank_resolver*) { new (st) Opna(d->clock_hz, rate); return 0; }
void reset(void* st) { of(st)->chip.Reset(); of(st)->levels(); }
void write(void* st, uint16_t reg, uint8_t v) { of(st)->chip.SetReg(reg, v); }
void memory(void* st, uint32_t to, const uint8_t* src, uint32_t len) {
    if (to & 0x80000000u) return;                      // the rhythm ROM: fmgen has its samples from files
    if (uint8_t* ram = of(st)->chip.GetADPCMBuffer()) for (uint32_t i = 0; i < len; ++i) ram[(to + i) & 0x3FFFFu] = src[i];
}
void render(void* st, int32_t* lr, uint32_t frames) {
    static_assert(sizeof(FM::Sample) == 4, "fmgen has to add into 32-bit sums");
    of(st)->chip.Mix(reinterpret_cast<FM::Sample*>(lr), (int)frames);
}
void skip(void* st, uint32_t frames) {
    int32_t none[128];
    while (frames) { const uint32_t n = frames > 64 ? 64 : frames; std::memset(none, 0, sizeof none); render(st, none, n); frames -= n; }
}
void destroy(void* st) { of(st)->~Opna(); }
uint32_t voices(const svgm_chip_desc_t*) { return 16; }
void mute(void* st, uint32_t mask) { of(st)->chip.SetChannelMask(mask & 0x3F); }

const svgm_chip_ops ops = { 0x0004, "YM2608 OPNA (fmgen)", size, init, reset, write, memory, render, skip, destroy, SVGM_TIER_LIGHT, voices, mute };
cores::Add me("ym2608", "fmgen", &ops);
}
