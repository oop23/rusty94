/*
 * SN76489 / SEGA PSG backend (integer only). reg 0 = data port, reg 1 = GG stereo.
 * Runs the tone counters at clock/16 with a fractional accumulator, box-filtered
 * to the output rate.
 */
#include <string.h>
#include "../include/svgm_backend.h"

static const int16_t vol_tab[16] = {
    8191, 6507, 5168, 4105, 3261, 2590, 2057, 1634, 1298, 1031, 819, 650, 516, 410, 326, 0
};

typedef struct {
    uint16_t period[4];
    uint8_t vol[4];
    uint16_t cnt[4];
    uint8_t out[4];
    uint16_t lfsr;
    uint8_t latch;
    uint8_t stereo;
    uint32_t step_q16;  /* chip ticks (clock/16) per output frame, Q16 */
    uint32_t frac;
    uint32_t mute;      /* voice mute mask (output only) */
} psg_state;

static size_t psg_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(psg_state); }

static void psg_reset(void *st)
{
    psg_state *s = (psg_state *)st;
    uint32_t step = s->step_q16;
    memset(s, 0, sizeof(*s));
    s->step_q16 = step;
    for (int i = 0; i < 4; i++) { s->vol[i] = 15; s->period[i] = 1; }
    s->lfsr = 0x8000;
    s->stereo = 0xFF;
}

static int psg_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b)
{
    psg_state *s = (psg_state *)st;
    uint32_t clk = d->clock_hz ? d->clock_hz : 3579545u;
    (void)b;
    s->step_q16 = (uint32_t)(((uint64_t)(clk / 16) << 16) / out_rate);
    psg_reset(st);
    return 0;
}

static void psg_write(void *st, uint16_t reg, uint8_t v)
{
    psg_state *s = (psg_state *)st;
    if (reg == 1) { s->stereo = v; return; }
    if (v & 0x80) {
        s->latch = (v >> 4) & 7;
        if (s->latch & 1) s->vol[s->latch >> 1] = v & 15;
        else if ((s->latch >> 1) == 3) { s->period[3] = v & 7; s->lfsr = 0x8000; }
        else s->period[s->latch >> 1] = (uint16_t)((s->period[s->latch >> 1] & 0x3F0) | (v & 15));
    } else {
        if (s->latch & 1) s->vol[s->latch >> 1] = v & 15;
        else if ((s->latch >> 1) == 3) { s->period[3] = v & 7; s->lfsr = 0x8000; }
        else s->period[s->latch >> 1] = (uint16_t)((s->period[s->latch >> 1] & 15) | ((v & 0x3F) << 4));
    }
}

static void tick(psg_state *s)
{
    for (int c = 0; c < 3; c++) {
        if (s->cnt[c]) s->cnt[c]--;
        if (!s->cnt[c]) {
            s->cnt[c] = s->period[c] ? s->period[c] : 1;
            s->out[c] ^= 1;
        }
    }
    if (s->cnt[3]) s->cnt[3]--;
    if (!s->cnt[3]) {
        uint8_t nf = s->period[3] & 3;
        s->cnt[3] = (uint16_t)(nf == 3 ? (s->period[2] ? s->period[2] : 1) : (0x10 << nf));
        s->out[3] ^= 1;
        if (s->out[3]) {
            uint16_t fb = (s->period[3] & 4) ? (uint16_t)(((s->lfsr & 1) ^ ((s->lfsr >> 3) & 1)) & 1) : (uint16_t)(s->lfsr & 1);
            s->lfsr = (uint16_t)((s->lfsr >> 1) | (fb << 15));
        }
    }
}

static void psg_render(void *st, int32_t *lr, uint32_t frames)
{
    psg_state *s = (psg_state *)st;
    for (uint32_t i = 0; i < frames; i++) {
        int32_t accl = 0, accr = 0, n = 0;
        s->frac += s->step_q16;
        while (s->frac >= 65536) {
            int32_t l = 0, r = 0;
            s->frac -= 65536;
            tick(s);
            for (int c = 0; c < 4; c++) {
                int on = c < 3 ? (s->out[c] || s->period[c] <= 1) : (s->lfsr & 1);
                int32_t a = on && !((s->mute >> c) & 1) ? vol_tab[s->vol[c]] : 0;
                if (s->stereo & (0x10 << c)) l += a;
                if (s->stereo & (0x01 << c)) r += a;
            }
            accl += l; accr += r; n++;
        }
        if (n) { lr[2 * i] += accl / n; lr[2 * i + 1] += accr / n; }
    }
}

static void psg_skip(void *st, uint32_t frames)
{
    psg_state *s = (psg_state *)st;
    uint64_t t = (uint64_t)s->step_q16 * frames + s->frac;
    s->frac = (uint32_t)(t & 0xFFFF);
    (void)(t >> 16); /* tone phase is irrelevant after a seek */
}

static uint32_t psg_voices(const svgm_chip_desc_t *d) { (void)d; return 4; }
static void psg_mute(void *st, uint32_t m) { ((psg_state *)st)->mute = m; }

const svgm_chip_ops svgm_backend_sn76489 = {
    SVGM_CHIP_SN76489, "SN76489 PSG", psg_size, psg_init, psg_reset, psg_write, NULL, psg_render, psg_skip,
    NULL, SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT, psg_voices, psg_mute
};
