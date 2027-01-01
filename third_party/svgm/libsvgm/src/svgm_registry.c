/*
 * Backend registry. Built-in backends are the fallback; hosts can register any
 * external backend at run time (software cores, FPGA bridges, real chips over
 * USB/serial...), and those take precedence over the built-ins for their chip
 * type. External modules (DLL / .so) export svgm_backends_entry().
 */
#include <string.h>
#include "../include/svgm.h"
#include "../include/svgm_backend.h"

#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#include <pthread.h>
#include <dirent.h>
#endif

extern const svgm_chip_ops svgm_backend_gpcm;
extern const svgm_chip_ops svgm_backend_sn76489;
extern const svgm_chip_ops svgm_backend_rf5c68;
extern const svgm_chip_ops svgm_backend_nes2a03;
extern const svgm_chip_ops svgm_backend_vrc6;
#ifndef SVGM_NO_YM2612
extern const svgm_chip_ops svgm_backend_ym2612;
#endif

static const svgm_chip_ops *const builtin[] = {
    &svgm_backend_gpcm,
    &svgm_backend_sn76489,
    &svgm_backend_rf5c68,
    &svgm_backend_nes2a03,
    &svgm_backend_vrc6,
#ifndef SVGM_NO_YM2612
    &svgm_backend_ym2612,
#endif
};

#define SVGM_MAX_EXTERNAL 64
static const svgm_chip_ops *external[SVGM_MAX_EXTERNAL];
static uint32_t external_abi[SVGM_MAX_EXTERNAL];
static unsigned external_n;

uint32_t svgm_backend_abi(const svgm_chip_ops *ops)
{
    unsigned i;
    for (i = 0; i < external_n; i++)
        if (external[i] == ops) return external_abi[i];
    return SVGM_BACKEND_ABI;                 /* built in: compiled with these headers */
}

static svgm_result register_abi(const svgm_chip_ops *ops, uint32_t abi)
{
    unsigned i;
    if (!ops || !ops->state_size || !ops->init || !ops->reset || !ops->write || !ops->render) return SVGM_ERR_RANGE;
    for (i = 0; i < external_n; i++)
        if (external[i] == ops) return SVGM_OK;
    if (external_n >= SVGM_MAX_EXTERNAL) return SVGM_ERR_NOMEM;
    /* newest registration wins: shift and insert at the front */
    memmove(&external[1], &external[0], external_n * sizeof(external[0]));
    memmove(&external_abi[1], &external_abi[0], external_n * sizeof(external_abi[0]));
    external[0] = ops;
    external_abi[0] = abi;
    external_n++;
    return SVGM_OK;
}

svgm_result svgm_register_backend(const svgm_chip_ops *ops) { return register_abi(ops, SVGM_BACKEND_ABI); }

void svgm_unregister_backend(const svgm_chip_ops *ops)
{
    unsigned i;
    for (i = 0; i < external_n; i++) {
        if (external[i] == ops) {
            memmove(&external[i], &external[i + 1], (external_n - i - 1) * sizeof(external[0]));
            memmove(&external_abi[i], &external_abi[i + 1], (external_n - i - 1) * sizeof(external_abi[0]));
            external_n--;
            return;
        }
    }
}

#ifdef SVGM_WITH_YMFM
const svgm_chip_ops *const *svgm_ymfm_list(uint32_t *count);     /* backends/ymfm (C++) */
#endif
#ifdef SVGM_WITH_LIBVGM
const svgm_chip_ops *const *svgm_libvgm_list(uint32_t *count);   /* backends/libvgm */
#endif
#ifdef SVGM_WITH_SDSP
const svgm_chip_ops *const *svgm_sdsp_list(uint32_t *count);     /* backends/spc (C++) */
#endif
#ifdef SVGM_WITH_NSFPLAY
const svgm_chip_ops *const *svgm_nsfplay_list(uint32_t *count);  /* backends/nsfplay (C++) */
#endif

static uint32_t tier_pref = SVGM_TIER_REFERENCE;

void svgm_set_backend_tier(uint32_t tier) { tier_pref = tier ? tier : SVGM_TIER_REFERENCE; }

/* tier 0 (an ABI-1 style table entry) counts as "any tier" */
static int tier_ok(const svgm_chip_ops *o, uint32_t want) { return !want || !o->tier || (o->tier & want); }

static const svgm_chip_ops *find_in(const svgm_chip_ops *const *l, uint32_t n, uint16_t chip_type, uint32_t want)
{
    for (uint32_t i = 0; i < n; i++)
        if (l[i]->chip_type == chip_type && tier_ok(l[i], want)) return l[i];
    return 0;
}

static const svgm_chip_ops *find_tier(uint16_t chip_type, uint32_t want)
{
    const svgm_chip_ops *o;
    uint32_t n;
    if ((o = find_in(external, external_n, chip_type, want))) return o;
    if ((o = find_in(builtin, sizeof(builtin) / sizeof(builtin[0]), chip_type, want))) return o;
    /* NSFPlay before ymfm: its VRC7 (emu2413, hardware-checked NES mix) is the NSF reference */
#ifdef SVGM_WITH_NSFPLAY
    { const svgm_chip_ops *const *l = svgm_nsfplay_list(&n); if ((o = find_in(l, n, chip_type, want))) return o; }
#endif
#ifdef SVGM_WITH_YMFM
    { const svgm_chip_ops *const *l = svgm_ymfm_list(&n); if ((o = find_in(l, n, chip_type, want))) return o; }
#endif
#ifdef SVGM_WITH_LIBVGM
    { const svgm_chip_ops *const *l = svgm_libvgm_list(&n); if ((o = find_in(l, n, chip_type, want))) return o; }
#endif
#ifdef SVGM_WITH_SDSP
    { const svgm_chip_ops *const *l = svgm_sdsp_list(&n); if ((o = find_in(l, n, chip_type, want))) return o; }
#endif
    (void)n;
    return 0;
}

const svgm_chip_ops *svgm_find_backend(uint16_t chip_type)
{
    const svgm_chip_ops *o = find_tier(chip_type, tier_pref);
    return o ? o : find_tier(chip_type, 0);
}

uint32_t svgm_backend_list(const svgm_chip_ops **out, uint32_t max)
{
    uint32_t n = 0, i, k;
    for (i = 0; i < external_n && n < max; i++) out[n++] = external[i];
    for (i = 0; i < sizeof(builtin) / sizeof(builtin[0]) && n < max; i++) out[n++] = builtin[i];
#ifdef SVGM_WITH_YMFM
    { const svgm_chip_ops *const *l = svgm_ymfm_list(&k); for (i = 0; i < k && n < max; i++) out[n++] = l[i]; }
#endif
#ifdef SVGM_WITH_LIBVGM
    { const svgm_chip_ops *const *l = svgm_libvgm_list(&k); for (i = 0; i < k && n < max; i++) out[n++] = l[i]; }
#endif
#ifdef SVGM_WITH_SDSP
    { const svgm_chip_ops *const *l = svgm_sdsp_list(&k); for (i = 0; i < k && n < max; i++) out[n++] = l[i]; }
#endif
#ifdef SVGM_WITH_NSFPLAY
    { const svgm_chip_ops *const *l = svgm_nsfplay_list(&k); for (i = 0; i < k && n < max; i++) out[n++] = l[i]; }
#endif
    (void)k;
    return n;
}

svgm_result svgm_load_backend_module(const char *path, uint32_t *registered)
{
    svgm_backends_entry_fn entry;
    const svgm_chip_ops *const *list = 0;
    uint32_t n = 0, i, ok = 0, abi = SVGM_BACKEND_ABI;
#ifdef _WIN32
    HMODULE h = LoadLibraryA(path);
    if (!h) return SVGM_ERR_RANGE;
    entry = (svgm_backends_entry_fn)(void (*)(void))GetProcAddress(h, "svgm_backends_entry");
#else
    void *h = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!h) return SVGM_ERR_RANGE;
    *(void **)(&entry) = dlsym(h, "svgm_backends_entry");
#endif
    if (registered) *registered = 0;
    /* newest ABI first, then the older ones this host still understands */
    while (entry && abi >= SVGM_BACKEND_ABI_MIN && (entry(abi, &list, &n) != 0 || !list)) abi--;
    if (!entry || abi < SVGM_BACKEND_ABI_MIN) {
        svgm_result why = entry ? SVGM_ERR_VERSION : SVGM_ERR_CHIP;
#ifdef _WIN32
        FreeLibrary(h);                    /* rejected module: do not keep it mapped */
#else
        dlclose(h);
#endif
        return why;
    }
    for (i = 0; i < n; i++)
        if (register_abi(list[i], abi) == SVGM_OK) ok++;
    if (registered) *registered = ok;
    /* an accepted module stays loaded for the life of the process (its ops are referenced) */
    return ok ? SVGM_OK : SVGM_ERR_CHIP;
}

/* Load every backend module named svgm_*.dll / svgm_*.so / svgm_*.dylib in a folder. */
uint32_t svgm_load_backend_dir(const char *dir)
{
    uint32_t total = 0, n;
    char path[1024];
#ifdef _WIN32
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(path, sizeof path, "%s/svgm_*.dll", dir);
    h = FindFirstFileA(path, &fd);
    if (h == INVALID_HANDLE_VALUE) return 0;
    do {
        snprintf(path, sizeof path, "%s/%s", dir, fd.cFileName);
        if (svgm_load_backend_module(path, &n) == SVGM_OK) total += n;
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    struct dirent *e;
    if (!d) return 0;
    while ((e = readdir(d)) != NULL) {
        size_t l = strlen(e->d_name);
        if (strncmp(e->d_name, "svgm_", 5) != 0) continue;
        if (!((l > 3 && !strcmp(e->d_name + l - 3, ".so")) || (l > 6 && !strcmp(e->d_name + l - 6, ".dylib")))) continue;
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (svgm_load_backend_module(path, &n) == SVGM_OK) total += n;
    }
    closedir(d);
#endif
    return total;
}

/* Load the modules next to the library itself, once (hosts open files from several threads). */
static uint32_t load_here_impl(void)
{
    char dir[1024];
    char *sl;
#ifdef _WIN32
    {
        HMODULE m = NULL;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                (LPCSTR)(void *)&svgm_load_backends_here, &m)) return 0;
        if (!GetModuleFileNameA(m, dir, sizeof dir)) return 0;
        sl = strrchr(dir, '\\');
        if (!sl) sl = strrchr(dir, '/');
    }
#else
    {
        Dl_info di;
        if (!dladdr((void *)&svgm_load_backends_here, &di) || !di.dli_fname) return 0;
        snprintf(dir, sizeof dir, "%s", di.dli_fname);
        sl = strrchr(dir, '/');
    }
#endif
    if (!sl) return 0;
    *sl = 0;
    return svgm_load_backend_dir(dir);
}

#ifdef _WIN32
static INIT_ONCE here_once = INIT_ONCE_STATIC_INIT;
static uint32_t here_loaded;
static BOOL CALLBACK here_cb(PINIT_ONCE o, PVOID a, PVOID *c) { (void)o; (void)a; (void)c; here_loaded = load_here_impl(); return TRUE; }
uint32_t svgm_load_backends_here(void)
{
    /* every caller waits until the first one has finished loading; only the first gets the count */
    static volatile LONG first;
    InitOnceExecuteOnce(&here_once, here_cb, NULL, NULL);
    return InterlockedExchange(&first, 1) ? 0 : here_loaded;
}
#else
static pthread_once_t here_once = PTHREAD_ONCE_INIT;
static uint32_t here_loaded;
static void here_cb(void) { here_loaded = load_here_impl(); }
uint32_t svgm_load_backends_here(void)
{
    static int first_taken;
    pthread_once(&here_once, here_cb);
    return __atomic_exchange_n(&first_taken, 1, __ATOMIC_ACQ_REL) ? 0 : here_loaded;
}
#endif

/* ---------------------------------------------------------------- chip / voice names */
/* Voice order here is THE voice order of set_channel_mute in every backend of that chip. */
typedef struct { uint16_t chip; const char *name; const char *voices; } chip_names;
static const chip_names names_tab[] = {
    { 0x0001, "YM2612",  "FM1 FM2 FM3 FM4 FM5 FM6/DAC" },
    { 0x7001, "YM3438",  "FM1 FM2 FM3 FM4 FM5 FM6/DAC" },
    { 0x0002, "SN76489", "SQ1 SQ2 SQ3 NOISE" },
    { 0x0003, "YM2203",  "FM1 FM2 FM3 SSG-A SSG-B SSG-C" },
    { 0x0004, "YM2608",  "FM1 FM2 FM3 FM4 FM5 FM6 SSG-A SSG-B SSG-C BD SD TOP HH TOM RIM ADPCM" },
    { 0x0005, "YM2151",  "FM1 FM2 FM3 FM4 FM5 FM6 FM7 FM8" },
    { 0x0006, "VRC7",    "FM1 FM2 FM3 FM4 FM5 FM6" },
    { 0x0007, "YM2413",  "FM1 FM2 FM3 FM4 FM5 FM6 FM7/BD FM8/HS FM9/TC" },
    { 0x0010, "S-DSP",   "V1 V2 V3 V4 V5 V6 V7 V8" },
    { 0x0011, "DMG",     "SQ1 SQ2 WAVE NOISE" },
    { 0x0013, "2A03",    "SQ1 SQ2 TRI NOISE DPCM" },
    { 0x0014, "FDS",     "FDS" },
    { 0x0015, "N163",    "N1 N2 N3 N4 N5 N6 N7 N8" },
    { 0x0016, "VRC6",    "PUL1 PUL2 SAW" },
    { 0x0017, "MMC5",    "PUL1 PUL2 PCM" },
    { 0x0018, "5B",      "A B C" },
    { 0x0020, "HuC6280", "CH1 CH2 CH3 CH4 CH5 CH6" },
    { 0x0021, "SID6581", "V1 V2 V3" },
    { 0x0022, "SID8580", "V1 V2 V3" },
    { 0x0023, "AY8910",  "A B C" },
    { 0x0024, "PS1 SPU", "V1 V2 V3 V4 V5 V6 V7 V8 V9 V10 V11 V12 V13 V14 V15 V16 V17 V18 V19 V20 V21 V22 V23 V24" },
    { 0x0025, "GBA",     "SQ1 SQ2 WAVE NOISE FIFO-A FIFO-B PCM1 PCM2 PCM3 PCM4 PCM5 PCM6 PCM7 PCM8 PCM9 PCM10 PCM11 PCM12" },
    { 0x0026, "NDS SPU", "CH0 CH1 CH2 CH3 CH4 CH5 CH6 CH7 CH8 CH9 CH10 CH11 CH12 CH13 CH14 CH15" },
    { 0x0100, "GPCM",    "P1 P2 P3 P4 P5 P6 P7 P8 P9 P10 P11 P12 P13 P14 P15 P16 P17 P18 P19 P20 P21 P22 P23 P24 P25 P26 P27 P28 P29 P30 P31 P32" },
    { 0x0102, "RF5C68",  "PCM1 PCM2 PCM3 PCM4 PCM5 PCM6 PCM7 PCM8" },
};

static const chip_names *names_for(uint16_t chip)
{
    for (size_t i = 0; i < sizeof(names_tab) / sizeof(names_tab[0]); i++)
        if (names_tab[i].chip == chip) return &names_tab[i];
    return NULL;
}

const char *svgm_chip_name(uint16_t chip_type)
{
    const chip_names *c = names_for(chip_type);
    return c ? c->name : "?";
}

uint32_t svgm_channel_name(uint16_t chip_type, uint32_t rev_flags, uint32_t index, char *name, size_t size)
{
    const chip_names *c = names_for(chip_type);
    const char *v;
    uint32_t n = 0;
    if (name && size) name[0] = 0;
    if (!c) return 0;
    /* GPCM: rev_flags bits 0-7 = voices the music uses (0 = all) */
    if (chip_type == 0x0100 && (rev_flags & 0xFF)) {
        uint32_t used = rev_flags & 0xFF;
        if (used > 32) used = 32;
        if (index < used && name && size) snprintf(name, size, "P%u", index + 1);
        return used;
    }
    for (v = c->voices; *v;) {
        const char *e = v;
        while (*e && *e != ' ') e++;
        if (n == index && name && size) {
            size_t l = (size_t)(e - v) < size - 1 ? (size_t)(e - v) : size - 1;
            memcpy(name, v, l);
            name[l] = 0;
        }
        n++;
        v = *e ? e + 1 : e;
    }
    return n;
}
