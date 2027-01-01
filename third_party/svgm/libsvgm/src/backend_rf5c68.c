/*
 * Ricoh RF5C68 / RF5C164 PCM (FM Towns, Mega CD) — SVGM_CHIP_RF5C68.
 * 8 channels, 64 KB wave RAM, 8-bit sign-magnitude samples, 0xFF = loop marker.
 * Native rate = clock / 384, linearly resampled. Integer only.
 *
 * Register map (reg16):
 *   0x00 ENV  0x01 PAN (low nibble L, high nibble R)  0x02/0x03 FD step (5.11)
 *   0x04/0x05 LS loop start  0x06 ST start (addr = ST << 8)
 *   0x07 CTRL: bit7 chip on; bit6 = 1: select channel (bits 2-0), = 0: RAM bank (bits 3-0)
 *   0x08 channel on/off (bit n = 0: channel n plays)
 *   0x1000-0x1FFF: write into the selected 4 KB RAM bank window
 * MEM_DMA (mem_write) writes RAM at an absolute address.
 */
#include <string.h>
#include "../include/svgm_backend.h"

typedef struct {
    uint8_t env, pan, start, on;
    uint16_t step, loopst;
    uint32_t addr;   /* 16.11 */
} rf_ch;

typedef struct {
    uint8_t ram[0x10000];
    rf_ch ch[8];
    uint8_t enable, cbank, wbank, onmask;
    uint32_t mute;        /* voice mute mask (output only) */
    uint32_t step_q16;    /* native samples per output frame */
    uint32_t frac;
    int32_t prev_l, prev_r, cur_l, cur_r;
} rf_state;

static size_t rf_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(rf_state); }

static void rf_reset(void *st)
{
    rf_state *s = (rf_state *)st;
    uint32_t step = s->step_q16;
    memset(s, 0, sizeof(*s));
    s->step_q16 = step;
    s->onmask = 0xFF;
}

static int rf_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b)
{
    rf_state *s = (rf_state *)st;
    uint32_t clk = d->clock_hz ? d->clock_hz : 12500000u;
    (void)b;
    s->step_q16 = (uint32_t)((((uint64_t)clk << 16) / 384u) / out_rate);
    rf_reset(st);
    return 0;
}

static void rf_write(void *st, uint16_t reg, uint8_t val)
{
    rf_state *s = (rf_state *)st;
    rf_ch *c = &s->ch[s->cbank];
    if (reg >= 0x1000 && reg < 0x2000) {
        s->ram[((uint32_t)s->wbank << 12) | (reg & 0x0FFF)] = val;
        return;
    }
    switch (reg) {
    case 0x00: c->env = val; break;
    case 0x01: c->pan = val; break;
    case 0x02: c->step = (uint16_t)((c->step & 0xFF00) | val); break;
    case 0x03: c->step = (uint16_t)((c->step & 0x00FF) | (val << 8)); break;
    case 0x04: c->loopst = (uint16_t)((c->loopst & 0xFF00) | val); break;
    case 0x05: c->loopst = (uint16_t)((c->loopst & 0x00FF) | (val << 8)); break;
    case 0x06:   /* ST: an OFF channel is parked on the new start at once (MAME / libvgm) */
        c->start = val;
        if (!c->on) c->addr = (uint32_t)val << (8 + 11);
        break;
    case 0x07:
        s->enable = (val >> 7) & 1;
        if (val & 0x40) s->cbank = val & 7;
        else s->wbank = val & 15;
        break;
    case 0x08:   /* bit n = 0: channel n plays; every write parks each OFF channel on its start address */
        for (int i = 0; i < 8; i++) {
            s->ch[i].on = (uint8_t)!(val & (1 << i));
            if (!s->ch[i].on) s->ch[i].addr = (uint32_t)s->ch[i].start << (8 + 11);
        }
        s->onmask = val;
        break;
    default: break;
    }
}

static void rf_mem(void *st, uint32_t dst, const uint8_t *src, uint32_t len)
{
    rf_state *s = (rf_state *)st;
    for (uint32_t i = 0; i < len; i++) s->ram[(dst + i) & 0xFFFF] = src[i];
}

/* one native-rate step; returns the summed output (no clamp: 8 full channels exceed 16 bits,
   the real mixer DAC and libvgm keep the headroom, the SVGM mixer scales it) */
static void native_step(rf_state *s, int32_t *pl, int32_t *pr)
{
    int32_t l = 0, r = 0;
    if (s->enable) {
        for (int i = 0; i < 8; i++) {
            rf_ch *c = &s->ch[i];
            int32_t lv, rv, smp;
            if (!c->on) continue;
            smp = s->ram[(c->addr >> 11) & 0xFFFF];
            if (smp == 0xFF) {
                c->addr = (uint32_t)c->loopst << 11;
                smp = s->ram[c->loopst];
                if (smp == 0xFF) continue;   /* loop onto a marker: channel is effectively dead */
            }
            c->addr += c->step;
            if (!pl || ((s->mute >> i) & 1)) continue;
            lv = (c->pan & 0x0F) * c->env;
            rv = ((c->pan >> 4) & 0x0F) * c->env;
            if (smp & 0x80) {
                smp &= 0x7F;
                l += (smp * lv) >> 5;
                r += (smp * rv) >> 5;
            } else {
                l -= (smp * lv) >> 5;
                r -= (smp * rv) >> 5;
            }
        }
    }
    if (pl) { *pl = l; *pr = r; }
}

static void native_sample(rf_state *s)
{
    int32_t l, r;
    native_step(s, &l, &r);
    s->prev_l = s->cur_l; s->prev_r = s->cur_r;
    s->cur_l = l; s->cur_r = r;
}

static void rf_render(void *st, int32_t *lr, uint32_t frames)
{
    rf_state *s = (rf_state *)st;
    for (uint32_t i = 0; i < frames; i++) {
        s->frac += s->step_q16;
        while (s->frac >= 65536) { s->frac -= 65536; native_sample(s); }
        lr[2 * i] += s->prev_l + (int32_t)(((int64_t)(s->cur_l - s->prev_l) * s->frac) >> 16);
        lr[2 * i + 1] += s->prev_r + (int32_t)(((int64_t)(s->cur_r - s->prev_r) * s->frac) >> 16);
    }
}

static void rf_skip(void *st, uint32_t frames)
{
    rf_state *s = (rf_state *)st;
    /* walk the channels sample by sample (no mixing) so loop markers are honoured exactly;
       the last two native samples are mixed again so the interpolator resumes seamlessly */
    uint64_t t = (uint64_t)s->step_q16 * frames + s->frac;
    uint64_t n = t >> 16;
    s->frac = (uint32_t)(t & 0xFFFF);
    while (n > 2) { native_step(s, NULL, NULL); n--; }
    while (n > 0) { native_sample(s); n--; }
}

static uint32_t rf_voices(const svgm_chip_desc_t *d) { (void)d; return 8; }
static void rf_mute(void *st, uint32_t m) { ((rf_state *)st)->mute = m; }

const svgm_chip_ops svgm_backend_rf5c68 = {
    0x0102, "RF5C68/RF5C164 PCM", rf_size, rf_init, rf_reset, rf_write, rf_mem, rf_render, rf_skip,
    NULL, SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT, rf_voices, rf_mute
};
