/*
 * GPCM — generic multi-voice sampler (virtual chip, SVGM_CHIP_GPCM).
 * Integer-only, suitable for MCUs/FPGA reference. Voices read samples directly
 * from MEMB banks (no copy). Register map: spec/svgm_spec.h (SVGM_GPCM_*).
 *
 * Two envelope modes per voice:
 *   ENV_MODE 0  gate: full level while keyed, linear RELEASE on key off;
 *   ENV_MODE 1  ADSR on 0..0x5FF stepped ENV_RATE times a second (see the spec).
 */
#include <string.h>
#include "../include/svgm_backend.h"

#define STRIDE   SVGM_GPCM_VOICE_STRIDE
#define ENV_TOP  0x5FF

enum { E_OFF = 0, E_ATTACK, E_HOLD, E_DECAY, E_SUSTAIN, E_DECAY2, E_RELEASE, E_CUT };

typedef struct {
    uint8_t regs[STRIDE];
    const svgm_bank_view *bank;
    uint8_t fmt;
    uint8_t active, releasing;
    uint64_t pos;        /* Q32.16 frames relative to START */
    uint32_t step;       /* Q16.16 frames per output frame */
    uint32_t env;        /* gate mode: Q16 release gain, 65536 = full */
    uint32_t env_dec;    /* gate mode: per output frame */
    /* ADSR mode */
    uint8_t  est;        /* envelope state E_* */
    int32_t  elev;       /* 0..ENV_TOP */
    uint32_t ecnt;       /* hold / sustain counter (steps) */
    uint32_t eacc;       /* step clock accumulator (units of ENV_RATE) */
} gpcm_voice;

typedef struct {
    gpcm_voice v[SVGM_GPCM_MAX_VOICES];
    uint32_t out_rate;
    uint8_t master;
    svgm_bank_resolver banks;
    uint32_t mute;        /* voice mute mask (output only) */
} gpcm_state;

static uint32_t r32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint32_t r16(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }

static size_t gpcm_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(gpcm_state); }

static void gpcm_reset(void *st)
{
    gpcm_state *s = (gpcm_state *)st;
    memset(s->v, 0, sizeof(s->v));
    s->master = 255;
}

static int gpcm_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b)
{
    gpcm_state *s = (gpcm_state *)st;
    (void)d;
    s->out_rate = out_rate;
    s->banks = *b;
    gpcm_reset(st);
    return 0;
}

static void update_step(gpcm_state *s, gpcm_voice *v)
{
    uint64_t rate = r32(v->regs + SVGM_GPCM_V_RATE); /* Hz Q20.12 */
    v->step = (uint32_t)((rate << 4) / s->out_rate);  /* -> Q16.16 frames/frame */
}

static int adsr(const gpcm_voice *v) { return v->regs[SVGM_GPCM_V_ENV_MODE] == 1; }

static void key_on(gpcm_state *s, gpcm_voice *v)
{
    uint16_t bank = (uint16_t)r16(v->regs + SVGM_GPCM_V_BANK);
    v->bank = s->banks.get(s->banks.ctx, bank);
    v->fmt = v->regs[SVGM_GPCM_V_FORMAT] ? v->regs[SVGM_GPCM_V_FORMAT] : (v->bank ? v->bank->mem_type : 0);
    v->pos = 0;
    v->env = 65536;
    v->releasing = 0;
    v->active = v->bank != NULL;
    v->est = E_ATTACK;
    v->elev = 0;
    v->ecnt = 0;
    v->eacc = 0;
    update_step(s, v);
}

static void key_off(gpcm_state *s, gpcm_voice *v, int hard)
{
    uint32_t rel, frames;
    if (!v->active) return;
    if (adsr(v)) {
        if (hard) v->est = E_CUT;
        else if (v->est != E_OFF && v->est != E_CUT) v->est = E_RELEASE;
        return;
    }
    rel = hard ? 1u : v->regs[SVGM_GPCM_V_RELEASE]; /* units of 0.25 ms */
    frames = rel * s->out_rate / 4000u;
    if (!frames) { v->active = 0; return; }
    v->releasing = 1;
    v->env_dec = 65536u / frames + 1;
}

static void gpcm_write(void *st, uint16_t reg, uint8_t val)
{
    gpcm_state *s = (gpcm_state *)st;
    gpcm_voice *v;
    uint8_t r;
    if (reg == SVGM_GPCM_MASTER_VOL) { s->master = val; return; }
    if (reg >= SVGM_GPCM_MAX_VOICES * STRIDE) return;
    v = &s->v[reg / STRIDE];
    r = (uint8_t)(reg % STRIDE);
    v->regs[r] = val;
    if (r == SVGM_GPCM_V_CTRL) {
        if (val & 1) key_on(s, v);
        else key_off(s, v, (val & 4) != 0);
    } else if (r >= SVGM_GPCM_V_RATE && r < SVGM_GPCM_V_RATE + 4) {
        update_step(s, v);   /* legato: the position is kept */
    } else if (r == SVGM_GPCM_V_POS + 3) {
        v->pos = (uint64_t)r32(v->regs + SVGM_GPCM_V_POS) << 16;
    } else if (r == SVGM_GPCM_V_ENV_STATE) {
        v->est = (uint8_t)(val & 7);
    } else if (r == SVGM_GPCM_V_ENV_LEVEL + 1) {
        uint32_t l = r16(v->regs + SVGM_GPCM_V_ENV_LEVEL);
        v->elev = (int32_t)(l > ENV_TOP ? ENV_TOP : l);
    } else if (r == SVGM_GPCM_V_ENV_CNT + 1) {
        v->ecnt = r16(v->regs + SVGM_GPCM_V_ENV_CNT);
    }
}

/* One ADSR step. Returns 0 when the voice fell silent. */
static int env_step(gpcm_voice *v)
{
    const uint8_t *g = v->regs;
    int32_t t;
    switch (v->est) {
    case E_OFF:
        v->elev = 0;
        return 0;
    case E_ATTACK:
        if (g[SVGM_GPCM_V_ENV_AR] == 0 || g[SVGM_GPCM_V_ENV_AR] == 0xFF) {
            v->elev = ENV_TOP;
            if (g[SVGM_GPCM_V_ENV_AR] == 0xFF) { v->ecnt = 0; v->est = E_HOLD; }
        } else {
            t = v->elev + g[SVGM_GPCM_V_ENV_AR];
            if (t <= ENV_TOP - 1) v->elev = t;
            else { v->elev = ENV_TOP; v->ecnt = 0; v->est = E_HOLD; }
        }
        break;
    case E_HOLD:
        if (++v->ecnt >= (uint32_t)g[SVGM_GPCM_V_ENV_HOLD] * 6u) v->est = E_DECAY;
        break;
    case E_DECAY:
        v->elev -= g[SVGM_GPCM_V_ENV_DR];
        if (v->elev <= (int32_t)g[SVGM_GPCM_V_ENV_SL] * 6) {
            v->elev = (int32_t)g[SVGM_GPCM_V_ENV_SL] * 6;
            v->ecnt = 0;
            v->est = E_SUSTAIN;
        }
        break;
    case E_SUSTAIN:
        if (++v->ecnt >= (uint32_t)g[SVGM_GPCM_V_ENV_SUS] * 6u) v->est = E_DECAY2;
        break;
    case E_DECAY2:
    case E_RELEASE:
        v->elev -= v->est == E_DECAY2 ? g[SVGM_GPCM_V_ENV_D2R] : g[SVGM_GPCM_V_ENV_RR];
        if (v->elev <= 0) { v->elev = 0; v->ecnt = 0; v->est = E_OFF; return 0; }
        break;
    case E_CUT:
        t = v->elev / 2 - 0x20;
        if (t <= 0) { v->elev = 0; v->est = E_OFF; return 0; }
        v->elev = t;
        break;
    }
    return 1;
}

/* Advance the envelope clock by n output frames. Returns 0 when the voice ended. */
static int env_advance(const gpcm_state *s, gpcm_voice *v, uint32_t n)
{
    uint32_t rate = r16(v->regs + SVGM_GPCM_V_ENV_RATE);
    uint64_t acc, steps;
    if (!rate) return 1;
    /* 64-bit: a seek skips up to 65536 frames at once and rate is up to 65535 */
    acc = (uint64_t)v->eacc + (uint64_t)rate * n;
    steps = acc / s->out_rate;
    v->eacc = (uint32_t)(acc % s->out_rate);
    while (steps--)
        if (!env_step(v)) { v->active = 0; return 0; }
    return 1;
}

static int32_t fetch(const gpcm_voice *v, uint32_t start, uint32_t idx)
{
    const uint8_t *d = v->bank->data;
    uint32_t a = start + idx;
    switch (v->fmt) {
    case SVGM_MEM_PCM_S16:
        if ((uint64_t)a * 2 + 1 >= v->bank->len) return 0;
        return (int16_t)(d[a * 2] | (d[a * 2 + 1] << 8));
    case SVGM_MEM_PCM_S8:
        if (a >= v->bank->len) return 0;
        return (int8_t)d[a] * 256;
    case SVGM_MEM_PCM_U4:
        if (a / 2 >= v->bank->len) return 0;
        return ((int32_t)((a & 1) ? (d[a / 2] & 15) : (d[a / 2] >> 4)) - 8) * 4096;
    default: /* U8 */
        if (a >= v->bank->len) return 0;
        return ((int32_t)d[a] - 128) * 256;
    }
}

/* Advance one voice's sample position by n frames; returns 0 if the voice ended. */
static int advance(gpcm_voice *v, uint32_t n)
{
    uint32_t len = r32(v->regs + SVGM_GPCM_V_LENGTH);
    uint32_t loop = r32(v->regs + SVGM_GPCM_V_LOOP);
    int looping = (v->regs[SVGM_GPCM_V_CTRL] & 2) && loop < len;
    v->pos += (uint64_t)v->step * n;
    if ((v->pos >> 16) >= len) {
        if (!looping) { v->active = 0; return 0; }
        {
            uint64_t body = (uint64_t)(len - loop) << 16;
            uint64_t over = v->pos - ((uint64_t)len << 16);
            v->pos = ((uint64_t)loop << 16) + over % body;
        }
    }
    if (v->releasing) {
        uint64_t dec = (uint64_t)v->env_dec * n;
        if (dec >= v->env) { v->active = 0; return 0; }
        v->env -= (uint32_t)dec;
    }
    return 1;
}

/* current envelope gain, Q16 */
static uint32_t gain_q16(const gpcm_voice *v)
{
    if (adsr(v)) return (uint32_t)(((uint64_t)v->elev << 16) / ENV_TOP);
    return v->env;
}

static void gpcm_render(void *st, int32_t *lr, uint32_t frames)
{
    gpcm_state *s = (gpcm_state *)st;
    uint32_t vi, i;
    for (vi = 0; vi < SVGM_GPCM_MAX_VOICES; vi++) {
        gpcm_voice *v = &s->v[vi];
        uint32_t start, vl, vr, g16;
        int interp, ad;
        if (!v->active) continue;
        start = r32(v->regs + SVGM_GPCM_V_START);
        vl = v->regs[SVGM_GPCM_V_VOL_L] * (uint32_t)s->master;  /* Q16 */
        vr = v->regs[SVGM_GPCM_V_VOL_R] * (uint32_t)s->master;
        interp = v->regs[SVGM_GPCM_V_INTERP] == 1;
        ad = adsr(v);
        g16 = gain_q16(v);
        for (i = 0; i < frames; i++) {
            uint32_t idx = (uint32_t)(v->pos >> 16);
            int32_t smp = fetch(v, start, idx);
            int64_t g;
            if (interp) {
                uint32_t len = r32(v->regs + SVGM_GPCM_V_LENGTH);
                uint32_t loop = r32(v->regs + SVGM_GPCM_V_LOOP);
                int32_t nx;
                if (idx + 1 < len) nx = fetch(v, start, idx + 1);
                else if ((v->regs[SVGM_GPCM_V_CTRL] & 2) && loop < len) nx = fetch(v, start, loop);  /* seamless loop */
                else nx = smp;
                smp += (int32_t)(((int64_t)(nx - smp) * (int32_t)(v->pos & 0xFFFF)) >> 16);
            }
            if (!ad) g16 = v->env;
            g = ((s->mute >> vi) & 1) ? 0 : ((int64_t)smp * g16) >> 16;
            lr[2 * i] += (int32_t)((g * vl) >> 16);
            lr[2 * i + 1] += (int32_t)((g * vr) >> 16);
            if (!advance(v, 1)) break;
            if (ad) {
                if (!env_advance(s, v, 1)) break;
                g16 = gain_q16(v);
            }
        }
    }
}

static void gpcm_skip(void *st, uint32_t frames)
{
    gpcm_state *s = (gpcm_state *)st;
    uint32_t vi;
    for (vi = 0; vi < SVGM_GPCM_MAX_VOICES; vi++) {
        gpcm_voice *v = &s->v[vi];
        if (!v->active) continue;
        if (advance(v, frames) && adsr(v)) env_advance(s, v, frames);
    }
}

static uint32_t gpcm_voices(const svgm_chip_desc_t *d)
{
    uint32_t used = d->rev_flags & 0xFF;      /* voices the music uses, 0 = all */
    return used && used < SVGM_GPCM_MAX_VOICES ? used : SVGM_GPCM_MAX_VOICES;
}
static void gpcm_mute(void *st, uint32_t m) { ((gpcm_state *)st)->mute = m; }

const svgm_chip_ops svgm_backend_gpcm = {
    SVGM_CHIP_GPCM, "GPCM sampler", gpcm_size, gpcm_init, gpcm_reset, gpcm_write, NULL, gpcm_render, gpcm_skip,
    NULL, SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT, gpcm_voices, gpcm_mute
};
