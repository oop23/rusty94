#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "game_folder.h"

// BRR, the packed samples of the S-DSP: 16 dots of sound in 9 bytes. UltimaChip R plays its effects from them; a machine with
// little memory keeps the recorded effects this way too (NAME.brr, tools/pack_common.py) and unpacks them while they sound.
namespace brr {
inline int clamp16(int v) { return v < -32768 ? -32768 : (v > 32767 ? 32767 : v); }

// Decode one nibble exactly like SPC_DSP::decode_brr (state p1/p2 are the doubled outputs).
inline int decode(int nib, int shift, int filter, int p1raw, int p2raw) {
    int s = (nib * (1 << shift)) >> 1;
    int p1 = p1raw, p2 = p2raw >> 1;
    if (filter >= 2) {
        s += p1; s -= p2;
        if (filter == 2) { s += p2 >> 4; s += (p1 * -3) >> 6; }
        else             { s += (p1 * -13) >> 7; s += (p2 * 3) >> 4; }
    } else if (filter == 1) {
        s += p1 >> 1; s += (-p1) >> 5;
    }
    s = clamp16(s);
    return (int16_t)(s * 2);
}

// Greedy BRR encoder: per 16-sample block try every filter/shift and keep the lowest error.
inline std::vector<uint8_t> encode(const std::vector<int16_t>& pcm) {
    std::vector<uint8_t> out;
    int n = (int)pcm.size();
    int blocks = std::max(1, (n + 15) / 16);
    int p1 = 0, p2 = 0;
    for (int b = 0; b < blocks; ++b) {
        int16_t in[16];
        for (int i = 0; i < 16; ++i) { int k = b * 16 + i; in[i] = k < n ? pcm[k] : 0; }
        long long bestErr = -1;
        uint8_t best[9] = {};
        int bp1 = 0, bp2 = 0;
        for (int filter = 0; filter < 4; ++filter) {
            if (b == 0 && filter) break;      // first block: no history
            for (int shift = 0; shift <= 12; ++shift) {
                int q1 = p1, q2 = p2;
                long long err = 0;
                uint8_t blk[9] = {};
                blk[0] = (uint8_t)((shift << 4) | (filter << 2));
                for (int i = 0; i < 16; ++i) {
                    // target is the doubled output; pick the nibble whose decode lands closest
                    int bestNib = 0, bestOut = 0; long long be = -1;
                    for (int nib = -8; nib <= 7; ++nib) {
                        int o = decode(nib, shift, filter, q1, q2);
                        long long e = (long long)(o - in[i]) * (o - in[i]);
                        if (be < 0 || e < be) { be = e; bestNib = nib; bestOut = o; }
                    }
                    err += be;
                    if (bestErr >= 0 && err >= bestErr) break;
                    q2 = q1; q1 = bestOut;
                    blk[1 + i / 2] |= (uint8_t)((bestNib & 0x0F) << ((i & 1) ? 0 : 4));
                }
                if (bestErr < 0 || err < bestErr) {
                    bestErr = err; std::memcpy(best, blk, 9); bp1 = q1; bp2 = q2;
                }
            }
        }
        p1 = bp1; p2 = bp2;
        if (b == blocks - 1) best[0] |= 1;    // END, no loop -> voice releases
        out.insert(out.end(), best, best + 9);
    }
    return out;
}

struct Sound {                                                // one channel
    std::vector<uint8_t> data;
    uint32_t rate = 0, frames = 0;
    bool empty() const { return data.empty(); }
    bool read(const std::string& path) {
        std::FILE* f = std::fopen(gamedir::at(path).c_str(), "rb");
        if (!f) return false;
        uint32_t h[3] = {};
        bool ok = std::fread(h, 4, 3, f) == 3 && std::memcmp(h, "BRRS", 4) == 0 && h[1] >= 4000 && h[1] <= 48000 && h[2] && h[2] < 48000u * 60;
        if (ok) { rate = h[1]; frames = h[2]; data.resize((size_t)((frames + 15) / 16) * 9); ok = std::fread(data.data(), 1, data.size(), f) == data.size(); }
        std::fclose(f);
        if (!ok) data.clear();
        return ok;
    }
    bool write(const std::string& path) const {
        std::FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) return false;
        const uint32_t h[2] = { rate, frames };
        const bool ok = std::fwrite("BRRS", 1, 4, f) == 4 && std::fwrite(h, 4, 2, f) == 2 && std::fwrite(data.data(), 1, data.size(), f) == data.size();
        return std::fclose(f) == 0 && ok;
    }
};

class Player {                                                // where one sounding effect is in its sample
public:
    // the next dot of the card, `step` = rate of the sample / rate of the card in 65536ths; false: it is over
    bool next(const Sound& s, uint32_t step, int& v) {
        const uint32_t at = (uint32_t)(pos_ >> 16);
        if (at >= s.frames) return false;
        while (have_ < at + 2) {                              // this dot and the one it leans to
            if ((have_ & 15) == 0) open(s, have_ >> 4);
            last_ = now_; now_ = have_ < s.frames ? dot_[have_ & 15] : now_;
            ++have_;
        }
        v = last_ + (int)((int64_t)(now_ - last_) * (int)(pos_ & 0xFFFF) >> 16);
        pos_ += step;
        return true;
    }
private:
    uint64_t pos_ = 0;
    uint32_t have_ = 0;                                       // dots taken so far; now_ is the last of them
    int last_ = 0, now_ = 0, p1_ = 0, p2_ = 0;
    int16_t dot_[16] = {};
    void open(const Sound& s, uint32_t block) {
        const size_t o = (size_t)block * 9;
        if (o + 9 > s.data.size()) { std::memset(dot_, 0, sizeof dot_); return; }
        const uint8_t* b = &s.data[o];
        for (int i = 0; i < 16; ++i) {
            int nib = b[1 + i / 2] >> (i & 1 ? 0 : 4) & 15;
            if (nib > 7) nib -= 16;
            const int out = decode(nib, b[0] >> 4, b[0] >> 2 & 3, p1_, p2_);
            p2_ = p1_; p1_ = out; dot_[i] = (int16_t)out;
        }
    }
};
inline uint32_t stepOf(const Sound& s, int cardRate) { return (uint32_t)(((uint64_t)s.rate << 16) / (uint32_t)cardRate); }
}
