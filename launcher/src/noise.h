#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// The sounds of the machine itself: disks, fan, tube, keys, speaker. All of them are computed here, no recordings.
class Noise {
public:
    enum Shot { SWITCH, TUBE, BEEP, FLOPPY, CD_SPIN, SPIN_DOWN, SEEK1, SEEK2, SEEK3, SEEK4, CD1, CD2, CD3, KEY1, KEY2, KEY3, KEY4, TICK, BLIP, READY, CHORD, MOUSE, SHOTS };
    enum Loop { FAN, DISK, CD, LOOPS };
    bool on = true, keys = true;

    void start(bool silent) {
        make();
        if (silent) return;
        SDL_AudioSpec want{}, have{};
        want.freq = R; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 512; want.callback = call; want.userdata = this;
        dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (dev_) SDL_PauseAudioDevice(dev_, 0);
    }
    void stop() { if (dev_) SDL_CloseAudioDevice(dev_); dev_ = 0; }
    void play(Shot s, float gain = 1.0f) {
        if (!on && s != BEEP && s != BLIP && s != READY && s != CHORD) return;      // the speaker and the card are no drive noises
        if (!keys && s >= KEY1 && s <= KEY4) return;
        lock(); if (play_.size() < 24) play_.push_back({ s, 0, gain }); unlock();
    }
    void seek(float gain = 1.0f) { play((Shot)(SEEK1 + next() % 4), gain); }
    void seekCd(float gain = 1.0f) { play((Shot)(CD1 + next() % 3), gain); }
    void key() { play((Shot)(KEY1 + next() % 4), .8f); }
    void loop(Loop l, float level, float seconds) { lock(); want_[l] = level; step_[l] = 1.0f / (std::max(.02f, seconds) * R); unlock(); }
    void hush() { for (int i = 0; i < LOOPS; ++i) loop((Loop)i, 0, .4f); }

private:
    static constexpr int R = 44100;
    struct Playing { int s; size_t at; float gain; };
    std::vector<float> shot_[SHOTS], loop_[LOOPS];
    std::vector<Playing> play_;
    float level_[LOOPS] = {}, want_[LOOPS] = {}, step_[LOOPS] = {};
    size_t at_[LOOPS] = {};
    SDL_AudioDeviceID dev_ = 0;
    uint32_t seed_ = 0x94;

    void lock() { if (dev_) SDL_LockAudioDevice(dev_); }
    void unlock() { if (dev_) SDL_UnlockAudioDevice(dev_); }
    uint32_t next() { seed_ ^= seed_ << 13; seed_ ^= seed_ >> 17; seed_ ^= seed_ << 5; return seed_; }
    float white() { return (float)(next() % 20001) / 10000.0f - 1.0f; }

    static void SDLCALL call(void* me, Uint8* out, int len) { static_cast<Noise*>(me)->mix(reinterpret_cast<int16_t*>(out), len / 2); }
    void mix(int16_t* out, int n) {
        for (int i = 0; i < n; ++i) {
            float v = 0;
            for (int l = 0; l < LOOPS; ++l) {
                const float want = on ? want_[l] : 0.0f;
                level_[l] += std::clamp(want - level_[l], -step_[l] - 1e-7f, step_[l] + 1e-7f);
                if (level_[l] > 0) v += loop_[l][at_[l]] * level_[l];
                at_[l] = (at_[l] + 1) % loop_[l].size();
            }
            for (auto& p : play_) if (p.at < shot_[p.s].size()) v += shot_[p.s][p.at++] * p.gain;
            out[i] = (int16_t)(std::tanh(v) * 30000.0f);
        }
        play_.erase(std::remove_if(play_.begin(), play_.end(), [this](const Playing& p) { return p.at >= shot_[p.s].size(); }), play_.end());
    }

    // a knock of something hard: a short ring in a box
    void knock(std::vector<float>& b, double at, float hz, float ms, float gain, float air = .5f) {
        const size_t o = (size_t)(at * R); const float phase = (float)(next() % 628) / 100.0f;
        for (size_t i = 0; o + i < b.size() && i < (size_t)(ms * 7 * R / 1000); ++i) {
            const float t = (float)i / R, e = std::exp(-t * 1000 / ms) * std::min(1.0f, (float)i / 6);
            b[o + i] += gain * e * ((1 - air) * std::sin(6.2832f * hz * t + phase) + air * white());
        }
    }
    static void low(std::vector<float>& b, float hz, bool round = false) {      // round: the end runs into the beginning
        const float a = 1 - std::exp(-6.2832f * hz / R); float y = 0;
        for (int k = 0; k < (round ? 2 : 1); ++k) for (float& v : b) { y += a * (v - y); if (!round || k) v = y; }
    }
    static void high(std::vector<float>& b, float hz, bool round = false) { std::vector<float> l = b; low(l, hz, round); for (size_t i = 0; i < b.size(); ++i) b[i] -= l[i]; }
    static void top(std::vector<float>& b, float peak) { float m = 1e-6f; for (float v : b) m = std::max(m, std::fabs(v)); for (float& v : b) v *= peak / m; }
    std::vector<float> air(double sec) { std::vector<float> b((size_t)(sec * R)); for (float& v : b) v = white(); return b; }

    void make() {
        const float w = 6.2832f;
        // the turning ones: whole numbers of waves in two seconds, so nothing is heard where they start again
        loop_[FAN] = air(2); low(loop_[FAN], 420, true); low(loop_[FAN], 900, true); top(loop_[FAN], .5f);
        for (size_t i = 0; i < loop_[FAN].size(); ++i) { const float t = (float)i / R; loop_[FAN][i] = .11f * (loop_[FAN][i] + .22f * std::sin(w * 118 * t) + .1f * std::sin(w * 236 * t)); }
        loop_[DISK] = air(2); high(loop_[DISK], 2200, true); top(loop_[DISK], .12f);
        for (size_t i = 0; i < loop_[DISK].size(); ++i) { const float t = (float)i / R; loop_[DISK][i] = .12f * (loop_[DISK][i] + .3f * std::sin(w * 75 * t) + .24f * std::sin(w * 600 * t) * (1 + .3f * std::sin(w * 2 * t)) + .08f * std::sin(w * 1200 * t)); }
        loop_[CD] = air(2); high(loop_[CD], 500, true); low(loop_[CD], 2600, true); top(loop_[CD], .5f);
        for (size_t i = 0; i < loop_[CD].size(); ++i) { const float t = (float)i / R; loop_[CD][i] = .15f * (loop_[CD][i] * (1 + .35f * std::sin(w * 13 * t)) + .2f * std::sin(w * 204 * t)); }

        auto& sw = shot_[SWITCH]; sw.assign(R / 3, 0); knock(sw, 0, 900, 5, .8f); knock(sw, .012, 380, 14, .9f, .25f); knock(sw, .015, 2300, 2, .5f);
        auto& tb = shot_[TUBE]; tb.assign(R, 0); knock(tb, 0, 1500, 3, .5f);
        for (size_t i = 0; i < tb.size(); ++i) { const float t = (float)i / R; tb[i] += .5f * std::exp(-t * 5.5f) * (std::sin(w * 100 * t) + .4f * std::sin(w * 200 * t) + .2f * std::sin(w * 50 * t)) * std::min(1.0f, t * 60); }
        auto& bp = shot_[BEEP]; bp.assign((size_t)(.17 * R), 0);
        for (size_t i = 0; i < bp.size(); ++i) bp[i] = std::fmod((float)i * 896 / R, 1.0f) < .5f ? .22f : -.22f;
        low(bp, 3800); high(bp, 300);
        for (int s = 0; s < 4; ++s) {                       // the arm of the hard disk runs over the tracks
            auto& b = shot_[SEEK1 + s]; const int n = 2 + s * 3; b.assign((size_t)((.06 + n * .024) * R), 0);
            double at = 0;
            for (int k = 0; k < n; ++k) { const float g = .5f + .5f * (float)(next() % 100) / 100; knock(b, at, 1300 + (float)(next() % 900), 1.3f, .42f * g, .6f); knock(b, at, 210, 6, .22f * g, .1f); at += .007 + .02 * (next() % 100) / 100; }
        }
        for (int s = 0; s < 3; ++s) {                       // the sledge of the CD: a small motor and a stop
            auto& b = shot_[CD1 + s]; const float len = .12f + .09f * s; b.assign((size_t)((len + .08f) * R), 0); float ph = 0;
            for (size_t i = 0; i < (size_t)(len * R); ++i) { const float t = (float)i / R, e = std::min({ 1.0f, t * 60, (len - t) * 60 }); ph += (420 + 900 * t / len) / R; b[i] += e * (.10f * (std::fmod(ph, 1.0f) - .5f) + .05f * white()); }
            low(b, 3000); knock(b, len, 700, 5, .3f, .4f);
        }
        auto& fl = shot_[FLOPPY]; fl.assign((size_t)(.75 * R), 0);
        for (int k = 0; k < 34; ++k) knock(fl, .02 + k * .0062, 170 + (k & 1) * 40, 4, .34f, .22f);
        for (int k = 0; k < 34; ++k) knock(fl, .34 + k * .0062, 150 + (k & 1) * 40, 4, .34f, .22f);
        low(fl, 2600);
        auto& cs = shot_[CD_SPIN]; cs = air(2.6); float y = 0, z = 0, ph = 0;
        for (size_t i = 0; i < cs.size(); ++i) { const float t = (float)i / cs.size(), hz = 200 + 2300 * t * t, a = 1 - std::exp(-w * hz / R); y += a * (cs[i] - y); z += a * .3f * (y - z); ph += (30 + 180 * t) / R; cs[i] = .30f * std::sin(3.1416f * std::min(1.0f, t * 1.15f)) * ((y - z) * 1.4f + .12f * std::sin(w * ph)); }
        auto& sd = shot_[SPIN_DOWN]; sd.assign(R * 2, 0); ph = 0;
        for (size_t i = 0; i < sd.size(); ++i) { const float t = (float)i / sd.size(); ph += 600 * (1 - t) * (1 - t) / R; sd[i] = .05f * (1 - t) * (std::sin(w * ph) + .6f * std::sin(w * ph / 8)); }
        for (int s = 0; s < 4; ++s) { auto& b = shot_[KEY1 + s]; b.assign(R / 10, 0); knock(b, 0, 2100 + 260 * s, 2, .20f, .7f); knock(b, .004, 520 + 60 * s, 7, .16f, .3f); knock(b, .055, 2600, 1.5f, .07f, .7f); }
        // the speaker of the computer: a square wave, one note at a time
        auto speaker = [&](std::vector<float>& b, std::initializer_list<std::pair<float, float>> notes, float gain) {
            b.clear(); double turn = 0;
            for (const auto& q : notes) for (int i = 0, n = (int)(q.second * R); i < n; ++i) { turn += q.first / R; b.push_back(q.first > 0 ? (std::fmod(turn, 1.0) < .5 ? gain : -gain) : 0.0f); }
            b.resize(b.size() + R / 50, 0); low(b, 3800); high(b, 300);
        };
        speaker(shot_[BLIP], { { 1194.f, .022f } }, .10f);
        speaker(shot_[READY], { { 784.f, .07f }, { 0.f, .025f }, { 1047.f, .12f } }, .16f);
        auto& ch = shot_[CHORD]; ch.assign((size_t)(2.2 * R), 0);                            // the test of the card: four notes of FM, one upon another, as the setup programs played
        static const float kNotes[] = { 261.63f, 329.63f, 392.f, 523.25f };
        for (int k = 0; k < 4; ++k) for (size_t i = (size_t)(k * .16 * R); i < ch.size(); ++i) { const float t = (float)(i - (size_t)(k * .16 * R)) / R, e = std::min(1.0f, t * 200) * std::exp(-t * 2.4f) * std::min(1.0f, (float)(ch.size() - i) / 2000); ch[i] += .13f * e * std::sin(w * kNotes[k] * t + 2.6f * std::exp(-t * 5) * std::sin(w * kNotes[k] * 2 * t)); }
        auto& mo = shot_[MOUSE]; mo.assign(R / 8, 0); knock(mo, 0, 3100, 1.2f, .13f, .5f); knock(mo, .075, 2500, 1.1f, .07f, .5f);
        shot_[TICK].assign(R / 50, 0); knock(shot_[TICK], 0, 2400, .8f, .06f, .5f);
    }
};
