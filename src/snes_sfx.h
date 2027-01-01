#pragma once
// UltimaChip R sound effects: every SFX is BRR-encoded once at load and played on a real
// SNES S-DSP emulation (blargg SPC_DSP, built into libsvgm_rusty.a) with its 8-tap FIR echo.
// The S-DSP runs at its native 32 kHz and is resampled to the 48 kHz mixer.
#include <cstdint>
#include <string>
#include <vector>
#include <memory>

class SPC_DSP;

class SnesSfx {
public:
    SnesSfx();
    ~SnesSfx();
    // stereo48k: interleaved stereo 16-bit at 48 kHz. Long clips (> maxSeconds) are not encoded.
    bool encode(int id, const std::vector<int16_t>& stereo48k, float maxSeconds = 2.2f, int forceRate = 0);
    bool loadPreencoded(int id, int rate, std::vector<uint8_t> brr);
    int loadBrrPack(const std::string& path);
    bool saveBrrPack(const std::string& path) const;
    bool has(int id) const { return id >= 0 && id < (int)samples_.size() && !samples_[id].brr.empty(); }
    // At most kMaxFx effects sound at once, as in the SNES games (the other voices belong to the music). A free voice
    // first; the same effect restarts its own voice; otherwise the lowest priority gives way, or the new one is dropped.
    static constexpr int kMaxFx = 3;
    bool play(int id, float gain, float pan = 0.0f, float pitchMul = 1.0f, int priority = 2, float again = 0.05f);   // again: the same effect not sooner than this
    int playing() const;
    // A machine that goes on (a crate dragged, a lift): one looped sample on voice kMaxFx, in 8 KB of RAM of its own. Call it
    // every frame while the thing moves; 0.15 s after the last call it fades out by itself.
    // Steps, petals: the free voices above the machine's, so that they never take one from an effect.
    void playQuiet(int id, float gain, float pitchMul = 1.0f);
    bool encodeLoop(int id, const std::vector<int16_t>& stereo48k);
    void setLoop(int id, float gain);
    void stopAll();
    // Renders `frames` stereo frames at 48 kHz into out (interleaved float, ADDED to existing content).
    void mixInto(float* outLR, int frames, float gain);
    bool active() const { return activeFrames_ > 0; }

private:
    struct Sample { std::vector<uint8_t> brr; int rate = 32000; };
    int quietVoice_ = 0;
    int loopId_ = -1; float loopVol_ = 0.0f, loopTarget_ = 0.0f; long long loopAsked_ = 0;
    struct Voice { int start = 0, end = 0; uint32_t age = 0; int id = -1, prio = 0; long long at = 0; };
    void generate(int pairs);
    void key(int voice, int id, float gain, float pan, float pitchMul = 1.0f);

    std::unique_ptr<SPC_DSP> dsp_;
    std::vector<uint8_t> ram_, echo_;
    std::vector<Sample> samples_;
    Voice voices_[8];
    uint32_t ageCounter_ = 0;
    int ring_ = 0x0300;
    std::vector<int16_t> fifo_;   // 32 kHz stereo pairs not yet consumed
    std::vector<int16_t> genBuf_; // reusable scratch buffer (zero alloc on audio thread)
    size_t fifoPos_ = 0;
    double phase_ = 0.0;           // fractional position between fifo_[fifoPos_] and the next pair
    long long clock_ = 0;          // 48 kHz frames mixed so far
    long activeFrames_ = 0;        // keep rendering while voices or the echo tail may still sound
};
