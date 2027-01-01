// Game Boy APU: the same MAME core as in libsvgm, but asked for its sound at the output rate and in whole blocks.
// libsvgm runs it at the chip's own rate and one sample at a time, which costs a slow machine several times more.
#include "cores.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
extern "C" {
#include "../third_party/svgm/third_party/libvgm/stdtype.h"
#include "../third_party/svgm/third_party/libvgm/emu/EmuStructs.h"
#include "../third_party/svgm/third_party/libvgm/emu/cores/gb_mame.h"
}

namespace {
constexpr uint32_t kBlock = 256;
constexpr int kLevel = 169;                            // of 256: as in libsvgm (the level of libgme)
struct Dmg {
    DEV_INFO dev;
    DEVFUNC_WRITE_A8D8 poke;
    DEVFUNC_OPTMASK hush;
    uint32_t mask;
    DEV_SMPL l[kBlock], r[kBlock];
};
Dmg* of(void* st) { return static_cast<Dmg*>(st); }
void* function(uint8_t type, uint8_t how) {
    for (const DEVDEF_RWFUNC* f = devDef_GB_MAME.rwFuncs; f && f->funcPtr; ++f) if (f->funcType == type && f->rwType == how) return f->funcPtr;
    return nullptr;
}

size_t size(const svgm_chip_desc_t*) { return sizeof(Dmg); }
int init(void* st, const svgm_chip_desc_t* d, uint32_t rate, const svgm_bank_resolver*) {
    Dmg* s = of(st);
    DEV_GEN_CFG cfg;
    std::memset(&cfg, 0, sizeof cfg);
    cfg.clock = d->clock_hz ? d->clock_hz : 4194304;
    cfg.srMode = DEVRI_SRMODE_CUSTOM;
    cfg.smplRate = rate;
    cfg.flags = (UINT8)(d->rev_flags & 1);             // 1: Game Boy Color
    if (devDef_GB_MAME.Start(&cfg, &s->dev) != 0) return -1;
    s->dev.devDef = &devDef_GB_MAME;
    s->poke = (DEVFUNC_WRITE_A8D8)function(RWF_REGISTER | RWF_WRITE, DEVRW_A8D8);
    s->hush = (DEVFUNC_OPTMASK)function(RWF_CHN_MUTE | RWF_WRITE, DEVRW_ALL);
    if (devDef_GB_MAME.Reset) devDef_GB_MAME.Reset(s->dev.dataPtr);
    return s->poke && s->dev.sampleRate == rate ? 0 : -1;
}
void reset(void* st) { if (devDef_GB_MAME.Reset) devDef_GB_MAME.Reset(of(st)->dev.dataPtr); if (of(st)->hush) of(st)->hush(of(st)->dev.dataPtr, of(st)->mask); }
void write(void* st, uint16_t reg, uint8_t v) { if (reg >= 0x10 && reg <= 0x3F) of(st)->poke(of(st)->dev.dataPtr, (UINT8)(reg - 0x10), v); }
void render(void* st, int32_t* lr, uint32_t frames) {
    Dmg* s = of(st);
    while (frames) {
        const uint32_t n = std::min(frames, kBlock);
        DEV_SMPL* out[2] = { s->l, s->r };
        std::memset(s->l, 0, n * sizeof(DEV_SMPL)); std::memset(s->r, 0, n * sizeof(DEV_SMPL));
        devDef_GB_MAME.Update(s->dev.dataPtr, n, out);
        for (uint32_t i = 0; i < n; ++i) { lr[2 * i] += (s->l[i] * kLevel) >> 8; lr[2 * i + 1] += (s->r[i] * kLevel) >> 8; }
        lr += 2 * n; frames -= n;
    }
}
void destroy(void* st) { Dmg* s = of(st); if (devDef_GB_MAME.Stop && s->dev.dataPtr) devDef_GB_MAME.Stop(s->dev.dataPtr); std::free(s->dev.linkDevs); s->dev.dataPtr = nullptr; }
uint32_t voices(const svgm_chip_desc_t*) { return 4; }
void mute(void* st, uint32_t mask) { of(st)->mask = mask; if (of(st)->hush) of(st)->hush(of(st)->dev.dataPtr, mask); }

const svgm_chip_ops ops = { 0x0011, "Game Boy APU (direct, MAME)", size, init, reset, write, nullptr, render, nullptr, destroy, SVGM_TIER_LIGHT, voices, mute };
cores::Add me("dmg", "direct", &ops);
}
