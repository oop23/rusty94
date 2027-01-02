#include "snes_sfx.h"
#include "brr.h"
#include "SPC_DSP.h"
#include "platform.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {
const int kOut = platform::traits().soundRate;   // the rate of the sounds that come in and of the mix
constexpr int kDir = 0x0200;          // DIR table: srcn n -> 0x0200 + 4n (one entry per voice)
constexpr int kRingStart = 0x0300;
constexpr int kRingEnd = 0xE000;
constexpr int kLoopStart = 0xE000;   // up to 0x10000: the running machine
// Echo: 96 ms slap (EDL 6), ~50 % feedback, gentle low-pass FIR (a common 1990s SNES set).
constexpr int kEdl = 6;
constexpr int kEfb = 0x40;
constexpr int kEvol = 0x2C;
constexpr float kRoom = 0.375f;   // the chip cuts the sum of its voices at 16 bits: they play lower and what comes out is lifted by as much, so three loud ones at once do not crack
const int8_t kFir[8] = { 0x0C, 0x21, 0x2B, 0x2B, 0x13, (int8_t)0xFE, (int8_t)0xF3, (int8_t)0xF9 };

using brr::clamp16;
} // namespace

SnesSfx::SnesSfx() : dsp_(new SPC_DSP), ram_(0x10000, 0), echo_(0x10000, 0) {
    dsp_->init(ram_.data(), echo_.data());
    dsp_->reset();
    dsp_->write(SPC_DSP::r_flg, 0x20);          // echo writes off while configuring
    dsp_->write(SPC_DSP::r_dir, kDir >> 8);
    dsp_->write(SPC_DSP::r_mvoll, 0x7F);
    dsp_->write(SPC_DSP::r_mvolr, 0x7F);
    dsp_->write(SPC_DSP::r_esa, 0x00);
    dsp_->write(SPC_DSP::r_edl, kEdl);
    dsp_->write(SPC_DSP::r_efb, kEfb);
    dsp_->write(SPC_DSP::r_evoll, kEvol);
    dsp_->write(SPC_DSP::r_evolr, kEvol);
    for (int i = 0; i < 8; ++i) dsp_->write(SPC_DSP::r_fir + i * 0x10, (uint8_t)kFir[i]);
    dsp_->write(SPC_DSP::r_eon, 0xFF);
    dsp_->write(SPC_DSP::r_pmon, 0x00);
    dsp_->write(SPC_DSP::r_non, 0x00);
    dsp_->write(SPC_DSP::r_koff, 0x00);
    dsp_->write(SPC_DSP::r_flg, 0x00);          // unmute, echo on
    fifo_.reserve(8192);
    genBuf_.reserve(4096 + SPC_DSP::extra_size);
}

SnesSfx::~SnesSfx() = default;

bool SnesSfx::loadPreencoded(int id, int rate, std::vector<uint8_t> brr) {
    if (id < 0 || rate <= 0 || brr.empty()) return false;
    if ((int)samples_.size() <= id) samples_.resize((size_t)id + 1);
    Sample s;
    s.brr = std::move(brr);
    s.rate = rate;
    samples_[(size_t)id] = std::move(s);
    return true;
}

int SnesSfx::loadBrrPack(const std::string& path) {
    std::FILE* f = std::fopen(gamedir::at(path).c_str(), "rb");
    if (!f) return -1;
    char magic[4] = {};
    uint32_t count = 0;
    if (std::fread(magic, 1, 4, f) != 4 || std::memcmp(magic, "BRR1", 4) != 0 ||
        std::fread(&count, 4, 1, f) != 1 || count > 2048) {
        std::fclose(f);
        return -1;
    }
    int loaded = 0;
    for (uint32_t i = 0; i < count; ++i) {
        int32_t id = -1, rate = 0;
        uint32_t len = 0;
        if (std::fread(&id, 4, 1, f) != 1 || std::fread(&rate, 4, 1, f) != 1 ||
            std::fread(&len, 4, 1, f) != 1 || len == 0 || len > 65536) {
            std::fclose(f);
            return -1;
        }
        std::vector<uint8_t> brr(len);
        if (std::fread(brr.data(), 1, len, f) != len) {
            std::fclose(f);
            return -1;
        }
        if (loadPreencoded(id, rate, std::move(brr))) ++loaded;
    }
    std::fclose(f);
    return loaded;
}

bool SnesSfx::encode(int id, const std::vector<int16_t>& stereo48k, float maxSeconds, int forceRate) {
    if (id < 0) return false;
    if ((int)samples_.size() <= id) samples_.resize(id + 1);
    size_t frames = stereo48k.size() / 2;
    if (frames == 0 || frames > (size_t)(maxSeconds * (float)kOut)) return false;
    // Short, bright effects keep 32 kHz; longer ones drop to 16 kHz like typical SNES voice clips.
    int rate = forceRate ? forceRate : frames <= (size_t)kOut * 8 / 10 ? 32000 : 16000;
    double step = (double)kOut / rate;
    size_t outN = (size_t)(frames / step);
    std::vector<int16_t> mono(outN);
    for (size_t i = 0; i < outN; ++i) {
        // box-average the source span (cheap anti-alias for the downsample)
        size_t a = (size_t)(i * step), b = std::min(frames, (size_t)((i + 1) * step));
        long acc = 0; int cnt = 0;
        for (size_t k = a; k < std::max(b, a + 1) && k < frames; ++k, ++cnt) acc += stereo48k[k * 2] + stereo48k[k * 2 + 1];
        mono[i] = (int16_t)clamp16(cnt ? (int)(acc / (2 * cnt)) : 0);
    }
    // A recording cut off in the middle of a wave would end in a click: its last 4 ms go down to nothing.
    const size_t tail = std::min<size_t>((size_t)rate / 250, outN / 4);
    for (size_t k = 0; k < tail; ++k) mono[outN - 1 - k] = (int16_t)(mono[outN - 1 - k] * (long)k / (long)tail);
    Sample s;
    s.brr = brr::encode(mono);
    s.rate = rate;
    if ((int)s.brr.size() > kRingEnd - kRingStart) return false;
    samples_[id] = std::move(s);
    return true;
}

void SnesSfx::key(int v, int id, float gain, float pan, float pitchMul) {
    const Sample& s = samples_[id];
    int len = (int)s.brr.size();
    if (ring_ + len > kRingEnd) ring_ = kRingStart;
    int start = ring_, end = ring_ + len;
    ring_ = end;
    // any voice still reading the bytes we are about to overwrite is keyed off first
    int koff = 0;
    for (int i = 0; i < 8; ++i)
        if (voices_[i].end > start && voices_[i].start < end) { koff |= 1 << i; voices_[i] = Voice{}; }
    if (koff) { dsp_->write(SPC_DSP::r_koff, koff); dsp_->run(64); dsp_->write(SPC_DSP::r_koff, 0); }
    std::memcpy(&ram_[start], s.brr.data(), len);
    ram_[kDir + v * 4 + 0] = (uint8_t)(start & 0xFF);
    ram_[kDir + v * 4 + 1] = (uint8_t)(start >> 8);
    ram_[kDir + v * 4 + 2] = (uint8_t)(start & 0xFF);
    ram_[kDir + v * 4 + 3] = (uint8_t)(start >> 8);
    voices_[v] = Voice{ start, end, ++ageCounter_ };

    int base = v << 4;
    float g = std::clamp(gain, 0.0f, 1.0f) * 127.0f * kRoom;
    float pl = std::sqrt(std::clamp(0.5f - pan * 0.5f, 0.0f, 1.0f) * 2.0f);
    float pr = std::sqrt(std::clamp(0.5f + pan * 0.5f, 0.0f, 1.0f) * 2.0f);
    dsp_->write(base | SPC_DSP::v_voll, (int)std::min(127.0f, g * pl));
    dsp_->write(base | SPC_DSP::v_volr, (int)std::min(127.0f, g * pr));
    int pitch = std::clamp((int)std::lround(s.rate * 4096.0 / 32000.0 * pitchMul), 1, 0x3FFF);   // VxPITCH
    dsp_->write(base | SPC_DSP::v_pitchl, pitch & 0xFF);
    dsp_->write(base | SPC_DSP::v_pitchh, pitch >> 8);
    dsp_->write(base | SPC_DSP::v_srcn, v);
    dsp_->write(base | SPC_DSP::v_adsr0, 0x00);     // GAIN mode
    dsp_->write(base | SPC_DSP::v_gain, 0x7F);      // direct full level
    dsp_->write(SPC_DSP::r_kon, 1 << v);
    dsp_->run(64);                                   // let KON latch (sampled every other sample)
    dsp_->write(SPC_DSP::r_kon, 0);
    activeFrames_ = kOut * 3;                       // sample + echo tail
}

bool SnesSfx::saveBrrPack(const std::string& path) const {
    std::FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    uint32_t count = 0;
    for (const Sample& s : samples_) count += !s.brr.empty();
    std::fwrite("BRR1", 1, 4, f); std::fwrite(&count, 4, 1, f);
    for (size_t i = 0; i < samples_.size(); ++i) {
        const Sample& s = samples_[i];
        if (s.brr.empty()) continue;
        const int32_t head[2] = { (int32_t)i, (int32_t)s.rate };
        const uint32_t len = (uint32_t)s.brr.size();
        std::fwrite(head, 4, 2, f); std::fwrite(&len, 4, 1, f); std::fwrite(s.brr.data(), 1, len, f);
    }
    return std::fclose(f) == 0;
}

int SnesSfx::playing() const {
    const int endx = dsp_->read(SPC_DSP::r_endx);
    int n = 0;
    for (int i = 0; i < kMaxFx; ++i) if (voices_[i].age != 0 && (!(endx & (1 << i)) || clock_ - voices_[i].at <= 256)) ++n;
    return activeFrames_ > 0 ? n : 0;
}

void SnesSfx::playQuiet(int id, float gain, float pitchMul) {
    if (!has(id)) return;
    const int v = kMaxFx + 1 + quietVoice_;
    quietVoice_ = (quietVoice_ + 1) % (8 - kMaxFx - 1);
    key(v, id, gain, 0.0f, pitchMul);
}

bool SnesSfx::encodeLoop(int id, const std::vector<int16_t>& in) {
    if (id < 0) return false;
    if (id >= (int)samples_.size()) samples_.resize((size_t)id + 1);
    const double step = kOut / 8000.0;
    size_t n = (size_t)(in.size() / 2 / step) / 16 * 16;               // to 8 kHz, whole blocks
    n = std::min<size_t>(n, (0x10000 - kLoopStart) / 9 * 16);
    if (n < 160) return false;
    std::vector<int16_t> mono(n);
    for (size_t i = 0; i < n; ++i) {
        long acc = 0;
        const size_t a = (size_t)(i * step), b = (size_t)((i + 1) * step);
        for (size_t k = a; k < b; ++k) acc += in[k * 2] + in[k * 2 + 1];
        mono[i] = (int16_t)(acc / (long)(2 * (b - a)));
    }
    Sample s; s.brr = brr::encode(mono); s.rate = 8000;
    s.brr[s.brr.size() - 9] |= 2;                                      // END + LOOP; the first block uses filter 0, so it needs no history
    samples_[id] = std::move(s);
    return true;
}

void SnesSfx::setLoop(int id, float gain) {
    if (!has(id)) return;
    loopTarget_ = std::clamp(gain, 0.0f, 1.0f); loopAsked_ = clock_;
    if (id == loopId_) return;
    if (loopVol_ > 0.02f) { loopTarget_ = 0.0f; return; }              // the other machine fades first
    const int v = kMaxFx, base = v << 4;
    const Sample& s = samples_[id];
    dsp_->write(SPC_DSP::r_koff, 1 << v); dsp_->run(64); dsp_->write(SPC_DSP::r_koff, 0);
    std::memcpy(&ram_[kLoopStart], s.brr.data(), s.brr.size());
    for (int k = 0; k < 4; ++k) ram_[kDir + v * 4 + k] = (uint8_t)(k & 1 ? kLoopStart >> 8 : kLoopStart & 0xFF);
    const int pitch = s.rate * 4096 / 32000;
    dsp_->write(base | SPC_DSP::v_voll, 0); dsp_->write(base | SPC_DSP::v_volr, 0);
    dsp_->write(base | SPC_DSP::v_pitchl, pitch & 0xFF); dsp_->write(base | SPC_DSP::v_pitchh, pitch >> 8);
    dsp_->write(base | SPC_DSP::v_srcn, v); dsp_->write(base | SPC_DSP::v_adsr0, 0x00); dsp_->write(base | SPC_DSP::v_gain, 0x7F);
    dsp_->write(SPC_DSP::r_kon, 1 << v); dsp_->run(64); dsp_->write(SPC_DSP::r_kon, 0);
    loopId_ = id; loopVol_ = 0.0f;
    activeFrames_ = std::max(activeFrames_, kOut * 3L);
}

bool SnesSfx::play(int id, float gain, float pan, float pitchMul, int priority, float again) {
    if (!has(id)) return false;
    // free voice = one whose sample ended (ENDX) or never used
    const int endx = dsp_->read(SPC_DSP::r_endx);
    // The chip clears ENDX a few samples after KON: a voice keyed a moment ago still shows the end of what it played before.
    // Two effects started together (a torch: the crack and the hiss) would take the same voice.
    auto isFree = [&](int i) { return voices_[i].age == 0 || ((endx & (1 << i)) && clock_ - voices_[i].at > 256); };
    int pick = -1;
    for (int i = 0; i < kMaxFx; ++i)
        if (!isFree(i) && voices_[i].id == id) {
            if (clock_ - voices_[i].at < (long long)(kOut * again)) return false;   // the same effect again within 50 ms: one is enough
            pick = i;
        }
    for (int i = 0; pick < 0 && i < kMaxFx; ++i) if (isFree(i)) pick = i;
    if (pick < 0) {
        pick = 0;
        for (int i = 1; i < kMaxFx; ++i)
            if (voices_[i].prio < voices_[pick].prio || (voices_[i].prio == voices_[pick].prio && voices_[i].age < voices_[pick].age)) pick = i;
        if (voices_[pick].prio > priority) return false;
    }
    key(pick, id, gain, pan, pitchMul);
    voices_[pick].id = id; voices_[pick].prio = priority; voices_[pick].at = clock_;
    return true;
}

void SnesSfx::stopAll() {
    dsp_->write(SPC_DSP::r_koff, 0xFF);
    dsp_->run(64);
    dsp_->write(SPC_DSP::r_koff, 0);
    for (auto& v : voices_) v = Voice{};
    loopId_ = -1; loopVol_ = loopTarget_ = 0.0f;
}

void SnesSfx::generate(int pairs) {
    const size_t need = (size_t)pairs * 2 + SPC_DSP::extra_size;
    if (genBuf_.size() < need) genBuf_.resize(need);
    dsp_->set_output(genBuf_.data(), (int)need);
    dsp_->run(pairs * 32);
    int got = dsp_->sample_count();
    fifo_.insert(fifo_.end(), genBuf_.begin(), genBuf_.begin() + got);
    dsp_->set_output(nullptr, 0);
}

void SnesSfx::mixInto(float* outLR, int frames, float gain) {
    clock_ += frames;
    if (loopId_ >= 0) {
        const float to = clock_ - loopAsked_ > kOut * 15 / 100 ? 0.0f : loopTarget_, step = (float)frames / (float)kOut * (to > loopVol_ ? 3.0f : 2.0f);
        loopVol_ = to > loopVol_ ? std::min(to, loopVol_ + step) : std::max(to, loopVol_ - step);
        const int vol = (int)(loopVol_ * 127.0f * kRoom), base = kMaxFx << 4;
        dsp_->write(base | SPC_DSP::v_voll, vol); dsp_->write(base | SPC_DSP::v_volr, vol);
        if (vol > 0) activeFrames_ = std::max(activeFrames_, kOut * 3L);
        else if (to <= 0.0f) { dsp_->write(SPC_DSP::r_koff, 1 << kMaxFx); dsp_->run(64); dsp_->write(SPC_DSP::r_koff, 0); loopId_ = -1; }
    }
    if (activeFrames_ <= 0) return;
    // drop consumed pairs (keep the current one for interpolation)
    if (fifoPos_ > 0) {
        fifo_.erase(fifo_.begin(), fifo_.begin() + (long)std::min(fifo_.size(), fifoPos_ * 2));
        fifoPos_ = 0;
    }
    const double step = 32000.0 / kOut;
    size_t needPairs = (size_t)std::ceil(phase_ + frames * step) + 2;
    size_t have = fifo_.size() / 2;
    if (have < needPairs) generate((int)(needPairs - have));
    double pos = phase_;
    for (int i = 0; i < frames; ++i) {
        size_t k = (size_t)pos;
        double f = pos - (double)k;
        if ((k + 1) * 2 + 1 >= fifo_.size()) break;
        float l = (float)(fifo_[k * 2] * (1.0 - f) + fifo_[(k + 1) * 2] * f);
        float r = (float)(fifo_[k * 2 + 1] * (1.0 - f) + fifo_[(k + 1) * 2 + 1] * f);
        outLR[i * 2] += l / 32768.0f * gain / kRoom;
        outLR[i * 2 + 1] += r / 32768.0f * gain / kRoom;
        pos += step;
    }
    fifoPos_ = (size_t)pos;
    phase_ = pos - (double)fifoPos_;
    activeFrames_ -= frames;
}
