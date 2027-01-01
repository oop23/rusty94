/*
 * YM2612 / YM3438 backend on Nuked-OPN2 (LGPL-2.1, cycle accurate).
 * Native rate = clock / 144; linearly resampled to the output rate.
 * Register writes go through a FIFO and are spaced by the chip's busy time.
 * Note: Nuked is the "reference" profile; a lighter OPN2 core can be added as
 * a second backend for low-power targets without changing the format.
 */
#include <string.h>
#include "../include/svgm_backend.h"
#define HAVE_YM3438_CORE 1
#include "../../third_party/nuked-opn2/ym3438.h"

#define FIFO_SIZE 2048

typedef struct {
    ym3438_t chip;
    uint32_t step_q16;    /* native samples per output frame, Q16 */
    uint32_t frac;
    int32_t prev_l, prev_r, cur_l, cur_r;
    uint16_t fifo[FIFO_SIZE]; /* (port<<9) | (addr_flag<<8) | data */
    uint32_t head, tail;
    uint32_t write_wait;  /* native samples until next FIFO pop */
} ym_state;

static size_t ym_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(ym_state); }

static void ym_reset(void *st)
{
    ym_state *s = (ym_state *)st;
    OPN2_Reset(&s->chip);
    s->head = s->tail = 0;
    s->prev_l = s->prev_r = s->cur_l = s->cur_r = 0;
    s->frac = 0;
    s->write_wait = 0;
}

static int ym_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b)
{
    ym_state *s = (ym_state *)st;
    uint32_t clk = d->clock_hz ? d->clock_hz : 7670453u;
    (void)b;
    OPN2_SetChipType((d->subprofile_flags & SVGM_SUB_YM2612_LADDER) ? ym3438_mode_ym2612 : 0);
    s->step_q16 = (uint32_t)((((uint64_t)clk << 16) / 144u) / out_rate);
    ym_reset(st);
    return 0;
}

static void push(ym_state *s, uint16_t v)
{
    uint32_t next = (s->head + 1) % FIFO_SIZE;
    if (next == s->tail) { /* full: force the oldest write out */
        uint16_t o = s->fifo[s->tail];
        s->tail = (s->tail + 1) % FIFO_SIZE;
        OPN2_Write(&s->chip, ((o >> 9) & 1) * 2 + ((o >> 8) & 1 ? 0 : 1), (uint8_t)o);
    }
    s->fifo[s->head] = v;
    s->head = next;
}

static void ym_write(void *st, uint16_t reg, uint8_t val)
{
    ym_state *s = (ym_state *)st;
    uint16_t port = (reg >> 8) & 1;
    push(s, (uint16_t)((port << 9) | (1u << 8) | (reg & 0xFF))); /* address */
    push(s, (uint16_t)((port << 9) | val));                       /* data */
}

/* one native sample = 24 chip cycles */
static void native_sample(ym_state *s)
{
    int32_t l = 0, r = 0;
    Bit16s buf[2];
    if (s->head != s->tail && !s->write_wait) {
        uint16_t o = s->fifo[s->tail];
        s->tail = (s->tail + 1) % FIFO_SIZE;
        OPN2_Write(&s->chip, ((o >> 9) & 1) * 2 + (((o >> 8) & 1) ? 0 : 1), (uint8_t)o);
        s->write_wait = ((o >> 8) & 1) ? 0 : 1;
    } else if (s->write_wait) {
        s->write_wait--;
    }
    for (int c = 0; c < 24; c++) {
        OPN2_Clock(&s->chip, buf);
        l += buf[0];
        r += buf[1];
    }
    s->prev_l = s->cur_l; s->prev_r = s->cur_r;
    s->cur_l = l * 11; s->cur_r = r * 11;   /* Nuked mux output -> ~16-bit range */
}

static void ym_render(void *st, int32_t *lr, uint32_t frames)
{
    ym_state *s = (ym_state *)st;
    for (uint32_t i = 0; i < frames; i++) {
        s->frac += s->step_q16;
        while (s->frac >= 65536) { s->frac -= 65536; native_sample(s); }
        lr[2 * i] += s->prev_l + (int32_t)(((int64_t)(s->cur_l - s->prev_l) * s->frac) >> 16);
        lr[2 * i + 1] += s->prev_r + (int32_t)(((int64_t)(s->cur_r - s->prev_r) * s->frac) >> 16);
    }
}

/* Seek: apply pending writes with minimal clocking; envelopes are not advanced. */
static void ym_skip(void *st, uint32_t frames)
{
    ym_state *s = (ym_state *)st;
    Bit16s buf[2];
    (void)frames;
    while (s->head != s->tail) {
        uint16_t o = s->fifo[s->tail];
        s->tail = (s->tail + 1) % FIFO_SIZE;
        OPN2_Write(&s->chip, ((o >> 9) & 1) * 2 + (((o >> 8) & 1) ? 0 : 1), (uint8_t)o);
        for (int c = 0; c < 24; c++) OPN2_Clock(&s->chip, buf);
    }
}

static uint32_t ym_voices(const svgm_chip_desc_t *d) { (void)d; return 6; }
static void ym_mute(void *st, uint32_t m) { ((ym_state *)st)->chip.svgm_mute = m & 0x3F; }

const svgm_chip_ops svgm_backend_ym2612 = {
    SVGM_CHIP_YM2612, "YM2612 (Nuked-OPN2)", ym_size, ym_init, ym_reset, ym_write, NULL, ym_render, ym_skip,
    NULL, SVGM_TIER_REFERENCE,  /* Nuked-OPN2: cycle-accurate */
    ym_voices, ym_mute
};
