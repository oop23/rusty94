/*
 * libsvgm — public C11 API.
 *
 * Memory model: the caller owns the file image (it must stay valid while the
 * player lives). svgm_player_create() performs exactly one allocation; you can
 * avoid even that with svgm_player_mem_size() + svgm_player_init() on your own
 * buffer. svgm_render() never allocates.
 */
#ifndef SVGM_H
#define SVGM_H

#include <stddef.h>
#include <stdint.h>

/* SVGM_API: the core is shipped as svgm.dll / libsvgm.so with a stable C ABI.
 * Define SVGM_STATIC when linking the static library instead. */
#if defined(SVGM_STATIC)
#  define SVGM_API
#elif defined(_WIN32)
#  ifdef SVGM_BUILD_DLL
#    define SVGM_API __declspec(dllexport)
#  else
#    define SVGM_API __declspec(dllimport)
#  endif
#elif defined(__GNUC__)
#  define SVGM_API __attribute__((visibility("default")))
#else
#  define SVGM_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SVGM_OK = 0,
    SVGM_ERR_FORMAT = -1,    /* not an SVGM file / malformed */
    SVGM_ERR_VERSION = -2,   /* unsupported version or feature flag */
    SVGM_ERR_CHIP = -3,      /* chip cannot do it (a chip type without backend no longer fails a file: it plays silent) */
    SVGM_ERR_RANGE = -4,     /* bad index / offset out of file */
    SVGM_ERR_NOMEM = -5,
    SVGM_ERR_STREAM = -6     /* invalid opcode in stream */
} svgm_result;

typedef struct svgm_player svgm_player;

typedef struct {
    uint16_t track_id;
    uint8_t  track_type;
    uint32_t total_ticks;
    uint32_t loop_ticks;
    double   intro_seconds;  /* total_ticks - loop_ticks, in seconds */
    double   loop_seconds;   /* loop body in seconds (0 = no loop) */
    const char *title;       /* from META or NULL; points into the file image */
    uint16_t title_len;
} svgm_track_info;

/* Version of the library (major << 16 | minor << 8 | patch). */
SVGM_API uint32_t svgm_lib_version(void);

/* Quick check: returns 1 if the buffer starts with a supported SVGM header. */
SVGM_API int svgm_probe(const void *data, size_t size);

/* Bytes of player memory needed for this file at this output rate. */
SVGM_API size_t svgm_player_mem_size(const void *data, size_t size, uint32_t out_rate, svgm_result *err);
SVGM_API svgm_result svgm_player_init(void *mem, size_t mem_size, const void *data, size_t size,
                             uint32_t out_rate, svgm_player **out);

/* Release what the chip backends allocated on their own (wrapped third-party cores).
 * Call it before freeing memory set up with svgm_player_init(). */
/* Backend tier preference for players created afterwards: SVGM_TIER_REFERENCE (default,
 * cycle-accurate cores), SVGM_TIER_LIGHT (cheap cores) or SVGM_TIER_HARDWARE; a chip with no
 * backend of that tier falls back to any other. See svgm_backend.h. */
SVGM_API void svgm_set_backend_tier(uint32_t tier);
SVGM_API void svgm_player_release(svgm_player *p);
/* Convenience: one malloc. Destroy with svgm_player_destroy(). */
SVGM_API svgm_result svgm_player_create(const void *data, size_t size, uint32_t out_rate, svgm_player **out);
SVGM_API void svgm_player_destroy(svgm_player *p);

SVGM_API uint32_t svgm_track_count(const svgm_player *p);
SVGM_API svgm_result svgm_track_info_get(const svgm_player *p, uint32_t index, svgm_track_info *info);

/* Look up a META string. track = TRCK meta_index or 0xFFFF for album keys.
 * Returns pointer into the file image (NOT NUL-terminated) and sets *len. */
SVGM_API const char *svgm_meta(const svgm_player *p, uint16_t track, const char *key, uint16_t *len);

/* Start (or restart) a track. loops: how many times to play the loop body
 * after the intro before stopping (0 = loop forever). fade_seconds is applied
 * at the end of the last loop (ignored when looping forever). */
SVGM_API svgm_result svgm_start_track(svgm_player *p, uint32_t index, uint32_t loops, double fade_seconds);

/* Render interleaved stereo int16. Returns frames written; < frames at end. */
SVGM_API uint32_t svgm_render(svgm_player *p, int16_t *out_lr, uint32_t frames);

/* Total frames for the current track with the configured loops+fade (0 = endless). */
SVGM_API uint64_t svgm_length_frames(const svgm_player *p);
SVGM_API uint64_t svgm_position_frames(const svgm_player *p);

/* Seek by fast replay (register writes applied, audio discarded). */
SVGM_API svgm_result svgm_seek(svgm_player *p, uint64_t frame);

/* Mute mask over slot index order in the CHIP manifest (bit n = chip n). */
SVGM_API void svgm_set_mute_mask(svgm_player *p, uint32_t mask);
/* Idle mask (bit n = chip n): those chips are not emulated at all - no writes, no time, no
   output - so their state is lost. For analysis instances that only need some chips (one voice
   scope per player), or none: with every chip idle a player only reads the stream, and the
   write / mem taps still report every write (a note decoder running ahead costs almost nothing).
   Set it before svgm_start_track and keep it for the player's life. */
SVGM_API void svgm_set_idle_mask(svgm_player *p, uint32_t mask);

/* ---- chips, voices and taps (visualisers, trackers, note decoders) ------------------- */
typedef struct {
    uint16_t chip_type;      /* svgm_chip_type_t */
    uint8_t  slot_id;
    uint32_t clock_hz;
    uint32_t rev_flags;
    const char *backend;     /* name of the core that plays it */
    uint32_t channels;       /* voices the core can mute one by one (0 = whole chip only) */
    uint32_t supported;      /* 0 = no backend for this chip type: the slot plays silent, the rest
                                of the file plays (its writes still reach the taps) */
} svgm_chip_info;

SVGM_API uint32_t svgm_chip_count(const svgm_player *p);
SVGM_API svgm_result svgm_chip_info_get(const svgm_player *p, uint32_t index, svgm_chip_info *info);
/* Voice mute mask of one chip (bit n = voice n silent, voice order of svgm_channel_name).
   SVGM_ERR_CHIP when its core cannot mute single voices. Output only: chip state is unchanged,
   so a player can solo each voice in a second player instance for per-channel scopes. */
SVGM_API svgm_result svgm_set_channel_mute(svgm_player *p, uint32_t chip, uint32_t mask);
/* Short display name of voice `index` of a chip type ("FM1", "SQ2", "V7", "DPCM"...);
   returns the number of voices the chip has, writes name only when index is in range. */
SVGM_API uint32_t svgm_channel_name(uint16_t chip_type, uint32_t rev_flags, uint32_t index, char *name, size_t size);
/* Short display name of a chip type ("YM2612", "S-DSP", "2A03"...). */
SVGM_API const char *svgm_chip_name(uint16_t chip_type);

/* Taps, called from inside svgm_render / svgm_seek on the rendering thread. `frame` is the
   output frame the event happens at (svgm_position_frames time). Writes during a seek are
   reported too, so a decoder that follows them knows the chip state after the seek.
   chip = index in the chip manifest (svgm_chip_info_get). chip_tap gets each chip's output
   block after its MIXR gain/pan/filters (not called for muted chips). NULL fn = off. */
typedef void (*svgm_write_tap_fn)(void *user, uint32_t chip, uint16_t reg, uint8_t val, uint64_t frame);
typedef void (*svgm_mem_tap_fn)(void *user, uint32_t chip, uint32_t dst, const uint8_t *data, uint32_t len, uint64_t frame);
typedef void (*svgm_chip_tap_fn)(void *user, uint32_t chip, const int32_t *lr, uint32_t frames, uint64_t frame);
SVGM_API void svgm_set_write_tap(svgm_player *p, svgm_write_tap_fn fn, void *user);
SVGM_API void svgm_set_mem_tap(svgm_player *p, svgm_mem_tap_fn fn, void *user);
SVGM_API void svgm_set_chip_tap(svgm_player *p, svgm_chip_tap_fn fn, void *user);

/* ---- music channels (LANE chunk, annotation only) ---------------------------------------
   Where a chip's own voices do not show the music's channels (software mixers such as Nintendo's
   m4a engine on the GBA, drivers that hand voices out note by note), an importer may store the
   channels as the music has them: per track, one or more sets (each tied to a chip slot) of named
   lanes with note events. Events cover the track's stream once; the loop part (tick >= total -
   loop ticks) repeats with every loop pass. Playback never depends on them. */
typedef struct {
    uint64_t tick;
    uint8_t lane, kind, vol, inst;   /* kind 1 = note on, 2 = note off, 3 = volume; vol 0..64 */
    int16_t note;                    /* 1/100 semitone, MIDI numbering (6900 = A4); -32768 = no pitch */
} svgm_lane_event;
SVGM_API uint32_t svgm_lane_sets(const svgm_player *p, uint32_t track);
/* lanes in set `set` of track `track` (0 = none); slot = the chip slot they belong to */
SVGM_API uint32_t svgm_lane_info(const svgm_player *p, uint32_t track, uint32_t set, uint8_t *slot, uint32_t *events);
SVGM_API const char *svgm_lane_name(const svgm_player *p, uint32_t track, uint32_t set, uint32_t lane, uint8_t *len);
SVGM_API svgm_result svgm_lane_event_get(const svgm_player *p, uint32_t track, uint32_t set, uint32_t index, svgm_lane_event *ev);
SVGM_API uint64_t svgm_ticks_to_frames(const svgm_player *p, uint64_t ticks);

/* Analog output-stage profile (player-side, the file is unchanged), applied per chip to the chips
 * of the console it models, after the file's MIXR. IDEAL = file MIXR only. MD1_VA4 / MD2 = Mega
 * Drive Model 1 VA4 / Model 2 1st-order RC (~3.39 / ~7.9 kHz) on YM2612 + SN76489. CONSOLE = every
 * console's own stage at once (Mega Drive Model 1 VA4, Game Boy output capacitor HPF ~28 Hz). */
typedef enum { SVGM_OUT_IDEAL = 0, SVGM_OUT_MD1_VA4 = 1, SVGM_OUT_MD2 = 2, SVGM_OUT_CONSOLE = 3 } svgm_out_profile;
SVGM_API void svgm_set_output_profile(svgm_player *p, svgm_out_profile prof);

SVGM_API const char *svgm_result_str(svgm_result r);

/* ---- pluggable chip backends --------------------------------------------------
 * Any chip can be served by an external backend: a software core, an FPGA bridge,
 * real silicon over USB/serial... Registered backends override the built-in ones
 * for their chip type (newest registration wins). See svgm_backend.h for the
 * svgm_chip_ops vtable and the module entry point. Register before creating players. */
struct svgm_chip_ops;
SVGM_API svgm_result svgm_register_backend(const struct svgm_chip_ops *ops);
SVGM_API void svgm_unregister_backend(const struct svgm_chip_ops *ops);
/* Fills out[] with up to max backends (external first); returns the count. */
SVGM_API uint32_t svgm_backend_list(const struct svgm_chip_ops **out, uint32_t max);
/* Load a backend module (DLL / .so exporting svgm_backends_entry) and register its backends. */
SVGM_API svgm_result svgm_load_backend_module(const char *path, uint32_t *registered);
/* Load every svgm_*.dll / .so / .dylib in a folder; returns how many backends were registered. */
SVGM_API uint32_t svgm_load_backend_dir(const char *dir);
/* Loads the backend modules (svgm_*.dll / .so) that sit beside the binary libsvgm is linked into
   (a player plugin's own folder). Runs once, thread-safe: concurrent callers wait until loading is
   done; the first call returns the count, later calls return 0. */
SVGM_API uint32_t svgm_load_backends_here(void);

/* .svgz: a whole file compressed with zstd or gzip. Call on the bytes read from disk:
   plain SVGM -> SVGM_OK with *out = NULL (use the input as it is); compressed -> SVGM_OK with
   *out = a new buffer holding the SVGM file (free it with svgm_unpack_free once the player is
   destroyed); anything else -> SVGM_ERR_FORMAT. The only libsvgm call that allocates on its own
   (left out when built with SVGM_NO_SVGZ, then compressed input gives SVGM_ERR_FORMAT). */
SVGM_API svgm_result svgm_unpack(const void *data, size_t size, void **out, size_t *out_size);
SVGM_API void svgm_unpack_free(void *p);

#ifdef __cplusplus
}
#endif
#endif
