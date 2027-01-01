/*
 * libsvgm chip backend interface (vtable). A backend renders one chip
 * instance at the player's output rate into an int32 stereo buffer.
 */
#ifndef SVGM_BACKEND_H
#define SVGM_BACKEND_H

#include <stddef.h>
#include <stdint.h>
#include "svgm_spec.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Read-only view of a memory bank, resolved by the player. */
typedef struct {
    const uint8_t *data;
    uint32_t len;
    uint8_t mem_type;
} svgm_bank_view;

/* Resolver given to backends that address MEMB banks directly (GPCM). */
typedef struct {
    const svgm_bank_view *(*get)(void *ctx, uint16_t bank_id);
    void *ctx;
} svgm_bank_resolver;

typedef struct svgm_chip_ops {
    uint16_t chip_type;
    const char *name;
    /* bytes of state needed (must be constant for a given desc) */
    size_t (*state_size)(const svgm_chip_desc_t *desc);
    /* initialise state in caller memory (zeroed beforehand) */
    int (*init)(void *st, const svgm_chip_desc_t *desc, uint32_t out_rate, const svgm_bank_resolver *banks);
    void (*reset)(void *st);
    void (*write)(void *st, uint16_t reg, uint8_t val);
    /* optional: memory upload (MEM_DMA) */
    void (*mem_write)(void *st, uint32_t dst, const uint8_t *src, uint32_t len);
    /* ADD n frames of output to lr (interleaved int32 stereo, nominal +-32767 per chip) */
    void (*render)(void *st, int32_t *lr, uint32_t frames);
    /* optional: advance time by n frames WITHOUT producing audio (cheap seek).
     * NULL = player renders into a scratch buffer instead. */
    void (*skip)(void *st, uint32_t frames);
    /* optional (ABI 2): release what init() allocated outside the state memory
       (wrapped third-party cores that malloc). Called once per successful init. */
    void (*destroy)(void *st);
    /* ABI 2: SVGM_TIER_* - what this implementation is for */
    uint32_t tier;
    /* ABI 3 (optional, NULL = chip-level only): per-voice muting, for per-channel scopes, solo
       and mute in players. channel_count gives the number of voices this core can mute, in the
       chip's own voice order (svgm_channel_name() names them); set_channel_mute takes a mask,
       bit n = voice n silent. Muting only changes the output, never the chip state. */
    uint32_t (*channel_count)(const svgm_chip_desc_t *desc);
    void (*set_channel_mute)(void *st, uint32_t mask);
} svgm_chip_ops;

/* Backend tiers. Several backends may serve one chip type; the host's preference
 * (svgm_set_backend_tier) picks among them, falling back to any other tier.
 *   REFERENCE: cycle-accurate / transistor-level cores for desktops (the default)
 *   LIGHT:     cheap integer cores for weak CPUs, handhelds, flashcarts
 *   HARDWARE:  drives real silicon or an FPGA core (no emulation at all) */
#define SVGM_TIER_REFERENCE 1u
#define SVGM_TIER_LIGHT     2u
#define SVGM_TIER_HARDWARE  4u

/* ABI version of svgm_chip_ops. Bump when the struct layout or semantics change.
 * 2: added destroy. 3: added channel_count / set_channel_mute. A module returns its list only when host_abi equals its own ABI. */
#define SVGM_BACKEND_ABI 3
/* the oldest module ABI the host still loads (its ops lack the ABI-3 fields) */
#define SVGM_BACKEND_ABI_MIN 2

/* Lookup: among the backends of the preferred tier, external (registered) ones first,
 * newest first, then the built-ins; then the same over the other tiers. */
const svgm_chip_ops *svgm_find_backend(uint16_t chip_type);
/* ABI the backend was built against (an ABI-2 module's ops end before the ABI-3 fields) */
uint32_t svgm_backend_abi(const svgm_chip_ops *ops);

/* An external backend module (DLL / .so) exports this, C linkage:
 *   int svgm_backends_entry(uint32_t host_abi, const svgm_chip_ops *const **list, uint32_t *count);
 * Return 0 and fill list/count when host_abi is supported, non-zero otherwise. */
typedef int (*svgm_backends_entry_fn)(uint32_t host_abi, const svgm_chip_ops *const **list, uint32_t *count);

#ifdef __cplusplus
}
#endif
#endif
