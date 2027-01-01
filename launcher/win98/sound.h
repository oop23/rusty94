#pragma once
#include "classic.h"
#include <atomic>
#include <algorithm>
#include <functional>
#include <thread>
#include <vector>
#define STB_VORBIS_HEADER_ONLY
#include "../../third_party/stb/stb_vorbis.c"

// The tune while SETUP is open: one longer piece of the game, over and over and not too loud, from the first window to the last, as
// PlayMMedia played it in those days (asynchronous, continuous). It is read from the game's own files, so it weighs nothing more.
// Plain Windows sound; no device, no file: silence, nobody is told.
class Band {
public:
    std::function<std::vector<char>(const wchar_t*)> fetch;       // a file of the disc, by its name; called from the thread
    ~Band() { end_ = true; if (t_.joinable()) t_.join(); }
    bool music() const { return music_; }
    void music(bool on) { music_ = on; if (on) begin(); }
    void render(int16_t* o, int n) {                         // n pairs; public for the tests
        std::vector<float> m((size_t)n * 2);
        if (music_ || vol_ > 0) for (int i = 0; i < n && open(); ++i) {      // the tune runs at a rate of its own
            for (at_ += rate_; at_ >= 1; at_ -= 1) { std::copy(b_, b_ + 2, a_); if (stb_vorbis_get_samples_float_interleaved(v_, 2, b_, 2) < 1) { stb_vorbis_seek_start(v_); b_[0] = b_[1] = 0; } }
            for (size_t c = 0; c < 2; ++c) m[(size_t)i * 2 + c] = a_[c] + (b_[c] - a_[c]) * (float)at_;
        }
        for (int i = 0; i < n; ++i) {
            vol_ = std::clamp(vol_ + (music_ && !end_ ? 1.f : -1.f) / (.9f * 44100), 0.f, 1.f);
            for (int c = 0; c < 2; ++c) o[i * 2 + c] = (int16_t)std::clamp(m[(size_t)(i * 2 + c)] * vol_ * .48f * 32767, -32767.f, 32767.f);
        }
    }
private:
    std::thread t_; std::atomic<bool> end_{ false }, music_{ false }; float vol_ = 0, a_[2] = {}, b_[2] = {}; double at_ = 0, rate_ = 1; bool tried_ = false; std::vector<char> file_; stb_vorbis* v_ = nullptr;

    bool open() {
        if (tried_) return v_ != nullptr;
        tried_ = true; if (fetch) file_ = fetch(L"assets/cd_audio/title.ogg");
        if (!file_.empty()) v_ = stb_vorbis_open_memory((const unsigned char*)file_.data(), (int)file_.size(), nullptr, nullptr);
        if (v_) rate_ = stb_vorbis_get_info(v_).sample_rate / 44100.0;
        return v_ != nullptr;
    }
    void begin() { if (t_.joinable() || app.testing || app.silent) return; t_ = std::thread([this] { run(); }); }
    void run() {
        WAVEFORMATEX w{}; w.wFormatTag = WAVE_FORMAT_PCM; w.nChannels = 2; w.nSamplesPerSec = 44100; w.wBitsPerSample = 16; w.nBlockAlign = 4; w.nAvgBytesPerSec = 44100 * 4;
        HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr); HWAVEOUT o = nullptr;
        if (ready && waveOutOpen(&o, WAVE_MAPPER, &w, (DWORD_PTR)ready, 0, CALLBACK_EVENT) == MMSYSERR_NOERROR) {
            constexpr int N = 4, LEN = 4096; std::vector<int16_t> b[N]; WAVEHDR h[N]{};
            for (int i = 0; i < N; ++i) { b[i].resize(LEN * 2); h[i].lpData = (LPSTR)b[i].data(); h[i].dwBufferLength = LEN * 4; waveOutPrepareHeader(o, &h[i], sizeof h[i]); h[i].dwFlags |= WHDR_DONE; }
            for (int rest = 6; rest > 0;) {                  // after the last word a little is played on, so that the tune can fade
                for (int i = 0; i < N && rest > 0; ++i) if (h[i].dwFlags & WHDR_DONE) { if (end_) --rest; render(b[i].data(), LEN); waveOutWrite(o, &h[i], sizeof h[i]); }
                WaitForSingleObject(ready, 100);
            }
            waveOutReset(o); for (WAVEHDR& i : h) waveOutUnprepareHeader(o, &i, sizeof i);
            waveOutClose(o);
        }
        if (ready) CloseHandle(ready);
        if (v_) stb_vorbis_close(v_);
        v_ = nullptr;
    }
};
