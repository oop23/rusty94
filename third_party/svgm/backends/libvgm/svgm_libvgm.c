/*
 * svgm_libvgm — SVGM chip backends on top of the sound cores of libvgm (ValleyBell).
 * One generic wrapper: any libvgm DEV_DEF becomes an svgm_chip_ops. The core runs at its own
 * native rate; this wrapper turns that into the player's rate (box average when the core runs
 * faster than the output, linear interpolation when slower).
 *
 * Built into libsvgm with SVGM_WITH_LIBVGM (SVGM_LIBVGM_BUILTIN), or as a module svgm_libvgm.dll
 * exporting svgm_backends_entry().
 *
 * Chips:
 *   Game Boy APU (0x0011) reg = $FF10-$FF3F & 0xFF (NR10.., wave RAM 0x30-0x3F); rev_flags bit 0 = CGB.
 *     MAME gb.c (BSD-3), built in.
 *   HuC6280 PSG (0x0020)  reg = PSG port 0-9. MAME core (BSD-3), built in. The Ootake core
 *     (REFERENCE when present) is only in the external module: its licence (Kitao Nakamura)
 *     forbids commercial use, so it never goes into libsvgm itself.
 */
#include <stdlib.h>
#include <string.h>
#include "../../libsvgm/include/svgm_backend.h"

#include "stdtype.h"
#include "emu/EmuStructs.h"
#ifdef EC_C6280_OOTAKE
#include "emu/cores/Ootake_PSG.h"
#endif
#include "emu/cores/c6280_mame.h"
#include "emu/cores/gb_mame.h"

#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT __attribute__((visibility("default")))
#endif

#define CHUNK 1            /* one native sample per Update: a write lands on the next sample, no buffered lead */

typedef struct {
    uint16_t chip;
    const DEV_DEF *def;
    uint32_t default_clock;
    int32_t gain_q8;          /* output scale to the SVGM nominal +-32767 per chip */
    uint32_t rev_mask;        /* CHIP rev_flags bits passed to the core as DEV_GEN_CFG flags */
} lv_entry;

typedef struct {
    const lv_entry *e;
    DEV_INFO di;
    DEVFUNC_WRITE_A8D8 w8;
    DEVFUNC_WRITE_BLOCK wblock;
    DEVFUNC_OPTMASK mute;
    uint32_t mute_mask;
    uint32_t native;          /* core sample rate */
    uint64_t step;            /* native samples per output frame, 32.32 */
    uint64_t pos;             /* fractional native position, 32.32 */
    DEV_SMPL bl[CHUNK], br[CHUNK];
    uint32_t avail, rd;       /* buffered native samples */
    int32_t prev_l, prev_r, cur_l, cur_r;
} lv_state;

static void *find_func(const DEV_DEF *def, uint8_t type, uint8_t rw)
{
    for (const DEVDEF_RWFUNC *f = def->rwFuncs; f && f->funcPtr; f++)
        if (f->funcType == type && f->rwType == rw) return f->funcPtr;
    return NULL;
}

static size_t lv_size(const svgm_chip_desc_t *d) { (void)d; return sizeof(lv_state); }

static int lv_init_entry(void *st, const lv_entry *e, const svgm_chip_desc_t *d, uint32_t out_rate)
{
    lv_state *s = (lv_state *)st;
    DEV_GEN_CFG cfg;
    memset(&cfg, 0, sizeof cfg);
    cfg.clock = d->clock_hz ? d->clock_hz : e->default_clock;
    cfg.srMode = DEVRI_SRMODE_NATIVE;
    cfg.smplRate = out_rate;
    cfg.flags = (UINT8)(d->rev_flags & e->rev_mask);
    s->e = e;
    if (e->def->Start(&cfg, &s->di) != 0) return -1;
    s->di.devDef = e->def;
    s->w8 = (DEVFUNC_WRITE_A8D8)find_func(e->def, RWF_REGISTER | RWF_WRITE, DEVRW_A8D8);
    s->wblock = (DEVFUNC_WRITE_BLOCK)find_func(e->def, RWF_MEMORY | RWF_WRITE, DEVRW_BLOCK);
    s->mute = (DEVFUNC_OPTMASK)find_func(e->def, RWF_CHN_MUTE | RWF_WRITE, DEVRW_ALL);
    if (e->def->Reset) e->def->Reset(s->di.dataPtr);
    s->native = s->di.sampleRate ? s->di.sampleRate : out_rate;
    s->step = ((uint64_t)s->native << 32) / out_rate;
    return 0;
}

static void lv_reset(void *st)
{
    lv_state *s = (lv_state *)st;
    if (s->e->def->Reset) s->e->def->Reset(s->di.dataPtr);
    s->avail = s->rd = 0;
    s->pos = 0;
    s->prev_l = s->prev_r = s->cur_l = s->cur_r = 0;
    if (s->mute) s->mute(s->di.dataPtr, s->mute_mask);
}

/* voices: HuC6280 6 channels, DMG 4 (the cores' own mute bit order) */
static uint32_t lv_channels(const svgm_chip_desc_t *d) { return d->chip_type == 0x0011 ? 4 : 6; }

static void lv_set_mute(void *st, uint32_t mask)
{
    lv_state *s = (lv_state *)st;
    s->mute_mask = mask;
    if (s->mute) s->mute(s->di.dataPtr, mask);
}

static void lv_write(void *st, uint16_t reg, uint8_t val)
{
    lv_state *s = (lv_state *)st;
    if (s->e->chip == 0x0011) {                  /* DMG: reg = $FF10-$FF3F & 0xFF, core offset from $FF10 */
        if (reg < 0x10 || reg > 0x3F) return;
        reg -= 0x10;
    }
    if (s->w8) s->w8(s->di.dataPtr, (uint8_t)reg, val);
}

static void lv_mem(void *st, uint32_t dst, const uint8_t *src, uint32_t len)
{
    lv_state *s = (lv_state *)st;
    if (s->wblock) s->wblock(s->di.dataPtr, dst, len, src);
}

/* next native sample (already scaled) */
static void pull(lv_state *s, int32_t *l, int32_t *r)
{
    if (s->rd == s->avail) {
        DEV_SMPL *o[2] = { s->bl, s->br };
        memset(s->bl, 0, sizeof s->bl);
        memset(s->br, 0, sizeof s->br);
        s->e->def->Update(s->di.dataPtr, CHUNK, o);
        s->avail = CHUNK; s->rd = 0;
    }
    *l = (int32_t)(((int64_t)s->bl[s->rd] * s->e->gain_q8) >> 8);
    *r = (int32_t)(((int64_t)s->br[s->rd] * s->e->gain_q8) >> 8);
    s->rd++;
}

static void lv_render(void *st, int32_t *lr, uint32_t frames)
{
    lv_state *s = (lv_state *)st;
    for (uint32_t i = 0; i < frames; i++) {
        uint64_t end = s->pos + s->step;
        uint32_t n = (uint32_t)(end >> 32);
        if (s->step >= (1ull << 32)) {
            /* core faster than the output: average the native samples of this frame
               (the partial first and last sample weighted by their share) */
            int64_t al = 0, ar = 0;
            uint32_t f0 = (uint32_t)(s->pos >> 16) & 0xFFFF;           /* part of cur already used */
            int32_t l, r;
            al += (int64_t)s->cur_l * (65536 - f0);
            ar += (int64_t)s->cur_r * (65536 - f0);
            for (uint32_t k = 1; k < n; k++) { pull(s, &l, &r); al += (int64_t)l << 16; ar += (int64_t)r << 16; }
            pull(s, &l, &r);
            s->cur_l = l; s->cur_r = r;
            {
                uint32_t f1 = (uint32_t)(end >> 16) & 0xFFFF;
                al += (int64_t)l * f1; ar += (int64_t)r * f1;   /* weights sum to step */
            }
            lr[2 * i]     += (int32_t)(al / (int64_t)(s->step >> 16));
            lr[2 * i + 1] += (int32_t)(ar / (int64_t)(s->step >> 16));
        } else {
            /* core slower than the output: linear interpolation */
            while (n--) {
                s->prev_l = s->cur_l; s->prev_r = s->cur_r;
                pull(s, &s->cur_l, &s->cur_r);
            }
            {
                int64_t fr = (int64_t)((end >> 16) & 0xFFFF);
                lr[2 * i]     += s->prev_l + (int32_t)(((int64_t)(s->cur_l - s->prev_l) * fr) >> 16);
                lr[2 * i + 1] += s->prev_r + (int32_t)(((int64_t)(s->cur_r - s->prev_r) * fr) >> 16);
            }
        }
        s->pos = end & 0xFFFFFFFFull;
    }
}

static void lv_destroy(void *st)
{
    lv_state *s = (lv_state *)st;
    if (s->e && s->e->def->Stop && s->di.dataPtr) s->e->def->Stop(s->di.dataPtr);
    free(s->di.linkDevs);
    s->di.dataPtr = NULL;
}

/* ---------------------------------------------------------------- chip table */
/* Levels matched to libgme's Hes_Apu (the HES reference), measured on Aero Blasters:
   Ootake x2.0, MAME x2.07. */
#ifdef EC_C6280_OOTAKE
static const lv_entry e_huc_ootake = { 0x0020, &devDef_C6280_Ootake, 3579545, 512, 0 };
#endif
static const lv_entry e_huc_mame   = { 0x0020, &devDef_C6280_MAME,   3579545, 530, 0 };
/* Game Boy APU (MAME gb.c, BSD-3). rev_flags bit 0 = CGB (CGB-04 behaviour). Level: libgme Gb_Apu. */
static const lv_entry e_dmg_mame   = { 0x0011, &devDef_GB_MAME,      4194304, 169, 1 };   /* x0.66: libgme level */

#define LV_OPS(var, entry, chip_id, name, tier) \
    static int var##_init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *b) \
    { (void)b; return lv_init_entry(st, &entry, d, out_rate); } \
    static const svgm_chip_ops var = { chip_id, name, lv_size, var##_init, lv_reset, lv_write, lv_mem, \
                                       lv_render, NULL, lv_destroy, tier, lv_channels, lv_set_mute };

#ifdef EC_C6280_OOTAKE
LV_OPS(ops_huc_ootake, e_huc_ootake, 0x0020, "HuC6280 PSG (libvgm Ootake)", SVGM_TIER_REFERENCE)
LV_OPS(ops_huc_mame, e_huc_mame, 0x0020, "HuC6280 PSG (libvgm MAME)", SVGM_TIER_LIGHT)
LV_OPS(ops_dmg_mame, e_dmg_mame, 0x0011, "Game Boy APU (libvgm MAME)", SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT)
static const svgm_chip_ops *const list[] = { &ops_huc_ootake, &ops_huc_mame, &ops_dmg_mame };
#else
/* without Ootake the MAME core serves both tiers */
LV_OPS(ops_huc_mame, e_huc_mame, 0x0020, "HuC6280 PSG (libvgm MAME)", SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT)
LV_OPS(ops_dmg_mame, e_dmg_mame, 0x0011, "Game Boy APU (libvgm MAME)", SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT)
static const svgm_chip_ops *const list[] = { &ops_huc_mame, &ops_dmg_mame };
#endif

const svgm_chip_ops *const *svgm_libvgm_list(uint32_t *count)
{
    *count = sizeof(list) / sizeof(list[0]);
    return list;
}

#ifndef SVGM_LIBVGM_BUILTIN
EXPORT int svgm_backends_entry(uint32_t host_abi, const svgm_chip_ops *const **out, uint32_t *count)
{
    if (host_abi != SVGM_BACKEND_ABI) return 1;
    *out = list;
    *count = sizeof(list) / sizeof(list[0]);
    return 0;
}
#endif
