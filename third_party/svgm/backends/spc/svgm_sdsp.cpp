/*
 * svgm_sdsp — SNES S-DSP backend (SVGM_CHIP_S_DSP 0x0010) on blargg's cycle-accurate SPC_DSP
 * (snes_spc 0.9.0, LGPL 2.1, as kept in bsnes). REFERENCE tier.
 *
 * Register map (reg16):
 *   0x0000-0x007F  S-DSP registers, as on the chip
 *   0x0100/0x0101  ARAM address latch, low / high byte
 *   0x0102         ARAM data: write ram[latch], latch++  (the SPC700's writes into sample memory;
 *                  a native SNES player stores them into ARAM itself)
 * MEM_DMA writes ARAM at an absolute address (the 64 KB image of the track).
 * The chip clock is 1024000 Hz (SPC700 clocks); the DSP makes one stereo sample every 32
 * clocks (32 kHz), resampled here to the player's rate.
 *
 * Built into libsvgm with SVGM_WITH_SDSP (SVGM_SDSP_BUILTIN), or as a module svgm_sdsp.dll.
 */
#include <cstring>
#include <new>
#include "../../libsvgm/include/svgm_backend.h"
#include "SPC_DSP.h"

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

// The DSP never runs ahead of the player: a render call produces exactly the native samples it
// needs (in runs of up to CHUNK), so register writes, which only arrive between render calls,
// land on the right 32 kHz sample. (Running ahead in fixed blocks applied every write of a block
// at once: KON writes made one voice at a time a fraction of a ms apart overwrote each other
// before the DSP polled KON, and only the last voice keyed on.)
enum { CHUNK = 256 };

struct State {
    SPC_DSP dsp;
    uint8_t ram[0x10000 + 0x100];   // + slack: the DSP may read a little past 0xFFFF
    SPC_DSP::sample_t buf[CHUNK * 2 + 64];   // slack: a full buffer makes SPC_DSP switch to its extra buffer
    uint32_t avail, rd;
    uint32_t need;                  // native samples this render call still needs
    uint16_t latch;
    uint64_t step, pos;             // native samples per output frame, 32.32
    int32_t prev_l, prev_r, cur_l, cur_r;

    State(uint32_t out_rate) : avail(0), rd(0), need(0), latch(0), pos(0), prev_l(0), prev_r(0), cur_l(0), cur_r(0) {
        std::memset(ram, 0, sizeof ram);
        dsp.init(ram, ram);          // echo lives in ARAM, as on the console
        dsp.reset();
        step = ((uint64_t)32000 << 32) / out_rate;
    }
    void pull(int32_t &l, int32_t &r) {
        if (rd == avail) {
            uint32_t m = need ? (need < CHUNK ? need : (uint32_t)CHUNK) : 1;
            dsp.set_output(buf, CHUNK * 2 + 64);
            dsp.run((int)m * 32);
            avail = (uint32_t)dsp.sample_count() / 2;
            if (avail > CHUNK + 32) avail = CHUNK + 32;
            rd = 0;
            need = need > avail ? need - avail : 0;
            if (!avail) { l = r = 0; return; }
        }
        l = buf[2 * rd]; r = buf[2 * rd + 1];
        rd++;
    }
};

size_t sd_size(const svgm_chip_desc_t *) { return sizeof(State); }

int sd_init(void *st, const svgm_chip_desc_t *, uint32_t out_rate, const svgm_bank_resolver *)
{
    new (st) State(out_rate);
    return 0;
}

void sd_reset(void *st)
{
    State *s = static_cast<State *>(st);
    std::memset(s->ram, 0, sizeof s->ram);
    s->dsp.reset();
    s->avail = s->rd = s->need = 0;
    s->latch = 0;
    s->pos = 0;
    s->prev_l = s->prev_r = s->cur_l = s->cur_r = 0;
}

void sd_write(void *st, uint16_t reg, uint8_t val)
{
    State *s = static_cast<State *>(st);
    if (reg < 0x80) s->dsp.write(reg, val);
    else if (reg == 0x100) s->latch = (uint16_t)((s->latch & 0xFF00) | val);
    else if (reg == 0x101) s->latch = (uint16_t)((s->latch & 0x00FF) | (val << 8));
    else if (reg == 0x102) s->ram[s->latch++] = val;
}

void sd_mem(void *st, uint32_t dst, const uint8_t *src, uint32_t len)
{
    State *s = static_cast<State *>(st);
    for (uint32_t i = 0; i < len; i++) s->ram[(dst + i) & 0xFFFF] = src[i];
}

void sd_render(void *st, int32_t *lr, uint32_t frames)
{
    State *s = static_cast<State *>(st);
    {   /* native samples consumed by these frames, minus what is already produced */
        uint64_t total = (s->pos + s->step * frames) >> 32;
        uint32_t have = s->avail - s->rd;
        s->need = total > have ? (uint32_t)(total - have) : 0;
    }
    for (uint32_t i = 0; i < frames; i++) {
        uint64_t end = s->pos + s->step;
        uint32_t n = (uint32_t)(end >> 32);
        while (n--) {                         // 32 kHz is below every output rate: interpolate
            s->prev_l = s->cur_l; s->prev_r = s->cur_r;
            s->pull(s->cur_l, s->cur_r);
        }
        int64_t fr = (int64_t)((end >> 16) & 0xFFFF);
        lr[2 * i]     += s->prev_l + (int32_t)(((int64_t)(s->cur_l - s->prev_l) * fr) >> 16);
        lr[2 * i + 1] += s->prev_r + (int32_t)(((int64_t)(s->cur_r - s->prev_r) * fr) >> 16);
        s->pos = end & 0xFFFFFFFFull;
    }
}

void sd_destroy(void *st) { static_cast<State *>(st)->~State(); }

uint32_t sd_channels(const svgm_chip_desc_t *) { return 8; }
void sd_set_mute(void *st, uint32_t mask) { static_cast<State *>(st)->dsp.mute_voices((int)(mask & 0xFF)); }

const svgm_chip_ops ops_sdsp = { 0x0010, "S-DSP (blargg SPC_DSP, accurate)", sd_size, sd_init, sd_reset, sd_write,
                                 sd_mem, sd_render, nullptr, sd_destroy, SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT,
                                 sd_channels, sd_set_mute };
const svgm_chip_ops *const list[] = { &ops_sdsp };

} // namespace

extern "C" const svgm_chip_ops *const *svgm_sdsp_list(uint32_t *count)
{
    *count = 1;
    return list;
}

#ifndef SVGM_SDSP_BUILTIN
EXPORT int svgm_backends_entry(uint32_t host_abi, const svgm_chip_ops *const **out, uint32_t *count)
{
    if (host_abi != SVGM_BACKEND_ABI) return 1;
    *out = list;
    *count = 1;
    return 0;
}
#endif
