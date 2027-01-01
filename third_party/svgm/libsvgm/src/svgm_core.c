/*
 * libsvgm core: container parser, stream scheduler, mixer.
 * No allocation outside svgm_player_create(); render path is allocation-free.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../include/svgm.h"
#include "../include/svgm_backend.h"

#define SVGM_MAX_CHIPS   16
#define SVGM_BLOCK       256
#define ALIGN_UP(x, a)   (((x) + ((a) - 1)) & ~(size_t)((a) - 1))

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

/* floor(a * b / d) without overflow (128-bit intermediate), remainder in *rem. Tick math needs it:
   tick_den can be ~2^20 (frame-exact NTSC ticks) and out_rate * tick_den alone reaches 2^38.
   Saturates at UINT64_MAX when the quotient does not fit. Portable (no __int128, works on x86). */
static uint64_t muldiv(uint64_t a, uint64_t b, uint64_t d, uint64_t *rem)
{
    uint64_t hi, lo, q = 0, r = 0;
    int i;
    if (!a || !b || a <= UINT64_MAX / b) {
        uint64_t m = a * b;
        if (rem) *rem = m % d;
        return m / d;
    }
    {   /* 64 x 64 -> 128 via 32-bit limbs */
        uint64_t a0 = (uint32_t)a, a1 = a >> 32, b0 = (uint32_t)b, b1 = b >> 32;
        uint64_t p00 = a0 * b0, p01 = a0 * b1, p10 = a1 * b0, p11 = a1 * b1;
        uint64_t mid = (p00 >> 32) + (uint32_t)p01 + (uint32_t)p10;
        lo = (mid << 32) | (uint32_t)p00;
        hi = p11 + (p01 >> 32) + (p10 >> 32) + (mid >> 32);
    }
    if (hi >= d) { if (rem) *rem = 0; return UINT64_MAX; }
    for (i = 127; i >= 0; i--) {   /* restoring division, 128 by 64 */
        uint64_t bit = i >= 64 ? (hi >> (i - 64)) & 1 : (lo >> i) & 1;
        int carry = (int)(r >> 63);
        r = (r << 1) | bit;
        if (carry || r >= d) { r -= d; if (i < 64) q |= (uint64_t)1 << i; }
    }
    if (rem) *rem = r;
    return q;
}

typedef struct {
    const svgm_chip_ops *ops;
    void *state;
    svgm_chip_desc_t desc;
    int32_t gain_l, gain_r; /* Q12 */
    int32_t lpf_a, hpf_a;   /* one-pole coefficients, Q15 (0 = off) */
    int64_t lp_l, lp_r;     /* filter state, Q15 (the fraction kept: an integer state floors on every
                               step, and the high-pass recursion turns that into a steady DC offset) */
    int64_t hp_l, hp_r;
    int32_t hx_l, hx_r;
    /* output-stage profile (player side, svgm_set_output_profile): the console's analog path */
    int32_t pf_lpf_a, pf_hpf_a, phx_l, phx_r;
    int64_t pl_l, pl_r, ph_l, ph_r;   /* Q15 */
} chip_inst;

/* Stand-in for a chip type no backend plays: the file still opens, the slot stays silent and
   svgm_chip_info reports supported = 0. Its writes and uploads still reach the taps. */
static size_t null_size(const svgm_chip_desc_t *d) { (void)d; return 0; }
static int null_init(void *st, const svgm_chip_desc_t *d, uint32_t r, const svgm_bank_resolver *b) { (void)st; (void)d; (void)r; (void)b; return 0; }
static void null_reset(void *st) { (void)st; }
static void null_write(void *st, uint16_t reg, uint8_t val) { (void)st; (void)reg; (void)val; }
static void null_render(void *st, int32_t *lr, uint32_t n) { (void)st; (void)lr; (void)n; }
static void null_skip(void *st, uint32_t n) { (void)st; (void)n; }
static const svgm_chip_ops null_ops = {
    0, "(no backend)", null_size, null_init, null_reset, null_write, NULL, null_render, null_skip,
    NULL, 0, NULL, NULL
};
static const svgm_chip_ops *backend_or_null(uint16_t chip_type)
{
    const svgm_chip_ops *o = svgm_find_backend(chip_type);
    return o ? o : &null_ops;
}

typedef struct {
    const uint8_t *trck;   /* 32-byte entry */
} track_ref;

struct svgm_player {
    const uint8_t *file;
    size_t size;
    uint32_t out_rate;
    uint32_t tick_num, tick_den;

    /* parsed chunk views */
    const uint8_t *trck; uint32_t trck_count;
    const uint8_t *meta; uint32_t meta_size;
    const uint8_t *memb_desc; uint32_t memb_count;
    const uint8_t *seek; uint32_t seek_count;
    const uint8_t *lane; uint32_t lane_size;

    svgm_bank_view *banks;  /* memb_count entries, index-aligned with descriptors */
    svgm_bank_resolver resolver;

    chip_inst chips[SVGM_MAX_CHIPS];
    uint32_t chip_count;
    uint8_t slot_to_chip[256];
    uint32_t mute_mask;
    uint32_t idle_mask;         /* chips not emulated at all (svgm_set_idle_mask) */
    uint32_t chan_mute[SVGM_MAX_CHIPS];

    /* host taps (svgm_set_*_tap): visualisers, note decoders */
    svgm_write_tap_fn write_tap; void *write_tap_user;
    svgm_mem_tap_fn mem_tap; void *mem_tap_user;
    svgm_chip_tap_fn chip_tap; void *chip_tap_user;

    /* playback state */
    int32_t cur_track;
    const uint8_t *s_begin, *s_end, *s_pos, *s_loop;
    uint8_t active_slot;
    uint8_t call_depth;         /* CALL return stack (fixed depth, no recursion) */
    const uint8_t *call_ret[SVGM_CALL_DEPTH], *call_end[SVGM_CALL_DEPTH];
    uint8_t cur_slot;           /* bank cursor (ops 0x29, 0x80-0x8F) */
    uint16_t cur_reg;
    const svgm_bank_view *cur_bank;
    uint32_t cur_pos;
    uint64_t tick_frac;       /* accumulator for tick->frame conversion */
    uint64_t pending_frames;  /* frames to render before next stream op */
    uint32_t loops_wanted, loops_done;
    uint64_t fade_frames, fade_left; /* fade_left counts down once fading */
    int fading, finished;
    uint64_t position;

    int32_t out_lpf_a;                /* output-stage profile filter, Q15 */
    int64_t out_l, out_r;             /* its state, Q15 */
    int32_t mixbuf[SVGM_BLOCK * 2];
    int32_t chipbuf[SVGM_BLOCK * 2];
};

uint32_t svgm_lib_version(void) { return (0u << 16) | (1u << 8) | 0u; }

const char *svgm_result_str(svgm_result r)
{
    switch (r) {
    case SVGM_OK: return "ok";
    case SVGM_ERR_FORMAT: return "malformed SVGM";
    case SVGM_ERR_VERSION: return "unsupported version/feature";
    case SVGM_ERR_CHIP: return "chip type has no backend";
    case SVGM_ERR_RANGE: return "index or offset out of range";
    case SVGM_ERR_NOMEM: return "out of memory";
    case SVGM_ERR_STREAM: return "invalid stream opcode";
    }
    return "?";
}

int svgm_probe(const void *data, size_t size)
{
    const uint8_t *d = (const uint8_t *)data;
    return size >= 32 && rd32(d) == SVGM_MAGIC && rd16(d + 4) == SVGM_VERSION_0_1;
}

/* ---------------------------------------------------------------- parsing */

typedef struct {
    const uint8_t *chip; uint32_t chip_count;
    const uint8_t *mixr; uint32_t mixr_count;
    const uint8_t *memb; uint32_t memb_size;
    const uint8_t *trck; uint32_t trck_count;
    const uint8_t *meta; uint32_t meta_size;
    const uint8_t *seek; uint32_t seek_count;
    const uint8_t *lane; uint32_t lane_size;
    uint32_t tick_num, tick_den;
} parsed;

static svgm_result parse(const uint8_t *d, size_t size, parsed *ps)
{
    uint32_t n, i;
    size_t off = 32;
    memset(ps, 0, sizeof(*ps));
    if (size < 32 || rd32(d) != SVGM_MAGIC) return SVGM_ERR_FORMAT;
    if (rd16(d + 4) != SVGM_VERSION_0_1) return SVGM_ERR_VERSION;
    if (rd16(d + 6) & SVGM_FLAG_ZSTD_CHUNKS) return SVGM_ERR_VERSION;
    ps->tick_num = rd32(d + 8);
    ps->tick_den = rd32(d + 12);
    if (!ps->tick_num || !ps->tick_den) return SVGM_ERR_FORMAT;
    n = rd32(d + 16);
    for (i = 0; i < n; i++) {
        const uint8_t *h;
        uint32_t csz;
        if (off + 16 > size) return SVGM_ERR_FORMAT;
        h = d + off;
        csz = rd32(h + 4);
        if (off + 16 + (size_t)csz > size) return SVGM_ERR_FORMAT;
        if (rd32(h + 8) & SVGM_CHUNK_F_ZSTD) return SVGM_ERR_VERSION;
        if (!memcmp(h, "CHIP", 4)) { ps->chip = h + 16; ps->chip_count = csz / 16; }
        else if (!memcmp(h, "MIXR", 4)) { ps->mixr = h + 16; ps->mixr_count = csz / 12; }
        else if (!memcmp(h, "MEMB", 4)) { ps->memb = h + 16; ps->memb_size = csz; }
        else if (!memcmp(h, "TRCK", 4)) { ps->trck = h + 16; ps->trck_count = csz / 32; }
        else if (!memcmp(h, "META", 4)) { ps->meta = h + 16; ps->meta_size = csz; }
        else if (!memcmp(h, "SEEK", 4)) { ps->seek = h + 16; ps->seek_count = csz / 16; }
        else if (!memcmp(h, "LANE", 4)) { ps->lane = h + 16; ps->lane_size = csz; }
        /* STRM, PLST and unknown chunks: skipped (referenced by absolute offsets) */
        off += 16 + (size_t)csz;
    }
    if (!ps->chip || !ps->trck_count) return SVGM_ERR_FORMAT;
    if (ps->chip_count > SVGM_MAX_CHIPS) return SVGM_ERR_RANGE;
    if (ps->memb) {
        uint32_t cnt;
        if (ps->memb_size < 8) return SVGM_ERR_FORMAT;
        cnt = rd32(ps->memb);
        if (8 + (size_t)cnt * 24 > ps->memb_size) return SVGM_ERR_FORMAT;
        for (i = 0; i < cnt; i++) {
            const uint8_t *e = ps->memb + 8 + i * 24;
            if ((size_t)rd32(e + 8) + rd32(e + 12) > size) return SVGM_ERR_RANGE;
        }
    }
    for (i = 0; i < ps->trck_count; i++) {
        const uint8_t *t = ps->trck + i * 32;
        if ((size_t)rd32(t + 4) + rd32(t + 8) > size) return SVGM_ERR_RANGE;
    }
    for (i = 0; i < ps->seek_count; i++) {
        const uint8_t *k = ps->seek + i * 16;
        if (rd32(k + 12) < 4 || (size_t)rd32(k + 8) + rd32(k + 12) > size) return SVGM_ERR_RANGE;
    }
    /* a chip type without a backend is not an error: that slot plays silent (null_ops) */
    return SVGM_OK;
}

static void read_chip_desc(const uint8_t *e, svgm_chip_desc_t *c)
{
    c->slot_id = e[0];
    c->bus_hint = e[1];
    c->chip_type = rd16(e + 2);
    c->clock_hz = rd32(e + 4);
    c->rev_flags = rd32(e + 8);
    c->subprofile_flags = rd32(e + 12);
}

size_t svgm_player_mem_size(const void *data, size_t size, uint32_t out_rate, svgm_result *err)
{
    parsed ps;
    size_t total;
    uint32_t i;
    svgm_result r = parse((const uint8_t *)data, size, &ps);
    (void)out_rate;
    if (err) *err = r;
    if (r != SVGM_OK) return 0;
    total = ALIGN_UP(sizeof(svgm_player), 16);
    total += ALIGN_UP((size_t)(ps.memb ? rd32(ps.memb) : 0) * sizeof(svgm_bank_view), 16);
    for (i = 0; i < ps.chip_count; i++) {
        svgm_chip_desc_t c;
        read_chip_desc(ps.chip + i * 16, &c);
        total += ALIGN_UP(backend_or_null(c.chip_type)->state_size(&c), 16);
    }
    return total;
}

static const svgm_bank_view *resolve_bank(void *ctx, uint16_t bank_id)
{
    svgm_player *p = (svgm_player *)ctx;
    uint32_t i;
    for (i = 0; i < p->memb_count; i++)
        if (rd16(p->memb_desc + i * 24) == bank_id) return &p->banks[i];
    return NULL;
}

static int32_t db_q8_to_q12(int16_t q8)
{
    double g = pow(10.0, (q8 / 256.0) / 20.0);
    return (int32_t)(g * 4096.0 + 0.5);
}

svgm_result svgm_player_init(void *mem, size_t mem_size, const void *data, size_t size,
                             uint32_t out_rate, svgm_player **out)
{
    parsed ps;
    svgm_player *p;
    uint8_t *cur;
    uint32_t i;
    svgm_result r = parse((const uint8_t *)data, size, &ps);
    if (r != SVGM_OK) return r;
    if (!mem || mem_size < svgm_player_mem_size(data, size, out_rate, NULL)) return SVGM_ERR_NOMEM;
    if (out_rate < 8000 || out_rate > 192000) return SVGM_ERR_RANGE;
    memset(mem, 0, mem_size);
    p = (svgm_player *)mem;
    cur = (uint8_t *)mem + ALIGN_UP(sizeof(svgm_player), 16);
    p->file = (const uint8_t *)data;
    p->size = size;
    p->out_rate = out_rate;
    p->tick_num = ps.tick_num;
    p->tick_den = ps.tick_den;
    p->trck = ps.trck; p->trck_count = ps.trck_count;
    p->meta = ps.meta; p->meta_size = ps.meta_size;
    p->seek = ps.seek; p->seek_count = ps.seek_count;
    p->lane = ps.lane; p->lane_size = ps.lane_size;
    p->cur_track = -1;
    p->finished = 1;

    if (ps.memb) {
        p->memb_count = rd32(ps.memb);
        p->memb_desc = ps.memb + 8;
        p->banks = (svgm_bank_view *)cur;
        cur += ALIGN_UP((size_t)p->memb_count * sizeof(svgm_bank_view), 16);
        for (i = 0; i < p->memb_count; i++) {
            const uint8_t *e = p->memb_desc + i * 24;
            p->banks[i].data = p->file + rd32(e + 8);
            p->banks[i].len = rd32(e + 12);
            p->banks[i].mem_type = e[3];
        }
    }
    p->resolver.get = resolve_bank;
    p->resolver.ctx = p;

    memset(p->slot_to_chip, 0xFF, sizeof(p->slot_to_chip));
    for (i = 0; i < ps.chip_count; i++) {
        p->chip_count = i + 1;
        chip_inst *c = &p->chips[i];
        read_chip_desc(ps.chip + i * 16, &c->desc);
        c->ops = backend_or_null(c->desc.chip_type);
        c->state = cur;
        cur += ALIGN_UP(c->ops->state_size(&c->desc), 16);
        if (c->ops->init(c->state, &c->desc, out_rate, &p->resolver) != 0) {
            p->chip_count = i;                 /* release the chips already set up */
            svgm_player_release(p);
            return SVGM_ERR_CHIP;
        }
        p->slot_to_chip[c->desc.slot_id] = (uint8_t)i;
        c->gain_l = c->gain_r = 4096;
    }
    for (i = 0; i < ps.mixr_count; i++) {
        const uint8_t *m = ps.mixr + i * 12;
        uint8_t ci = p->slot_to_chip[m[0]];
        int pan = (int8_t)m[1];
        int32_t g;
        if (ci == 0xFF) continue;
        g = db_q8_to_q12((int16_t)rd16(m + 2));
        p->chips[ci].gain_l = pan > 0 ? g * (127 - pan) / 127 : g;
        p->chips[ci].gain_r = pan < 0 ? g * (127 + pan) / 127 : g;
        if (rd16(m + 4)) /* LPF: a = 1 - exp(-2*pi*fc/fs) */
            p->chips[ci].lpf_a = (int32_t)(32768.0 * (1.0 - exp(-6.283185307 * rd16(m + 4) / out_rate)));
        if (rd16(m + 6)) /* HPF: a = exp(-2*pi*fc/fs) */
            p->chips[ci].hpf_a = (int32_t)(32768.0 * exp(-6.283185307 * rd16(m + 6) / out_rate));
    }
    *out = p;
    return SVGM_OK;
}

svgm_result svgm_player_create(const void *data, size_t size, uint32_t out_rate, svgm_player **out)
{
    svgm_result r;
    size_t need = svgm_player_mem_size(data, size, out_rate, &r);
    void *mem;
    if (r != SVGM_OK) return r;
    mem = malloc(need);
    if (!mem) return SVGM_ERR_NOMEM;
    r = svgm_player_init(mem, need, data, size, out_rate, out);
    if (r != SVGM_OK) free(mem);
    return r;
}

void svgm_player_release(svgm_player *p)
{
    if (!p) return;
    for (uint32_t i = 0; i < p->chip_count; i++)
        if (p->chips[i].ops && p->chips[i].ops->destroy) p->chips[i].ops->destroy(p->chips[i].state);
    p->chip_count = 0;
}

void svgm_player_destroy(svgm_player *p) { svgm_player_release(p); free(p); }

uint32_t svgm_track_count(const svgm_player *p) { return p->trck_count; }

const char *svgm_meta(const svgm_player *p, uint16_t track, const char *key, uint16_t *len)
{
    uint32_t off = 0;
    size_t klen = strlen(key);
    while (p->meta && off + 8 <= p->meta_size) {
        const uint8_t *e = p->meta + off;
        uint16_t t = rd16(e), kl = rd16(e + 2), vl = rd16(e + 4);
        uint32_t esz = (uint32_t)ALIGN_UP(8u + kl + vl, 4);
        if (off + 8 + kl + vl > p->meta_size) break;
        if (t == track && kl == klen && !memcmp(e + 8, key, klen)) {
            if (len) *len = vl;
            return (const char *)(e + 8 + kl);
        }
        off += esz;
    }
    if (len) *len = 0;
    return NULL;
}

static double ticks_to_sec(const svgm_player *p, uint64_t ticks)
{
    return (double)ticks * p->tick_den / p->tick_num;
}

svgm_result svgm_track_info_get(const svgm_player *p, uint32_t index, svgm_track_info *info)
{
    const uint8_t *t;
    if (index >= p->trck_count) return SVGM_ERR_RANGE;
    t = p->trck + index * 32;
    info->track_id = rd16(t);
    info->track_type = t[2];
    info->total_ticks = rd32(t + 16);
    info->loop_ticks = rd32(t + 20);
    info->intro_seconds = ticks_to_sec(p, info->total_ticks - info->loop_ticks);
    info->loop_seconds = ticks_to_sec(p, info->loop_ticks);
    info->title = svgm_meta(p, rd16(t + 30), "title", &info->title_len);
    return SVGM_OK;
}

/* ------------------------------------------------------------- scheduling */

static uint32_t chan_count(const chip_inst *c)
{
    if (svgm_backend_abi(c->ops) < 3 || !c->ops->channel_count || !c->ops->set_channel_mute) return 0;
    return c->ops->channel_count(&c->desc);
}

static void chip_write(svgm_player *p, uint8_t slot, uint16_t reg, uint8_t val)
{
    uint8_t ci = p->slot_to_chip[slot];
    if (ci == 0xFF) return;
    if (!((p->idle_mask >> ci) & 1)) p->chips[ci].ops->write(p->chips[ci].state, reg, val);
    if (p->write_tap)   /* idle chips are still reported: a stream reader needs no emulation */ p->write_tap(p->write_tap_user, ci, reg, val, p->position);
}

static void add_wait(svgm_player *p, uint64_t ticks)
{
    uint64_t r, q = muldiv(ticks, (uint64_t)p->out_rate * p->tick_den, p->tick_num, &r);
    r += p->tick_frac;
    if (r >= p->tick_num) { r -= p->tick_num; q++; }
    p->pending_frames += q;
    p->tick_frac = r;
}

svgm_result svgm_start_track(svgm_player *p, uint32_t index, uint32_t loops, double fade_seconds)
{
    const uint8_t *t;
    uint32_t i, lo;
    if (index >= p->trck_count) return SVGM_ERR_RANGE;
    t = p->trck + index * 32;
    for (i = 0; i < p->chip_count; i++) {
        p->chips[i].ops->reset(p->chips[i].state);
        if (p->chan_mute[i] && chan_count(&p->chips[i]))     /* a core may forget it on reset */
            p->chips[i].ops->set_channel_mute(p->chips[i].state, p->chan_mute[i]);
    }
    /* preload banks into chips that own memory (S-DSP ARAM etc.) */
    if (rd32(t + 24) && rd16(t + 28)) {
        const uint8_t *lst = p->file + rd32(t + 24);
        for (i = 0; i < rd16(t + 28) && lst + 2 * i + 2 <= p->file + p->size; i++) {
            uint16_t id = rd16(lst + 2 * i);
            uint32_t b;
            for (b = 0; b < p->memb_count; b++) {
                const uint8_t *e = p->memb_desc + b * 24;
                uint8_t ci;
                if (rd16(e) != id) continue;
                ci = p->slot_to_chip[e[2]];
                if (ci != 0xFF && p->chips[ci].ops->mem_write)
                    p->chips[ci].ops->mem_write(p->chips[ci].state, rd32(e + 4), p->banks[b].data, p->banks[b].len);
            }
        }
    }
    p->cur_track = (int32_t)index;
    p->s_begin = p->s_pos = p->file + rd32(t + 4);
    p->s_end = p->s_begin + rd32(t + 8);
    lo = rd32(t + 12);
    p->s_loop = (lo == SVGM_NO_LOOP || lo >= rd32(t + 8)) ? NULL : p->s_begin + lo;
    p->active_slot = 0;
    p->call_depth = 0;
    p->cur_bank = NULL;
    p->cur_pos = 0;
    p->tick_frac = 0;
    p->pending_frames = 0;
    p->loops_wanted = loops;
    p->loops_done = 0;
    p->fade_frames = (uint64_t)(fade_seconds > 0 ? fade_seconds * p->out_rate : 0);
    p->fade_left = 0;
    p->fading = 0;
    p->finished = 0;
    p->position = 0;
    for (i = 0; i < p->chip_count; i++) {     /* no click from the previous track's filter state */
        chip_inst *c = &p->chips[i];
        c->lp_l = c->lp_r = c->hp_l = c->hp_r = c->hx_l = c->hx_r = 0;
        c->pl_l = c->pl_r = c->ph_l = c->ph_r = c->phx_l = c->phx_r = 0;
    }
    p->out_l = p->out_r = 0;
    return SVGM_OK;
}

uint64_t svgm_length_frames(const svgm_player *p)
{
    const uint8_t *t;
    uint64_t ticks;
    if (p->cur_track < 0) return 0;
    t = p->trck + p->cur_track * 32;
    if (rd32(t + 20) && p->s_loop && p->loops_wanted == 0) return 0;
    ticks = rd32(t + 16);
    if (rd32(t + 20) && p->s_loop) ticks += (uint64_t)rd32(t + 20) * (p->loops_wanted - 1);
    return muldiv(ticks, (uint64_t)p->out_rate * p->tick_den, p->tick_num, NULL) + p->fade_frames;
}

uint64_t svgm_position_frames(const svgm_player *p) { return p->position; }

void svgm_set_mute_mask(svgm_player *p, uint32_t mask) { p->mute_mask = mask; }
void svgm_set_idle_mask(svgm_player *p, uint32_t mask) { p->idle_mask = mask; }

uint32_t svgm_chip_count(const svgm_player *p) { return p->chip_count; }


svgm_result svgm_chip_info_get(const svgm_player *p, uint32_t index, svgm_chip_info *info)
{
    const chip_inst *c;
    if (index >= p->chip_count || !info) return SVGM_ERR_RANGE;
    c = &p->chips[index];
    info->chip_type = c->desc.chip_type;
    info->slot_id = c->desc.slot_id;
    info->clock_hz = c->desc.clock_hz;
    info->rev_flags = c->desc.rev_flags;
    info->backend = c->ops->name;
    info->channels = chan_count(c);
    info->supported = c->ops != &null_ops;
    return SVGM_OK;
}

svgm_result svgm_set_channel_mute(svgm_player *p, uint32_t chip, uint32_t mask)
{
    chip_inst *c;
    if (chip >= p->chip_count) return SVGM_ERR_RANGE;
    c = &p->chips[chip];
    if (!chan_count(c)) return SVGM_ERR_CHIP;
    p->chan_mute[chip] = mask;
    c->ops->set_channel_mute(c->state, mask);
    return SVGM_OK;
}

/* ---- LANE: music channels of a track (annotation; see SVGM_FORMAT.md) ---- */
static const uint8_t *lane_block(const svgm_player *p, uint32_t track, uint32_t which, uint32_t *names_off)
{
    uint32_t off = 0, seen = 0;
    if (!p->lane) return NULL;
    while (off + 8 <= p->lane_size) {
        const uint8_t *b = p->lane + off;
        uint32_t nl = b[3], ne = rd32(b + 4), q = off + 8;
        for (uint32_t i = 0; i < nl && q < p->lane_size; i++) q += 1u + p->lane[q];
        q = (q + 3) & ~3u;
        if ((uint64_t)q + (uint64_t)ne * 12 > p->lane_size) return NULL;
        if (rd16(b) == track && seen++ == which) { if (names_off) *names_off = q; return b; }
        off = q + ne * 12;
    }
    return NULL;
}

uint32_t svgm_lane_sets(const svgm_player *p, uint32_t track)
{
    uint32_t n = 0;
    while (lane_block(p, track, n, NULL)) n++;
    return n;
}

uint32_t svgm_lane_info(const svgm_player *p, uint32_t track, uint32_t set, uint8_t *slot, uint32_t *events)
{
    const uint8_t *b = lane_block(p, track, set, NULL);
    if (!b) { if (events) *events = 0; return 0; }
    if (slot) *slot = b[2];
    if (events) *events = rd32(b + 4);
    return b[3];
}

const char *svgm_lane_name(const svgm_player *p, uint32_t track, uint32_t set, uint32_t lane, uint8_t *len)
{
    const uint8_t *b = lane_block(p, track, set, NULL);
    const uint8_t *q;
    if (!b || lane >= b[3]) { if (len) *len = 0; return NULL; }
    q = b + 8;
    for (uint32_t i = 0; i < lane; i++) q += 1u + q[0];
    if (len) *len = q[0];
    return (const char *)q + 1;
}

svgm_result svgm_lane_event_get(const svgm_player *p, uint32_t track, uint32_t set, uint32_t index, svgm_lane_event *ev)
{
    uint32_t names_off = 0;
    const uint8_t *b = lane_block(p, track, set, &names_off), *e;
    if (!b || index >= rd32(b + 4) || !ev) return SVGM_ERR_RANGE;
    e = p->lane + names_off + index * 12;
    ev->tick = rd32(e);
    ev->lane = e[4];
    ev->kind = e[5];
    ev->vol = e[6];
    ev->inst = e[7];
    ev->note = (int16_t)rd16(e + 8);
    return SVGM_OK;
}

uint64_t svgm_ticks_to_frames(const svgm_player *p, uint64_t ticks)
{
    return muldiv(ticks, (uint64_t)p->out_rate * p->tick_den, p->tick_num, NULL);
}

void svgm_set_write_tap(svgm_player *p, svgm_write_tap_fn fn, void *user) { p->write_tap = fn; p->write_tap_user = user; }
void svgm_set_mem_tap(svgm_player *p, svgm_mem_tap_fn fn, void *user) { p->mem_tap = fn; p->mem_tap_user = user; }
void svgm_set_chip_tap(svgm_player *p, svgm_chip_tap_fn fn, void *user) { p->chip_tap = fn; p->chip_tap_user = user; }

/* Each chip gets the analog stage of its own console, so a file with several systems (UltimaChip:
   S-DSP + YM2612 + GB) filters only the chips the profile is about:
     MD1_VA4 / MD2: YM2612 and SN76489 through the Mega Drive output RC (~3.39 kHz / ~7.9 kHz);
     CONSOLE: every console's stage at once - Mega Drive Model 1 VA4, and the Game Boy output
              capacitor high-pass (DMG charge factor 0.999958 per 4.194 MHz cycle, ~28 Hz). */
void svgm_set_output_profile(svgm_player *p, svgm_out_profile prof)
{
    uint32_t c;
    p->out_lpf_a = 0;
    for (c = 0; c < p->chip_count; c++) {
        chip_inst *ci = &p->chips[c];
        uint16_t ty = ci->desc.chip_type;
        double lp = 0, hp = 0;
        if (ty == SVGM_CHIP_YM2612 || ty == SVGM_CHIP_SN76489)
            lp = prof == SVGM_OUT_MD1_VA4 || prof == SVGM_OUT_CONSOLE ? 3390.0 : prof == SVGM_OUT_MD2 ? 7900.0 : 0.0;
        if (ty == SVGM_CHIP_DMG_APU && prof == SVGM_OUT_CONSOLE) hp = 28.0;
        ci->pf_lpf_a = lp > 0 ? (int32_t)(32768.0 * (1.0 - exp(-6.283185307 * lp / p->out_rate))) : 0;
        ci->pf_hpf_a = hp > 0 ? (int32_t)(32768.0 * exp(-6.283185307 * hp / p->out_rate)) : 0;
    }
}

/* Called at END: decide whether to loop, fade or stop. */
static void on_end(svgm_player *p)
{
    if (p->s_loop) {
        p->loops_done++;
        p->s_pos = p->s_loop;
        if (p->loops_wanted && p->loops_done >= p->loops_wanted && !p->fading) {
            p->fading = 1;
            p->fade_left = p->fade_frames;
            if (!p->fade_frames) p->finished = 1;
        }
    } else {
        /* one-shot: let chips ring for the fade time, then stop */
        p->s_pos = p->s_end;
        if (!p->fading) {
            p->fading = 1;
            p->fade_left = p->fade_frames;
            p->pending_frames = p->fade_frames;
            if (!p->fade_frames) p->finished = 1;
        }
    }
}

/* Execute stream ops until a wait is scheduled or the track ends. */
static svgm_result run_stream(svgm_player *p)
{
    int guard = 0;
    while (!p->pending_frames && !p->finished) {
        const uint8_t *s;
        uint8_t op;
        while (p->call_depth && p->s_pos >= p->call_end[p->call_depth - 1]) {   /* return from CALL */
            p->call_depth--;
            p->s_pos = p->call_ret[p->call_depth];
        }
        s = p->s_pos;
        if (s >= p->s_end) {
            if (p->s_loop || !p->fading) on_end(p);
            if (p->s_pos >= p->s_end && p->fading && !p->pending_frames) {
                p->pending_frames = p->fade_left ? p->fade_left : 0;
                if (!p->pending_frames) p->finished = 1;
            }
            if (++guard > 4) { p->finished = 1; }
            continue;
        }
        op = *s++;
#define NEED(n) do { if (s + (n) > p->s_end) { p->finished = 1; return SVGM_ERR_STREAM; } } while (0)
        if (op <= SVGM_OP_WAIT_SHORT_LAST) add_wait(p, op + 1u);
        else if (op >= SVGM_OP_CURSOR_FIRST && op <= SVGM_OP_CURSOR_LAST) {
            if (p->cur_bank && p->cur_pos < p->cur_bank->len)
                chip_write(p, p->cur_slot, p->cur_reg, p->cur_bank->data[p->cur_pos]);
            p->cur_pos++;
            if (op & 15) add_wait(p, op & 15u);
        }
        else switch (op) {
        case SVGM_OP_WAIT_U8: NEED(1); add_wait(p, s[0] + 17u); s += 1; break;
        case SVGM_OP_WAIT_U16: NEED(2); add_wait(p, rd16(s)); s += 2; break;
        case SVGM_OP_WAIT_U32: NEED(4); add_wait(p, rd32(s)); s += 4; break;
        case SVGM_OP_SELECT_SLOT: NEED(1); p->active_slot = s[0]; s += 1; break;
        case SVGM_OP_WRITE_8: NEED(2); chip_write(p, p->active_slot, s[0], s[1]); s += 2; break;
        case SVGM_OP_WRITE_16: NEED(3); chip_write(p, p->active_slot, rd16(s), s[2]); s += 3; break;
        case SVGM_OP_WRITE_DIRECT_8: NEED(3); chip_write(p, s[0], s[1], s[2]); s += 3; break;
        case SVGM_OP_WRITE_DIRECT_16: NEED(4); chip_write(p, s[0], rd16(s + 1), s[3]); s += 4; break;
        case SVGM_OP_BURST_WRITE: {
            uint16_t reg; uint32_t cnt, i;
            NEED(3);
            reg = rd16(s); cnt = s[2] ? s[2] : 256u; s += 3;
            NEED(cnt);
            for (i = 0; i < cnt; i++) chip_write(p, p->active_slot, (uint16_t)(reg + i), s[i]);
            s += cnt;
            break;
        }
        case SVGM_OP_MEM_DMA: {
            uint16_t bank; uint32_t dst, boff, len, b;
            NEED(14);
            bank = rd16(s); dst = rd32(s + 2); boff = rd32(s + 6); len = rd32(s + 10); s += 14;
            for (b = 0; b < p->memb_count; b++) {
                uint8_t ci = p->slot_to_chip[p->active_slot];
                if (rd16(p->memb_desc + b * 24) != bank) continue;
                if (ci != 0xFF && p->chips[ci].ops->mem_write && (uint64_t)boff + len <= p->banks[b].len) {
                    if (!((p->idle_mask >> ci) & 1))
                        p->chips[ci].ops->mem_write(p->chips[ci].state, dst, p->banks[b].data + boff, len);
                    if (p->mem_tap) p->mem_tap(p->mem_tap_user, ci, dst, p->banks[b].data + boff, len, p->position);
                }
                break;
            }
            break;
        }
        case SVGM_OP_CURSOR_SET: {
            uint16_t bank;
            NEED(9);
            p->cur_slot = s[0];
            p->cur_reg = rd16(s + 1);
            bank = rd16(s + 3);
            p->cur_bank = resolve_bank(p, bank);
            p->cur_pos = rd32(s + 5);
            s += 9;
            break;
        }
        case SVGM_OP_CALL:
        case SVGM_OP_CALL_NEAR: {
            const uint8_t *tgt;
            uint32_t off, adv;
            uint16_t len;
            if (op == SVGM_OP_CALL) {
                NEED(6);
                off = rd32(s);
                len = rd16(s + 4);
                adv = 6;
            } else {
                uint32_t dist;
                NEED(3);
                dist = rd16(s);
                len = s[2];
                if (dist > (uint32_t)(s - 1 - p->s_begin)) { p->finished = 1; return SVGM_ERR_STREAM; }
                off = (uint32_t)(s - 1 - p->s_begin) - dist;
                adv = 3;
            }
            tgt = p->s_begin + off;
            if (p->call_depth >= SVGM_CALL_DEPTH || len == 0 || off > (uint32_t)(s - 1 - p->s_begin) ||
                len > (uint32_t)(s - 1 - tgt)) {
                p->finished = 1;
                return SVGM_ERR_STREAM;
            }
            p->call_ret[p->call_depth] = s + adv;
            p->call_end[p->call_depth] = tgt + len;
            p->call_depth++;
            s = tgt;
            break;
        }
        case SVGM_OP_LOOP_MARK: break;
        case SVGM_OP_SYNC_MARK: NEED(1); s += 1; break;
        case SVGM_OP_END:
            if (p->call_depth) { p->finished = 1; return SVGM_ERR_STREAM; }
            p->s_pos = s; on_end(p); continue;
        default:
            if (op >= SVGM_OP_EXT_FIRST && op <= SVGM_OP_EXT_LAST) {   /* len16 payload: skipped */
                NEED(2);
                NEED(2u + rd16(s));
                s += 2u + rd16(s);
                break;
            }
            p->finished = 1; return SVGM_ERR_STREAM;
        }
#undef NEED
        p->s_pos = s;
        guard = 0;
    }
    return SVGM_OK;
}

/* one-pole filters with a Q15 state (s), coefficient a in Q15: the output is rounded, the state keeps
   its fraction, so neither drifts off zero */
static int32_t lp1(int64_t *s, int32_t x, int32_t a)
{
    *s += ((((int64_t)x << 15) - *s) * a) >> 15;
    return (int32_t)((*s + 16384) >> 15);
}
static int32_t hp1(int64_t *s, int32_t *x1, int32_t x, int32_t a)
{
    *s = ((*s + ((int64_t)(x - *x1) << 15)) * a) >> 15;
    *x1 = x;
    return (int32_t)((*s + 16384) >> 15);
}

static void render_block(svgm_player *p, int16_t *out, uint32_t n)
{
    uint32_t c, i;
    memset(p->mixbuf, 0, n * 2 * sizeof(int32_t));
    for (c = 0; c < p->chip_count; c++) {
        chip_inst *ci = &p->chips[c];
        if ((p->idle_mask >> c) & 1) continue;
        if ((p->mute_mask & (1u << c)) && ci->ops->skip) { ci->ops->skip(ci->state, n); continue; }
        memset(p->chipbuf, 0, n * 2 * sizeof(int32_t));
        ci->ops->render(ci->state, p->chipbuf, n);
        if (p->mute_mask & (1u << c)) continue;
        if (ci->lpf_a || ci->hpf_a) {
            for (i = 0; i < n; i++) {
                int32_t l = p->chipbuf[2 * i], r = p->chipbuf[2 * i + 1];
                if (ci->lpf_a) { l = lp1(&ci->lp_l, l, ci->lpf_a); r = lp1(&ci->lp_r, r, ci->lpf_a); }
                if (ci->hpf_a) { l = hp1(&ci->hp_l, &ci->hx_l, l, ci->hpf_a); r = hp1(&ci->hp_r, &ci->hx_r, r, ci->hpf_a); }
                p->chipbuf[2 * i] = l; p->chipbuf[2 * i + 1] = r;
            }
        }
        if (ci->pf_lpf_a || ci->pf_hpf_a) {
            for (i = 0; i < n; i++) {
                int32_t l = p->chipbuf[2 * i], r = p->chipbuf[2 * i + 1];
                if (ci->pf_lpf_a) { l = lp1(&ci->pl_l, l, ci->pf_lpf_a); r = lp1(&ci->pl_r, r, ci->pf_lpf_a); }
                if (ci->pf_hpf_a) { l = hp1(&ci->ph_l, &ci->phx_l, l, ci->pf_hpf_a); r = hp1(&ci->ph_r, &ci->phx_r, r, ci->pf_hpf_a); }
                p->chipbuf[2 * i] = l; p->chipbuf[2 * i + 1] = r;
            }
        }
        for (i = 0; i < n; i++) {
            p->chipbuf[2 * i] = (int32_t)(((int64_t)p->chipbuf[2 * i] * ci->gain_l) >> 12);
            p->chipbuf[2 * i + 1] = (int32_t)(((int64_t)p->chipbuf[2 * i + 1] * ci->gain_r) >> 12);
            p->mixbuf[2 * i] += p->chipbuf[2 * i];
            p->mixbuf[2 * i + 1] += p->chipbuf[2 * i + 1];
        }
        if (p->chip_tap) p->chip_tap(p->chip_tap_user, c, p->chipbuf, n, p->position);
    }
    for (i = 0; i < n; i++) {
        int32_t l = p->mixbuf[2 * i], r = p->mixbuf[2 * i + 1];
        if (p->out_lpf_a) { l = lp1(&p->out_l, l, p->out_lpf_a); r = lp1(&p->out_r, r, p->out_lpf_a); }
        if (p->fading && p->fade_frames) {
            uint64_t left = p->fade_left > i ? p->fade_left - i : 0;
            l = (int32_t)((int64_t)l * (int64_t)left / (int64_t)p->fade_frames);
            r = (int32_t)((int64_t)r * (int64_t)left / (int64_t)p->fade_frames);
        }
        if (out) {
            out[2 * i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
            out[2 * i + 1] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
        }
    }
}

uint32_t svgm_render(svgm_player *p, int16_t *out_lr, uint32_t frames)
{
    uint32_t done = 0;
    while (done < frames && !p->finished) {
        uint32_t n;
        if (!p->pending_frames) {
            run_stream(p);
            if (p->finished) break;
            if (!p->pending_frames) continue;
        }
        n = frames - done;
        if (n > SVGM_BLOCK) n = SVGM_BLOCK;
        if (n > p->pending_frames) n = (uint32_t)p->pending_frames;
        if (p->fading && p->fade_frames && n > p->fade_left) n = (uint32_t)p->fade_left;
        if (n == 0) { p->finished = 1; break; }
        render_block(p, out_lr ? out_lr + 2 * done : NULL, n);
        p->pending_frames -= n;
        p->position += n;
        done += n;
        if (p->fading && p->fade_frames) {
            p->fade_left -= n;
            if (!p->fade_left) p->finished = 1;
        }
    }
    return done;
}

/* Advance chips by n frames without mixing: uses backend skip() when present. */
static void skip_block(svgm_player *p, uint32_t n)
{
    uint32_t c;
    for (c = 0; c < p->chip_count; c++) {
        chip_inst *ci = &p->chips[c];
        if ((p->idle_mask >> c) & 1) continue;
        if (ci->ops->skip) ci->ops->skip(ci->state, n);
        else {
            uint32_t left = n;
            while (left) {
                uint32_t k = left > SVGM_BLOCK ? SVGM_BLOCK : left;
                ci->ops->render(ci->state, p->chipbuf, k);
                left -= k;
            }
        }
    }
}

/* Find the SEEK keyframe at or before 'tick' (see SVGM_FORMAT.md, chunk SEEK). */
static const uint8_t *find_keyframe(const svgm_player *p, uint64_t tick)
{
    const uint8_t *best = NULL;
    uint32_t i;
    if (!p->seek || p->cur_track < 0) return NULL;
    for (i = 0; i < p->seek_count; i++) {
        const uint8_t *k = p->seek + i * 16;
        if (rd16(k) != (uint16_t)p->cur_track) continue;
        if (rd32(k + 4) <= tick) best = k;
        else break; /* entries sorted by (track, tick) */
    }
    return best;
}

svgm_result svgm_seek(svgm_player *p, uint64_t frame)
{
    uint32_t loops = p->loops_wanted;
    double fade = (double)p->fade_frames / p->out_rate;
    const uint8_t *kf;
    svgm_result r;
    if (p->cur_track < 0) return SVGM_ERR_RANGE;
    /* Keyframe jump (first pass only; loop passes fall back to skipping). A keyframe restores
       every register and memory upload from a clean chip state, so the chips are reset first
       (start_track) even when jumping forward. */
    kf = p->loops_done == 0 || frame < p->position
         ? find_keyframe(p, muldiv(frame, p->tick_num, (uint64_t)p->out_rate * p->tick_den, NULL)) : NULL;
    if (kf) {
        uint64_t kf_tick = rd32(kf + 4);
        uint64_t kf_frame = muldiv(kf_tick, (uint64_t)p->out_rate * p->tick_den, p->tick_num, NULL);
        uint32_t kf_len = rd32(kf + 12), resume;
        const uint8_t *kf_data = p->file + rd32(kf + 8);
        if (kf_frame <= p->position && frame >= p->position) kf = NULL;   /* plain skip is closer */
        else if (kf_len < 4 || kf_data + kf_len > p->file + p->size) kf = NULL;
        else {
            resume = rd32(kf_data + kf_len - 4);
            if (resume > (uint32_t)(p->s_end - p->s_begin)) kf = NULL;
            else {
                const uint8_t *save_loop;
                const uint8_t *save_end;
                r = svgm_start_track(p, (uint32_t)p->cur_track, loops, fade);
                if (r != SVGM_OK) return r;
                save_end = p->s_end; save_loop = p->s_loop;
                /* replay the keyframe's restore stream (writes and memory uploads only) */
                p->call_depth = 0;
                p->s_pos = kf_data;
                p->s_end = kf_data + kf_len - 4;
                p->s_loop = NULL;
                while (p->s_pos < p->s_end) {
                    p->pending_frames = 0;
                    if (run_stream(p) != SVGM_OK || p->finished) break;
                }
                p->s_end = save_end;
                p->s_loop = save_loop;
                p->s_pos = p->s_begin + resume;
                p->call_depth = 0;
                p->pending_frames = 0;
                muldiv(kf_tick, (uint64_t)p->out_rate * p->tick_den, p->tick_num, &p->tick_frac);
                p->position = kf_frame;
                p->finished = 0;
                p->fading = 0;
            }
        }
    }
    if (!kf && frame < p->position) {
        r = svgm_start_track(p, (uint32_t)p->cur_track, loops, fade);
        if (r != SVGM_OK) return r;
    }
    /* fast skip: stream ops are executed, chips only advance time */
    while (p->position < frame && !p->finished) {
        uint32_t n;
        if (!p->pending_frames) {
            run_stream(p);
            if (p->finished) break;
            if (!p->pending_frames) continue;
        }
        n = (uint32_t)((frame - p->position) < p->pending_frames ? (frame - p->position) : p->pending_frames);
        if (n > 65536) n = 65536;
        skip_block(p, n);
        p->pending_frames -= n;
        p->position += n;
        if (p->fading && p->fade_frames) {
            if (n >= p->fade_left) { p->fade_left = 0; p->finished = 1; }
            else p->fade_left -= n;
        }
    }
    return SVGM_OK;
}
