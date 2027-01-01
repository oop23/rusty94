/*
 * NES sound: 2A03 APU (SVGM_CHIP_NES_2A03) and Konami VRC6 (SVGM_CHIP_VRC6). Integer only.
 *
 * 2A03 registers: reg = CPU address & 0xFF ($4000-$4013, $4015, $4017).
 *   Memory: mem_write(dst = CPU address $8000-$FFFF) fills the DMC sample window.
 * VRC6 registers: reg = ((address >> 12) - 9) * 4 + (address & 3):
 *   0-2 pulse 1 ($9000-$9002), 4-6 pulse 2 ($A000-$A002), 8-10 saw ($B000-$B002), 3 = $9003 control.
 * Clocked at the CPU clock (desc clock_hz, NTSC 1789773 Hz), box-filtered to the output rate.
 */
#include <string.h>
#include "../include/svgm_backend.h"


static const uint8_t len_tab[32] = {
    10, 254, 20, 2, 40, 4, 80, 6, 160, 8, 60, 10, 14, 12, 26, 14,
    12, 16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30 };
static const uint16_t noise_tab[16] = { 4, 8, 16, 32, 64, 96, 128, 160, 202, 254, 380, 508, 762, 1016, 2034, 4068 };
static const uint16_t dmc_tab[16] = { 428, 380, 340, 320, 286, 254, 226, 214, 190, 160, 142, 128, 106, 84, 72, 54 };
static const uint8_t duty_tab[4][8] = { {0,1,0,0,0,0,0,0}, {0,1,1,0,0,0,0,0}, {0,1,1,1,1,0,0,0}, {1,0,0,1,1,1,1,1} };
static const uint8_t tri_seq[32] = { 15,14,13,12,11,10,9,8,7,6,5,4,3,2,1,0, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15 };

/* non-linear mixer tables, scaled to ~ +-32767 full swing */
static int32_t pulse_mix[31], tnd_mix[203];
static int mix_ready;
static void mix_init(void)
{
    int i;
    if (mix_ready) return;
    for (i = 0; i < 31; i++) pulse_mix[i] = i ? (int32_t)(95.52 / (8128.0 / i + 100.0) * 49000.0) : 0;
    for (i = 0; i < 203; i++) tnd_mix[i] = i ? (int32_t)(163.67 / (24329.0 / i + 100.0) * 49000.0) : 0;
    mix_ready = 1;
}

typedef struct {
    uint8_t reg[4];
    uint8_t enabled, len, env_start, env_div, env_vol, sweep_reload, sweep_div, duty_pos;
    uint16_t timer, period;
} pulse_t;

typedef struct {
    uint8_t mem[0x8000];          /* DMC window $8000-$FFFF */
    pulse_t pu[2];
    /* triangle */
    uint8_t t_reg[4], t_en, t_len, t_lin, t_reload, t_pos;
    uint16_t t_timer;
    /* noise */
    uint8_t n_reg[4], n_en, n_len, n_env_start, n_env_div, n_env_vol;
    uint16_t n_timer, n_lfsr;
    /* DMC */
    uint8_t d_reg[4], d_en, d_out, d_buf, d_buf_full, d_shift, d_bits, d_silent, d_irq;
    uint16_t d_addr, d_left, d_timer;
    /* frame counter */
    uint8_t fc_mode;
    uint32_t fc_cycle;
    uint32_t apu_odd;
    /* resampling */
    uint32_t step_q16, frac;
    int64_t acc;
    uint32_t acc_n;
    int32_t last;
    uint32_t mute;                /* voice mute mask (output only): SQ1 SQ2 TRI NOISE DPCM */
} apu_t;

static size_t apu_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(apu_t); }

static void apu_reset(void *st)
{
    apu_t *s = (apu_t *)st;
    uint32_t step = s->step_q16;
    /* a clean chip, sample window included: track preloads and SEEK keyframes upload it again */
    memset(s, 0, sizeof(*s));
    s->step_q16 = step;
    s->n_lfsr = 1;
    s->d_silent = 1;
    s->d_bits = 8;
}

static int apu_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b)
{
    apu_t *s = (apu_t *)st;
    uint32_t clk = d->clock_hz ? d->clock_hz : 1789773u;
    (void)b;
    mix_init();
    memset(s, 0, sizeof(*s));
    s->step_q16 = (uint32_t)(((uint64_t)clk << 16) / out_rate);
    apu_reset(st);
    return 0;
}

static void env_clock(uint8_t ctrl, uint8_t *start, uint8_t *div, uint8_t *vol)
{
    if (*start) { *start = 0; *vol = 15; *div = ctrl & 15; return; }
    if (*div) { (*div)--; return; }
    *div = ctrl & 15;
    if (*vol) (*vol)--;
    else if (ctrl & 0x20) *vol = 15;
}

static uint16_t sweep_target(const pulse_t *p, int ch)
{
    uint16_t c = (uint16_t)(p->period >> (p->reg[1] & 7));
    if (p->reg[1] & 8) return (uint16_t)(p->period - c - (ch == 0));
    return (uint16_t)(p->period + c);
}

static void quarter(apu_t *s)
{
    int i;
    for (i = 0; i < 2; i++) env_clock(s->pu[i].reg[0], &s->pu[i].env_start, &s->pu[i].env_div, &s->pu[i].env_vol);
    env_clock(s->n_reg[0], &s->n_env_start, &s->n_env_div, &s->n_env_vol);
    if (s->t_reload) s->t_lin = s->t_reg[0] & 0x7F;
    else if (s->t_lin) s->t_lin--;
    if (!(s->t_reg[0] & 0x80)) s->t_reload = 0;
}

static void half(apu_t *s)
{
    int i;
    for (i = 0; i < 2; i++) {
        pulse_t *p = &s->pu[i];
        if (!(p->reg[0] & 0x20) && p->len) p->len--;
        if (p->sweep_div == 0 && (p->reg[1] & 0x80) && (p->reg[1] & 7) && p->period >= 8 && sweep_target(p, i) <= 0x7FF)
            p->period = sweep_target(p, i);
        if (p->sweep_div == 0 || p->sweep_reload) { p->sweep_div = (p->reg[1] >> 4) & 7; p->sweep_reload = 0; }
        else p->sweep_div--;
    }
    if (!(s->t_reg[0] & 0x80) && s->t_len) s->t_len--;
    if (!(s->n_reg[0] & 0x20) && s->n_len) s->n_len--;
}

static void apu_write(void *st, uint16_t reg, uint8_t v)
{
    apu_t *s = (apu_t *)st;
    if (reg < 8) {
        pulse_t *p = &s->pu[reg >> 2];
        p->reg[reg & 3] = v;
        switch (reg & 3) {
        case 1: p->sweep_reload = 1; break;
        case 2: p->period = (uint16_t)((p->period & 0x700) | v); break;
        case 3:
            p->period = (uint16_t)((p->period & 0xFF) | ((v & 7) << 8));
            if (p->enabled) p->len = len_tab[v >> 3];
            p->duty_pos = 0;
            p->env_start = 1;
            break;
        }
        return;
    }
    switch (reg) {
    case 0x08: s->t_reg[0] = v; break;
    case 0x0A: s->t_reg[2] = v; break;
    case 0x0B: s->t_reg[3] = v; if (s->t_en) s->t_len = len_tab[v >> 3]; s->t_reload = 1; break;
    case 0x0C: s->n_reg[0] = v; break;
    case 0x0E: s->n_reg[2] = v; break;
    case 0x0F: if (s->n_en) s->n_len = len_tab[v >> 3]; s->n_env_start = 1; break;
    case 0x10: s->d_reg[0] = v; break;
    case 0x11: s->d_out = v & 0x7F; break;
    case 0x12: s->d_reg[2] = v; break;
    case 0x13: s->d_reg[3] = v; break;
    case 0x15:
        s->pu[0].enabled = v & 1; if (!(v & 1)) s->pu[0].len = 0;
        s->pu[1].enabled = (v >> 1) & 1; if (!(v & 2)) s->pu[1].len = 0;
        s->t_en = (v >> 2) & 1; if (!(v & 4)) s->t_len = 0;
        s->n_en = (v >> 3) & 1; if (!(v & 8)) s->n_len = 0;
        if (v & 0x10) {
            if (!s->d_left) { s->d_addr = (uint16_t)(0xC000 + s->d_reg[2] * 64); s->d_left = (uint16_t)(s->d_reg[3] * 16 + 1); }
        } else s->d_left = 0;
        break;
    case 0x17:
        s->fc_mode = (v >> 7) & 1;
        s->fc_cycle = 0;
        if (s->fc_mode) { quarter(s); half(s); }
        break;
    default: break;
    }
}

static void apu_mem(void *st, uint32_t dst, const uint8_t *src, uint32_t len)
{
    apu_t *s = (apu_t *)st;
    for (uint32_t i = 0; i < len; i++) s->mem[(dst + i) & 0x7FFF] = src[i];
}

/* one CPU cycle */
static void cpu_cycle(apu_t *s)
{
    int i;
    /* frame counter (NTSC CPU cycles) */
    s->fc_cycle++;
    if (!s->fc_mode) {
        if (s->fc_cycle == 7457 || s->fc_cycle == 22371) quarter(s);
        else if (s->fc_cycle == 14913) { quarter(s); half(s); }
        else if (s->fc_cycle == 29829) { quarter(s); half(s); s->fc_cycle = 0; }
    } else {
        if (s->fc_cycle == 7457 || s->fc_cycle == 22371) quarter(s);
        else if (s->fc_cycle == 14913) { quarter(s); half(s); }
        else if (s->fc_cycle == 37281) { quarter(s); half(s); s->fc_cycle = 0; }
    }
    /* triangle: CPU-rate timer */
    if (s->t_timer) s->t_timer--;
    else {
        s->t_timer = (uint16_t)(s->t_reg[2] | ((s->t_reg[3] & 7) << 8));
        if (s->t_len && s->t_lin && s->t_timer >= 2) s->t_pos = (s->t_pos + 1) & 31;
    }
    /* DMC: CPU-rate timer */
    if (s->d_timer) s->d_timer--;
    else {
        s->d_timer = (uint16_t)(dmc_tab[s->d_reg[0] & 15] - 1);
        if (!s->d_silent) {
            if (s->d_shift & 1) { if (s->d_out <= 125) s->d_out += 2; }
            else if (s->d_out >= 2) s->d_out -= 2;
        }
        s->d_shift >>= 1;
        if (--s->d_bits == 0) {
            s->d_bits = 8;
            if (s->d_buf_full) { s->d_silent = 0; s->d_shift = s->d_buf; s->d_buf_full = 0; }
            else s->d_silent = 1;
        }
    }
    if (!s->d_buf_full && s->d_left) {
        s->d_buf = s->mem[s->d_addr & 0x7FFF];
        s->d_buf_full = 1;
        s->d_addr = (uint16_t)(s->d_addr == 0xFFFF ? 0x8000 : s->d_addr + 1);
        if (--s->d_left == 0 && (s->d_reg[0] & 0x40)) {
            s->d_addr = (uint16_t)(0xC000 + s->d_reg[2] * 64);
            s->d_left = (uint16_t)(s->d_reg[3] * 16 + 1);
        }
    }
    /* APU-rate (every other CPU cycle): pulses and noise */
    s->apu_odd ^= 1;
    if (s->apu_odd) {
        for (i = 0; i < 2; i++) {
            pulse_t *p = &s->pu[i];
            if (p->timer) p->timer--;
            else { p->timer = p->period; p->duty_pos = (p->duty_pos + 7) & 7; }
        }
        if (s->n_timer) s->n_timer--;
        else {
            uint16_t fb;
            s->n_timer = (uint16_t)(noise_tab[s->n_reg[2] & 15] / 2 - 1);
            fb = (uint16_t)((s->n_lfsr ^ (s->n_lfsr >> ((s->n_reg[2] & 0x80) ? 6 : 1))) & 1);
            s->n_lfsr = (uint16_t)((s->n_lfsr >> 1) | (fb << 14));
        }
    }
}

static int32_t apu_out(const apu_t *s)
{
    int i, p[2], t, n;
    for (i = 0; i < 2; i++) {
        const pulse_t *q = &s->pu[i];
        int vol = (q->reg[0] & 0x10) ? (q->reg[0] & 15) : q->env_vol;
        int mute = !q->len || q->period < 8 || (!(q->reg[1] & 8) && sweep_target(q, i) > 0x7FF);
        p[i] = (!mute && duty_tab[q->reg[0] >> 6][q->duty_pos]) ? vol : 0;
    }
    t = tri_seq[s->t_pos];
    n = (s->n_len && !(s->n_lfsr & 1)) ? ((s->n_reg[0] & 0x10) ? (s->n_reg[0] & 15) : s->n_env_vol) : 0;
    if (s->mute) {
        if (s->mute & 1) p[0] = 0;
        if (s->mute & 2) p[1] = 0;
        if (s->mute & 4) t = 0;
        if (s->mute & 8) n = 0;
        return pulse_mix[p[0] + p[1]] + tnd_mix[3 * t + 2 * n + ((s->mute & 16) ? 0 : s->d_out)];
    }
    return pulse_mix[p[0] + p[1]] + tnd_mix[3 * t + 2 * n + s->d_out];
}

static void apu_render(void *st, int32_t *lr, uint32_t frames)
{
    apu_t *s = (apu_t *)st;
    for (uint32_t i = 0; i < frames; i++) {
        int64_t acc = 0;
        uint32_t n = 0;
        s->frac += s->step_q16;
        while (s->frac >= 65536) {
            s->frac -= 65536;
            cpu_cycle(s);
            acc += apu_out(s);
            n++;
        }
        if (n) s->last = (int32_t)(acc * 315 / (256 * (int64_t)n));   /* level of the NSFPlay reference core */
        lr[2 * i] += s->last;      /* unipolar like the hardware: MIXR HPF removes DC */
        lr[2 * i + 1] += s->last;
    }
}

static void apu_skip(void *st, uint32_t frames)
{
    apu_t *s = (apu_t *)st;
    uint64_t total = (uint64_t)s->step_q16 * frames + s->frac;
    uint64_t n = total >> 16;
    s->frac = (uint32_t)(total & 0xFFFF);
    while (n--) cpu_cycle(s);   /* envelopes / length counters must advance */
}

static uint32_t apu_voices(const svgm_chip_desc_t *d) { (void)d; return 5; }
static void apu_mute(void *st, uint32_t m) { ((apu_t *)st)->mute = m; }

const svgm_chip_ops svgm_backend_nes2a03 = {
    0x0013, "NES 2A03 APU", apu_size, apu_init, apu_reset, apu_write, apu_mem, apu_render, apu_skip,
    NULL, SVGM_TIER_LIGHT, apu_voices, apu_mute
};

/* ------------------------------------------------------------------ VRC6 */
typedef struct {
    uint8_t reg[12];
    uint16_t timer[3];
    uint8_t step[3];
    uint8_t acc;
    uint32_t step_q16, frac;
    int32_t last;
    uint32_t mute;
} vrc6_t;

static size_t vrc6_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(vrc6_t); }
static void vrc6_reset(void *st)
{
    vrc6_t *s = (vrc6_t *)st;
    uint32_t step = s->step_q16;
    memset(s, 0, sizeof(*s));
    s->step_q16 = step;
}
static int vrc6_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b)
{
    vrc6_t *s = (vrc6_t *)st;
    uint32_t clk = d->clock_hz ? d->clock_hz : 1789773u;
    (void)b;
    memset(s, 0, sizeof(*s));
    s->step_q16 = (uint32_t)(((uint64_t)clk << 16) / out_rate);
    return 0;
}
static void vrc6_write(void *st, uint16_t reg, uint8_t v)
{
    vrc6_t *s = (vrc6_t *)st;
    if (reg < 12) s->reg[reg] = v;
    if ((reg & 3) == 2 && reg < 12 && !(v & 0x80)) {   /* disabling resets the phase */
        int c = reg >> 2;
        s->step[c] = 0;
        if (c == 2) s->acc = 0;
    }
}
static void vrc6_cycle(vrc6_t *s)
{
    int c;
    uint8_t halt = s->reg[3] & 1;
    if (halt) return;
    for (c = 0; c < 3; c++) {
        const uint8_t *r = s->reg + c * 4;
        uint16_t period;
        if (!(r[2] & 0x80) || ((s->mute >> c) & 1)) continue;
        period = (uint16_t)(r[1] | ((r[2] & 15) << 8));
        if (s->reg[3] & 4) period >>= 8;
        else if (s->reg[3] & 2) period >>= 4;
        if (s->timer[c]) { s->timer[c]--; continue; }
        s->timer[c] = period;
        if (c < 2) s->step[c] = (s->step[c] + 1) & 15;
        else {
            s->step[2]++;
            if (s->step[2] >= 14) { s->step[2] = 0; s->acc = 0; }
            else if (!(s->step[2] & 1)) s->acc = (uint8_t)(s->acc + (r[0] & 0x3F));
        }
    }
}
static int32_t vrc6_out(const vrc6_t *s)
{
    int32_t o = 0;
    int c;
    for (c = 0; c < 2; c++) {
        const uint8_t *r = s->reg + c * 4;
        if (!(r[2] & 0x80)) continue;
        if ((r[0] & 0x80) || s->step[c] <= ((r[0] >> 4) & 7)) o += r[0] & 15;
    }
    if ((s->reg[10] & 0x80) && !(s->mute & 4)) o += s->acc >> 3;
    return o;
}
static void vrc6_render(void *st, int32_t *lr, uint32_t frames)
{
    vrc6_t *s = (vrc6_t *)st;
    for (uint32_t i = 0; i < frames; i++) {
        int64_t acc = 0;
        uint32_t n = 0;
        s->frac += s->step_q16;
        while (s->frac >= 65536) { s->frac -= 65536; vrc6_cycle(s); acc += vrc6_out(s); n++; }
        if (n) s->last = -(int32_t)(acc * 653 / n);   /* NSFPlay balance; inverted against the 2A03, as on the cartridge */
        lr[2 * i] += s->last;
        lr[2 * i + 1] += s->last;
    }
}
static void vrc6_skip(void *st, uint32_t frames)
{
    vrc6_t *s = (vrc6_t *)st;
    uint64_t total = (uint64_t)s->step_q16 * frames + s->frac;
    uint64_t n = total >> 16;
    s->frac = (uint32_t)(total & 0xFFFF);
    while (n--) vrc6_cycle(s);
}

static uint32_t vrc6_voices(const svgm_chip_desc_t *d) { (void)d; return 3; }
static void vrc6_mute(void *st, uint32_t m) { ((vrc6_t *)st)->mute = m; }

const svgm_chip_ops svgm_backend_vrc6 = {
    SVGM_CHIP_VRC6, "Konami VRC6", vrc6_size, vrc6_init, vrc6_reset, vrc6_write, NULL, vrc6_render, vrc6_skip,
    NULL, SVGM_TIER_LIGHT, vrc6_voices, vrc6_mute
};
