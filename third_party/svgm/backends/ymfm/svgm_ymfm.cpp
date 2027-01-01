// svgm_ymfm — external SVGM backend module built on ymfm (BSD-3, Aaron Giles).
// One module serves the Yamaha family: YM2608 (OPNA, PC-98), YM2203 (OPN), YM2151 (OPM),
// YM2413 (OPLL), VRC7 (Konami OPLL in NES carts) and a light YM2612/YM3438 for weak hosts.
// Register addressing (reg16): (port << 8) | address for the two-port chips; address for the rest.
// Memory (mem_write / MEM_DMA dst): YM2608 ADPCM-B RAM at 0x00000000.., ADPCM-A (rhythm) ROM at 0x80000000..
#include <cstdint>
#include <cstring>
#include <new>
#include "ymfm_opn.h"
#include "ymfm_opm.h"
#include "ymfm_opl.h"

extern "C" {
#include "svgm_backend.h"
}

#ifdef _WIN32
#define EXPORT extern "C" __declspec(dllexport)
#else
#define EXPORT extern "C" __attribute__((visibility("default")))
#endif

namespace {

enum { CHIP_YM2612 = 0x0001, CHIP_YM2203 = 0x0003, CHIP_YM2608 = 0x0004, CHIP_YM2151 = 0x0005,
       CHIP_VRC7 = 0x0006, CHIP_YM2413 = 0x0007 };
// The light YM2612 is registered under its own id so it never shadows the reference core
// unless a host asks for it: hosts can alias it with svgm_register_backend on a copy.
enum { CHIP_YM2612_LIGHT = 0x7001 };

struct Mem : public ymfm::ymfm_interface {
    uint8_t adpcm_b[0x40000];   // YM2608 ADPCM-B RAM (256 KB)
    uint8_t adpcm_a[0x2000];    // YM2608 rhythm ROM (8 KB) if the file carries it
    uint32_t adpcm_a_len = 0;
    uint8_t ymfm_external_read(ymfm::access_class type, uint32_t address) override {
        if (type == ymfm::ACCESS_ADPCM_B) return adpcm_b[address & 0x3FFFF];
        if (type == ymfm::ACCESS_ADPCM_A) return address < adpcm_a_len ? adpcm_a[address] : 0;
        return 0;
    }
    void ymfm_external_write(ymfm::access_class type, uint32_t address, uint8_t data) override {
        if (type == ymfm::ACCESS_ADPCM_B) adpcm_b[address & 0x3FFFF] = data;
    }
};

template <typename Chip>
struct State {
    Mem mem;
    Chip chip;
    typename Chip::output_data out;
    uint32_t clock, out_rate, native_rate;
    uint64_t step_q32, frac;     // native samples per output frame, Q32
    int32_t prev[2], cur[2];
    bool two_ports;
    State(uint32_t clk, uint32_t rate, bool ports) : chip(mem), clock(clk), out_rate(rate), two_ports(ports) {
        chip.reset();
        native_rate = chip.sample_rate(clk);
        step_q32 = (uint64_t(native_rate) << 32) / rate;
        frac = 0;
        prev[0] = prev[1] = cur[0] = cur[1] = 0;
    }
};

template <typename Chip> struct Traits;
/* OPN SSG balance. ymfm's OPNA FM path is shifted right once (one full FM channel = +-4095) while its
   SSG mix is 2/3 of three 0..16382 channels (one full channel = 0..10921): SSG lands ~8.5 dB above
   the FM, far louder than on a PC-98 board or in libvgm/VGMPlay (fmopn FM +-8191 against an
   emu2149 SSG channel of 0..8160). OPNA: x3/8 gives 8160/8191 per channel.
   OPN (YM2203): FM unshifted (+-8191), three separate SSG outputs of 0..16382 each; libvgm plays the
   OPN's SSG at half the FM level (4080/8191), so x1/4. */
template <> struct Traits<ymfm::ym2608> {
    static void mix(const ymfm::ym2608::output_data &o, int32_t &l, int32_t &r) {
        int32_t g = (o.data[2] * 3) >> 3; l = o.data[0] + g; r = o.data[1] + g; }
};
template <> struct Traits<ymfm::ym2203> {
    static void mix(const ymfm::ym2203::output_data &o, int32_t &l, int32_t &r) {
        int32_t m = o.data[0] + ((o.data[1] + o.data[2] + o.data[3]) >> 2); l = r = m; }
};
template <> struct Traits<ymfm::ym2151> {
    static void mix(const ymfm::ym2151::output_data &o, int32_t &l, int32_t &r) { l = o.data[0]; r = o.data[1]; }
};
template <> struct Traits<ymfm::ym2413> {
    static void mix(const ymfm::ym2413::output_data &o, int32_t &l, int32_t &r) { l = r = o.data[0] + o.data[1]; }
};
template <> struct Traits<ymfm::ds1001> {
    /* x4.87 (+13.75 dB): the VRC7 at its NES mix level, the balance of NSFPlay against the 2A03 */
    static void mix(const ymfm::ds1001::output_data &o, int32_t &l, int32_t &r) { l = r = ((o.data[0] + o.data[1]) * 1247) >> 8; }
};
template <> struct Traits<ymfm::ym3438> {
    static void mix(const ymfm::ym3438::output_data &o, int32_t &l, int32_t &r) { l = o.data[0]; r = o.data[1]; }
};

/* Voice muting (patch_ymfm_mute.py adds a `svgm_mute` mask to each engine). The engines are
   protected members of the chip classes: reach them through member pointers taken in a derived
   class. Voice order = svgm_channel_name order. */
template <typename Chip> struct Acc : Chip {
    static auto fm() { return &Acc::m_fm; }
};
template <typename Chip> struct AccSsg : Chip {
    static auto ssg() { return &AccSsg::m_ssg; }
};
template <typename Chip> struct AccAdpcm : Chip {
    static auto a() { return &AccAdpcm::m_adpcm_a; }
    static auto b() { return &AccAdpcm::m_adpcm_b; }
};
template <typename Chip> struct Voices;
template <> struct Voices<ymfm::ym2608> {        // FM1-6, SSG A-C, rhythm BD SD TOP HH TOM RIM (ADPCM-A), ADPCM-B
    static constexpr uint32_t n = 16;
    static void set(ymfm::ym2608 &c, uint32_t m) {
        (c.*Acc<ymfm::ym2608>::fm()).svgm_mute = m & 0x3F;
        (c.*AccSsg<ymfm::ym2608>::ssg()).svgm_mute = (m >> 6) & 7;
        (c.*AccAdpcm<ymfm::ym2608>::a()).svgm_mute = (m >> 9) & 0x3F;
        (c.*AccAdpcm<ymfm::ym2608>::b()).svgm_mute = (m >> 15) & 1;
    }
};
template <> struct Voices<ymfm::ym2203> {        // FM1-3, SSG A-C
    static constexpr uint32_t n = 6;
    static void set(ymfm::ym2203 &c, uint32_t m) {
        (c.*Acc<ymfm::ym2203>::fm()).svgm_mute = m & 7;
        (c.*AccSsg<ymfm::ym2203>::ssg()).svgm_mute = (m >> 3) & 7;
    }
};
template <typename Chip, uint32_t N> struct FmVoices {
    static constexpr uint32_t n = N;
    static void set(Chip &c, uint32_t m) { (c.*Acc<Chip>::fm()).svgm_mute = m & ((1u << N) - 1); }
};
template <> struct Voices<ymfm::ym2151> : FmVoices<ymfm::ym2151, 8> {};
template <> struct Voices<ymfm::ym2413> : FmVoices<ymfm::ym2413, 9> {};   // rhythm rides on FM7-9
template <> struct Voices<ymfm::ds1001> : FmVoices<ymfm::ds1001, 6> {};
template <> struct Voices<ymfm::ym3438> : FmVoices<ymfm::ym3438, 6> {};   // FM6 mute leaves the DAC

template <typename Chip, bool TwoPorts>
struct Ops {
    using S = State<Chip>;
    static size_t size(const svgm_chip_desc_t *) { return sizeof(S); }
    static int init(void *st, const svgm_chip_desc_t *d, uint32_t out_rate, const svgm_bank_resolver *) {
        new (st) S(d->clock_hz, out_rate, TwoPorts);
        return 0;
    }
    static void reset(void *st) {
        S *s = static_cast<S *>(st);
        s->chip.reset();
        s->frac = 0;
        s->prev[0] = s->prev[1] = s->cur[0] = s->cur[1] = 0;
    }
    static void write(void *st, uint16_t reg, uint8_t val) {
        S *s = static_cast<S *>(st);
        uint32_t port = TwoPorts ? ((reg >> 8) & 1) : 0;
        s->chip.write(port * 2 + 0, uint8_t(reg & 0xFF));
        s->chip.write(port * 2 + 1, val);
    }
    static void mem(void *st, uint32_t dst, const uint8_t *src, uint32_t len) {
        S *s = static_cast<S *>(st);
        if (dst & 0x80000000u) {
            uint32_t a = dst & 0x7FFFFFFFu;
            for (uint32_t i = 0; i < len && a + i < sizeof(s->mem.adpcm_a); i++) s->mem.adpcm_a[a + i] = src[i];
            if (a + len > s->mem.adpcm_a_len) s->mem.adpcm_a_len = a + len > sizeof(s->mem.adpcm_a) ? sizeof(s->mem.adpcm_a) : a + len;
        } else {
            for (uint32_t i = 0; i < len; i++) s->mem.adpcm_b[(dst + i) & 0x3FFFF] = src[i];
        }
    }
    static void native(S *s) {
        s->chip.generate(&s->out, 1);
        s->prev[0] = s->cur[0]; s->prev[1] = s->cur[1];
        int32_t l, r;
        Traits<Chip>::mix(s->out, l, r);
        s->cur[0] = l; s->cur[1] = r;
    }
    static void render(void *st, int32_t *lr, uint32_t frames) {
        S *s = static_cast<S *>(st);
        for (uint32_t i = 0; i < frames; i++) {
            s->frac += s->step_q32;
            while (s->frac >= (uint64_t(1) << 32)) { s->frac -= uint64_t(1) << 32; native(s); }
            int64_t t = int64_t(s->frac >> 16);
            lr[2 * i] += s->prev[0] + int32_t((int64_t(s->cur[0] - s->prev[0]) * t) >> 16);
            lr[2 * i + 1] += s->prev[1] + int32_t((int64_t(s->cur[1] - s->prev[1]) * t) >> 16);
        }
    }
    static void destroy(void *st) { static_cast<S *>(st)->~S(); }
    static uint32_t voices(const svgm_chip_desc_t *) { return Voices<Chip>::n; }
    static void mute(void *st, uint32_t m) { Voices<Chip>::set(static_cast<S *>(st)->chip, m); }
    static void skip(void *st, uint32_t frames) {
        // envelopes and timers must advance: run the chip, drop the audio
        S *s = static_cast<S *>(st);
        uint64_t total = s->frac + s->step_q32 * frames;
        uint64_t n = total >> 32;
        s->frac = total & 0xFFFFFFFFu;
        for (uint64_t k = 0; k < n; k++) s->chip.generate(&s->out, 1);
    }
};

template <typename Chip, bool TwoPorts>
constexpr svgm_chip_ops make(uint16_t id, const char *name, uint32_t tier = SVGM_TIER_REFERENCE | SVGM_TIER_LIGHT) {
    return svgm_chip_ops{ id, name, &Ops<Chip, TwoPorts>::size, &Ops<Chip, TwoPorts>::init, &Ops<Chip, TwoPorts>::reset,
                          &Ops<Chip, TwoPorts>::write, &Ops<Chip, TwoPorts>::mem, &Ops<Chip, TwoPorts>::render,
                          &Ops<Chip, TwoPorts>::skip, &Ops<Chip, TwoPorts>::destroy, tier,
                          &Ops<Chip, TwoPorts>::voices, &Ops<Chip, TwoPorts>::mute };
}

const svgm_chip_ops ops_ym2608 = make<ymfm::ym2608, true>(CHIP_YM2608, "YM2608 OPNA (ymfm)");
const svgm_chip_ops ops_ym2203 = make<ymfm::ym2203, false>(CHIP_YM2203, "YM2203 OPN (ymfm)");
const svgm_chip_ops ops_ym2151 = make<ymfm::ym2151, false>(CHIP_YM2151, "YM2151 OPM (ymfm)");
const svgm_chip_ops ops_ym2413 = make<ymfm::ym2413, false>(CHIP_YM2413, "YM2413 OPLL (ymfm)");
const svgm_chip_ops ops_vrc7 = make<ymfm::ds1001, false>(CHIP_VRC7, "VRC7 / DS1001 OPLL (ymfm)");
const svgm_chip_ops ops_ym2612l = make<ymfm::ym3438, true>(CHIP_YM2612_LIGHT, "YM3438 light (ymfm)", SVGM_TIER_LIGHT);

const svgm_chip_ops *const list[] = { &ops_ym2608, &ops_ym2203, &ops_ym2151, &ops_ym2413, &ops_vrc7, &ops_ym2612l };

} // namespace

// built into libsvgm (SVGM_WITH_YMFM): the registry asks for the list directly
extern "C" const svgm_chip_ops *const *svgm_ymfm_list(uint32_t *count)
{
    *count = sizeof(list) / sizeof(list[0]);
    return list;
}

#ifndef SVGM_YMFM_BUILTIN
EXPORT int svgm_backends_entry(uint32_t host_abi, const svgm_chip_ops *const **out, uint32_t *count)
{
    if (host_abi != SVGM_BACKEND_ABI) return 1;
    *out = list;
    *count = sizeof(list) / sizeof(list[0]);
    return 0;
}
#endif
