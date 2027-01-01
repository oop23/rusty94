/*
 * SVGM (Super VGM) v0.1 — frozen binary contract.
 *
 * All multi-byte fields are little-endian. Every struct below is naturally
 * aligned and has no hidden padding (checked by the static asserts at the end).
 * See spec/SVGM_FORMAT.md for the prose specification.
 */
#ifndef SVGM_SPEC_H
#define SVGM_SPEC_H

#include <stdint.h>

#define SVGM_MAGIC            0x4D475653u /* "SVGM" read as LE uint32 */
#define SVGM_VERSION_0_1      0x0001u
#define SVGM_RAW_ALIGN        512u        /* FLASHCART_RAW sector alignment */

/* ---- Global header flags ------------------------------------------------ */
#define SVGM_FLAG_FLASHCART_RAW  (1u << 0) /* MEMB/STRM blobs start on 512-byte boundaries */
#define SVGM_FLAG_ZSTD_CHUNKS    (1u << 1) /* reserved in v0.1 (readers must reject) */
#define SVGM_FLAG_MULTI_TRACK    (1u << 2) /* album container: more than one TRCK entry */

/* ---- Chip types (CHIP manifest) ---------------------------------------- */
typedef enum {
    SVGM_CHIP_NONE       = 0x0000,
    /* FM / Sega / PC-98 */
    SVGM_CHIP_YM2612     = 0x0001, /* OPN2 / YM3438. reg16 = (port << 8) | reg */
    SVGM_CHIP_SN76489    = 0x0002, /* PSG. reg 0 = data byte, reg 1 = GG stereo */
    SVGM_CHIP_YM2203     = 0x0003,
    SVGM_CHIP_YM2608     = 0x0004,
    SVGM_CHIP_YM2151     = 0x0005,
    SVGM_CHIP_VRC7       = 0x0006, /* Konami VRC7 (OPLL derivative, NES) */
    SVGM_CHIP_YM2413     = 0x0007, /* OPLL */
    /* Nintendo / handheld */
    SVGM_CHIP_S_DSP      = 0x0010, /* SNES S-DSP: 128 regs + 64 KB ARAM */
    SVGM_CHIP_DMG_APU    = 0x0011, /* Game Boy APU. reg = $FF10-$FF3F & 0xFF; rev_flags 1 = CGB */
    SVGM_CHIP_DMG_PLUS   = 0x0012, /* reserved (virtual) */
    SVGM_CHIP_NES_2A03   = 0x0013, /* NES APU. reg = $4000-$4017 & 0xFF; MEM_DMA = DPCM at its CPU address */
    SVGM_CHIP_NES_FDS    = 0x0014, /* Famicom Disk System. reg = address - $4000 (0x23, 0x40-0x8A) */
    SVGM_CHIP_NES_N163   = 0x0015, /* Namco 163. reg 0x00-0x7F = internal RAM byte, 0x80 = $E000 */
    SVGM_CHIP_VRC6       = 0x0016, /* Konami VRC6: 2 pulse + saw. reg = ((addr>>12)-9)*4 + (addr&3) */
    SVGM_CHIP_MMC5       = 0x0017, /* Nintendo MMC5 audio. reg = address - $5000 (0x00-0x15) */
    SVGM_CHIP_SUNSOFT_5B = 0x0018, /* Sunsoft 5B (AY-3-8910 core). reg = AY register 0x00-0x0F */
    /* other retro */
    SVGM_CHIP_HUC6280    = 0x0020, /* PC Engine PSG. reg = PSG port 0-9 */
    SVGM_CHIP_SID_6581   = 0x0021, /* C64 SID. reg = $D400 + reg, 0x00-0x18 */
    SVGM_CHIP_SID_8580   = 0x0022,
    SVGM_CHIP_AY8910     = 0x0023, /* reserved */
    SVGM_CHIP_PS1_SPU    = 0x0024, /* PlayStation SPU. reg = byte offset from $1F801C00 (16-bit regs: low, then high byte) */
    SVGM_CHIP_GBA_APU    = 0x0025, /* Game Boy Advance sound: IO regs at their $0400xxxx offsets by width + FIFO cursors */
    SVGM_CHIP_NDS_SPU    = 0x0026, /* Nintendo DS SPU: regs at their $0400xxxx offsets by width, MEM_DMA = ARM7 memory */
    /* virtual chips (hybrid carts / MSU / Paprium) */
    SVGM_CHIP_GPCM       = 0x0100, /* generic multi-voice sampler, see GPCM map below; rev_flags bits 0-7 =
                                       voices the music uses (0 = all 32), e.g. a 4-channel MOD = 4 */
    SVGM_CHIP_STRM_AUD   = 0x0101, /* synchronised audio stem (reserved in v0.1) */
    SVGM_CHIP_RF5C68     = 0x0102  /* Ricoh RF5C68 / RF5C164 PCM (FM Towns, Mega CD); rev_flags 1 = RF5C164 */
} svgm_chip_type_t;

/* Sub-profile flags (CHIP.subprofile_flags) */
#define SVGM_SUB_GG_STEREO       (1u << 0)
#define SVGM_SUB_YM2612_LADDER   (1u << 1) /* YM2612 (discrete) DAC ladder effect; clear = YM3438 */
#define SVGM_SUB_OPNA_NO_ADPCM   (1u << 2)
#define SVGM_SUB_OPNA_NO_RHYTHM  (1u << 3)
#define SVGM_SUB_DMG_WAVE_4BIT   (1u << 4)
#define SVGM_SUB_DMG_CH3_NOISE   (1u << 5)

/* ---- Memory bank types (MEMB) ------------------------------------------- */
typedef enum {
    SVGM_MEM_ARAM_BRR    = 0x01,
    SVGM_MEM_PCM_U8      = 0x02, /* unsigned 8-bit PCM (0x80 = silence) */
    SVGM_MEM_PCM_S16     = 0x03, /* signed 16-bit LE PCM */
    SVGM_MEM_ADPCM       = 0x04,
    SVGM_MEM_DPCM        = 0x05,
    SVGM_MEM_WAVE_RAM    = 0x06,
    SVGM_MEM_PCM_S8      = 0x07, /* signed 8-bit PCM */
    SVGM_MEM_PCM_U4      = 0x08, /* unsigned 4-bit PCM, high nibble first */
    SVGM_MEM_STREAM_FLAC = 0x10, /* reserved */
    SVGM_MEM_STREAM_PCM  = 0x11, /* reserved */
    SVGM_MEM_OPAQUE      = 0xF0  /* archival payload, never played (e.g. original song data) */
} svgm_mem_type_t;

/* ---- 1. Global header: 32 bytes ---------------------------------------- */
typedef struct {
    uint32_t magic;            /* SVGM_MAGIC */
    uint16_t version;          /* SVGM_VERSION_0_1 */
    uint16_t flags;            /* SVGM_FLAG_* */
    uint32_t tick_rate_num;    /* time base: ticks per second = num / den */
    uint32_t tick_rate_den;
    uint32_t chunk_count;      /* number of top-level chunks */
    uint32_t toc_offset;       /* 0 in v0.1 (sequential scan) */
    uint32_t total_file_size;
    uint32_t reserved;
} svgm_header_t;

/* ---- 2. Chunk header: 16 bytes ------------------------------------------ */
/* FourCC ids: CHIP, MIXR, MEMB, TRCK, STRM, META, SEEK, PLST */
typedef struct {
    char     id[4];
    uint32_t size;             /* payload bytes after this header */
    uint32_t flags;            /* bit0: zstd (reserved), bit1: payload blobs 512-aligned */
    uint32_t reserved;
} svgm_chunk_hdr_t;

#define SVGM_CHUNK_F_ZSTD     (1u << 0)
#define SVGM_CHUNK_F_ALIGNED  (1u << 1)

/* ---- 3. CHIP entry: 16 bytes (payload = N entries) ---------------------- */
typedef struct {
    uint8_t  slot_id;          /* unique 0..254 (0xFF reserved = "shared") */
    uint8_t  bus_hint;         /* 0 auto, 1 prefer silicon, 2 prefer FPGA */
    uint16_t chip_type;        /* svgm_chip_type_t */
    uint32_t clock_hz;
    uint32_t rev_flags;        /* silicon variant */
    uint32_t subprofile_flags; /* SVGM_SUB_* */
} svgm_chip_desc_t;

/* ---- 4. MIXR entry: 12 bytes (payload = N entries) ---------------------- */
typedef struct {
    uint8_t  slot_id;
    int8_t   pan;              /* -127 L .. 0 C .. +127 R (applied on top of chip stereo) */
    int16_t  gain_q8;          /* gain in dB, Q8.8 signed */
    uint16_t lpf_hz;           /* 0 = none */
    uint16_t hpf_hz;           /* 0 = none */
    uint8_t  filter_model;     /* 0 ideal 1st-order */
    uint8_t  flags;            /* bit0: bypass LPF on hardware */
    uint16_t reserved;
} svgm_mixr_entry_t;

/* ---- 5. MEMB: payload = svgm_memb_table_t + N descriptors + blobs ------- */
typedef struct {
    uint32_t count;
    uint32_t reserved;
} svgm_memb_table_t;

typedef struct {
    uint16_t bank_id;          /* referenced by GPCM BANK regs, MEM_DMA and TRCK preload */
    uint8_t  target_slot;      /* slot that owns it, 0xFF = shared */
    uint8_t  mem_type;         /* svgm_mem_type_t */
    uint32_t dst_addr;         /* default load address in chip memory (ARAM etc.) */
    uint32_t data_offset;      /* absolute file offset; inside this MEMB chunk */
    uint32_t data_len;
    uint64_t xxh3_64;          /* XXH3-64 of the blob (dedup key for merge); 0 = not computed */
} svgm_memb_desc_t;

/* ---- 6. TRCK: payload = N entries of 32 bytes --------------------------- */
typedef struct {
    uint16_t track_id;
    uint8_t  track_type;       /* 0 BGM, 1 jingle, 2 SFX, 3 bonus */
    uint8_t  flags;
    uint32_t strm_offset;      /* absolute file offset of this track's stream (inside a STRM chunk) */
    uint32_t strm_len;
    uint32_t loop_offset;      /* relative to strm_offset; 0xFFFFFFFF = no loop */
    uint32_t total_ticks;      /* intro + one loop body */
    uint32_t loop_ticks;       /* length of loop body (0 = no loop) */
    uint32_t init_memb_offset; /* absolute offset of uint16 bank_id list, 0 if none */
    uint16_t init_memb_count;
    uint16_t meta_index;       /* index used by META entries (normally == TRCK index) */
} svgm_trck_entry_t;

#define SVGM_NO_LOOP 0xFFFFFFFFu
#define SVGM_CALL_DEPTH 4   /* fixed return stack: a player needs 4 x (return, end) registers */

/* ---- 7. META: payload = sequence of entries, each padded to 4 bytes ----- */
typedef struct {
    uint16_t track;            /* meta_index, 0xFFFF = whole file / album */
    uint16_t key_len;
    uint16_t val_len;
    uint16_t reserved;
    /* followed by key_len bytes UTF-8 key, val_len bytes UTF-8 value, pad to 4 */
} svgm_meta_entry_t;

#define SVGM_META_ALBUM 0xFFFFu

/* ---- 8. SEEK: payload = N keyframe entries of 16 bytes (optional) -------- */
/* Sorted by (track, tick). A keyframe blob is a stream of write/select/burst
 * ops that restores all chip registers (incl. GPCM V_POS) as they are at
 * 'tick', followed by a uint32 resume offset relative to the track's
 * strm_offset. No waits / END inside a keyframe. Lets low-power players seek
 * in O(1) without replaying the stream. */
typedef struct {
    uint16_t track;            /* TRCK index */
    uint16_t reserved;
    uint32_t tick;
    uint32_t kf_offset;        /* absolute */
    uint32_t kf_len;           /* includes the trailing uint32 resume offset */
} svgm_seek_entry_t;

/* ---- Stream opcodes (STRM) ---------------------------------------------- */
enum {
    SVGM_OP_WAIT_SHORT_FIRST = 0x00, /* 0x00..0x0F: wait op+1 ticks */
    SVGM_OP_WAIT_SHORT_LAST  = 0x0F,
    SVGM_OP_WAIT_U8          = 0x10, /* u8: wait u8+17 ticks */
    SVGM_OP_WAIT_U16         = 0x11, /* u16 */
    SVGM_OP_WAIT_U32         = 0x12, /* u32 */
    SVGM_OP_SELECT_SLOT      = 0x20, /* slot */
    SVGM_OP_WRITE_8          = 0x21, /* reg8 val8 -> active slot */
    SVGM_OP_WRITE_16         = 0x22, /* reg16 val8 -> active slot */
    SVGM_OP_WRITE_DIRECT_8   = 0x23, /* slot reg8 val8 */
    SVGM_OP_BURST_WRITE      = 0x24, /* reg16 cnt data[cnt] (cnt 0 = 256), regs reg16.. */
    SVGM_OP_WRITE_DIRECT_16  = 0x25, /* slot reg16 val8 */
    SVGM_OP_CURSOR_SET       = 0x29, /* slot reg16 bank16 pos32: bank cursor for 0x80-0x8F */
    SVGM_OP_MEM_DMA          = 0x30, /* bank16 dst32 off32 len32 -> active slot memory */
    SVGM_OP_CALL             = 0x31, /* off32 len16: execute len bytes of this track's stream at off
                                        (relative to strm_offset, entirely before this op), then return.
                                        Max nesting SVGM_CALL_DEPTH; no END inside a called block. */
    SVGM_OP_CALL_NEAR        = 0x32, /* dist16 len8: as CALL, target = (this op's offset - dist), 1..255 bytes */
    SVGM_OP_LOOP_MARK        = 0x40, /* informational */
    SVGM_OP_CURSOR_FIRST     = 0x80, /* 0x80..0x8F: write the cursor's next bank byte to its slot/reg, */
    SVGM_OP_CURSOR_LAST      = 0x8F, /*             then wait (op & 15) ticks (DAC / PCM streams, 1 byte each) */
    SVGM_OP_SYNC_MARK        = 0x41, /* u8 user marker */
    SVGM_OP_EXT_FIRST        = 0xE0, /* 0xE0..0xFE: extension ops, len16 + payload[len]. A reader that */
    SVGM_OP_EXT_LAST         = 0xFE, /* does not know one skips it, so new ops never break old players */
    SVGM_OP_END              = 0xFF  /* end of track: jump to loop or stop */
};

/* ---- GPCM virtual sampler register map (reg16) -------------------------- */
/* Voice v (0..31) occupies regs v*0x40 .. v*0x40+0x3F. Multi-byte values LE. */
#define SVGM_GPCM_MAX_VOICES   32
#define SVGM_GPCM_VOICE_STRIDE 0x40
#define SVGM_GPCM_V_CTRL       0x00 /* bit0 key (1 = start/restart, 0 = off), bit1 loop,
                                       bit2 hard off (with bit0 = 0: fast "cut" release instead of RR) */
#define SVGM_GPCM_V_FORMAT     0x01 /* 0 = use bank mem_type, else svgm_mem_type_t override */
#define SVGM_GPCM_V_BANK       0x02 /* u16 bank_id */
#define SVGM_GPCM_V_START      0x04 /* u32 start frame inside bank */
#define SVGM_GPCM_V_LENGTH     0x08 /* u32 length in frames */
#define SVGM_GPCM_V_LOOP       0x0C /* u32 loop start, relative to START */
#define SVGM_GPCM_V_RATE       0x10 /* u32 playback rate in Hz, Q20.12 (up to ~1 MHz); legato-safe */
#define SVGM_GPCM_V_VOL_L      0x14 /* u8 linear 0..255 */
#define SVGM_GPCM_V_VOL_R      0x15 /* u8 linear 0..255 */
#define SVGM_GPCM_V_RELEASE    0x16 /* u8 release time in ms*4 (0 = instant cut), ENV_MODE 0 only */
#define SVGM_GPCM_V_INTERP     0x17 /* 0 none, 1 linear */
#define SVGM_GPCM_V_POS        0x18 /* u32 current frame (relative to START); write the MSB last
                                       to commit (used by SEEK keyframes) */
/* Envelope block. ENV_MODE 0: gate (instant on, linear RELEASE). ENV_MODE 1: ADSR on a 0..0x5FF
 * level, stepped ENV_RATE times a second (Paprium/DM-style, also fine for any sampler):
 *   key on -> ATTACK: +AR per step until 0x5FF, then HOLD for HOLD*6 steps. AR 0xFF: jump to the
 *   top and go on to HOLD at once. AR 0: jump to the top and stay there (no HOLD/DECAY phases)
 *   until key off. After HOLD: DECAY -DR down to SL*6, SUSTAIN for SUS*6 steps, then -D2R to 0.
 *   Key off: -RR to 0.
 *   Hard off: level = level/2 - 0x20 per step. Output gain = VOL * level / 0x5FF. */
#define SVGM_GPCM_V_ENV_MODE   0x1C /* u8 */
#define SVGM_GPCM_V_ENV_RATE   0x1E /* u16 envelope steps per second */
#define SVGM_GPCM_V_ENV_AR     0x20 /* u8 */
#define SVGM_GPCM_V_ENV_HOLD   0x21 /* u8 (x6 steps) */
#define SVGM_GPCM_V_ENV_DR     0x22 /* u8 */
#define SVGM_GPCM_V_ENV_SL     0x23 /* u8 (x6 level) */
#define SVGM_GPCM_V_ENV_SUS    0x24 /* u8 (x6 steps) */
#define SVGM_GPCM_V_ENV_D2R    0x25 /* u8 */
#define SVGM_GPCM_V_ENV_RR     0x26 /* u8 */
/* Envelope state, writable so SEEK keyframes can resume a voice mid-envelope (write after key on):
 * ENV_STATE 0 off,1 attack,2 hold,3 decay,4 sustain,5 decay2,6 release,7 cut. 16-bit values commit
 * on the MSB write. */
#define SVGM_GPCM_V_ENV_STATE  0x28 /* u8 */
#define SVGM_GPCM_V_ENV_LEVEL  0x2A /* u16 0..0x5FF */
#define SVGM_GPCM_V_ENV_CNT    0x2C /* u16 */
#define SVGM_GPCM_MASTER_VOL   0x800 /* u8 */

/* ---- Layout checks ------------------------------------------------------ */
#if defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(svgm_header_t) == 32, "header");
_Static_assert(sizeof(svgm_chunk_hdr_t) == 16, "chunk");
_Static_assert(sizeof(svgm_chip_desc_t) == 16, "chip");
_Static_assert(sizeof(svgm_mixr_entry_t) == 12, "mixr");
_Static_assert(sizeof(svgm_memb_desc_t) == 24, "memb");
_Static_assert(sizeof(svgm_trck_entry_t) == 32, "trck");
_Static_assert(sizeof(svgm_meta_entry_t) == 8, "meta");
_Static_assert(sizeof(svgm_seek_entry_t) == 16, "seek");
#endif

#endif /* SVGM_SPEC_H */
