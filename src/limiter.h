#pragma once
// Stereo look-ahead peak limiter: the gain is already down when a peak arrives, so nothing is clipped or folded into
// distortion however many effects pile up. Below the ceiling the signal passes unchanged (delayed by kLook frames).
#include <algorithm>
#include <cmath>

class PeakLimiter {
public:
    PeakLimiter(float ceiling, float releaseMs) : ceil_(ceiling), rel_(1.0f - std::exp(-1.0f / (releaseMs * 48.0f))) {
        for (int i = 0; i < kLook; ++i) { gain_[i] = 1.0f; dl_[i] = dr_[i] = 0.0f; }
    }
    void process(float& l, float& r) {
        const float peak = std::max(std::fabs(l), std::fabs(r));
        const float want = peak > ceil_ ? ceil_ / peak : 1.0f;
        // hold the lowest wish for one window, then release; the box average below reaches it exactly on time
        if (want <= held_) { held_ = want; hold_ = kLook; }
        else if (hold_ > 0) --hold_;
        else held_ = std::min(want, held_ + (1.0f - held_) * rel_);
        sum_ += (double)held_ - gain_[pos_];
        gain_[pos_] = held_;
        const float ol = dl_[pos_], orr = dr_[pos_];
        dl_[pos_] = l; dr_[pos_] = r;
        pos_ = (pos_ + 1) % kLook;
        if (pos_ == 0) { sum_ = 0.0; for (float g : gain_) sum_ += g; }   // no rounding drift
        now_ = (float)(sum_ / kLook);
        l = std::clamp(ol * now_, -1.0f, 1.0f);
        r = std::clamp(orr * now_, -1.0f, 1.0f);
    }
    float gain() const { return now_; }

private:
    static constexpr int kLook = 96;   // 2 ms at 48 kHz
    float ceil_, rel_;
    float gain_[kLook], dl_[kLook], dr_[kLook];
    double sum_ = kLook;
    float held_ = 1.0f, now_ = 1.0f;
    int pos_ = 0, hold_ = 0;
};
