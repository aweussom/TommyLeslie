// SPDX-License-Identifier: AGPL-3.0-or-later
// Rotary.h - the cabinet: power amplifier, horn and drum, two microphones. Mono in, stereo out, any sample rate up to 192 kHz.
#pragma once

#include <algorithm>
#include <cmath>
#include <memory>

extern "C"
{
#include "whirl.h"
}
#include "leslie_amp.hpp"

class Rotary
{
public:
    enum Speed { Slow, Fast, Stop };
    static constexpr int kChunk = 64; // the rotors' speed moves once per chunk

    // allocates: not on the audio thread
    void prepare (double rate, Speed speed)
    {
        rate_ = rate;
        whirl_.reset (allocWhirl());
        initWhirl (whirl_.get(), nullptr, rate);
        amp_ = std::make_unique<lazywheel::LeslieAmp>();
        amp_->setup (rate);
        ampMix_ = -1.0f;
        mic_ = -1.0f;
        slow_ = fast_ = ramp_ = -1.0f;
        speed_ = speed;
        setSpeeds (1.0f, 1.0f, 1.0f);
        auto* w = whirl_.get(); // at speed from the first sample, not starting from a standstill
        w->hornIncr = w->hornTarget;
        w->drumIncr = w->drumTarget;
        w->hornAcDc = w->drumAcDc = 0;
    }

    void setSpeed (Speed s)
    {
        if (s != speed_)
            setRevSelect (whirl_.get(), code (speed_ = s));
    }
    // as shares of the cabinet's own: 1 is 40 and 423 turns a minute for the horn, 36 and 357 for the drum
    void setSpeeds (float slow, float fast, float ramp)
    {
        if (slow == slow_ && fast == fast_ && ramp == ramp_)
            return;
        slow_ = slow, fast_ = fast, ramp_ = ramp;
        auto* w = whirl_.get();
        w->hornRPMslow = 40.32f * slow, w->drumRPMslow = 36.0f * slow;
        w->hornRPMfast = 423.36f * fast, w->drumRPMfast = 357.3f * fast;
        w->hornAcc = 0.161f * ramp, w->hornDec = 0.321f * ramp;
        w->drumAcc = 4.127f * ramp, w->drumDec = 1.371f * ramp;
        computeRotationSpeeds (w);
        setRevSelect (w, code (speed_));
    }
    void setAmp (bool on, float drive)
    {
        ampOn_ = on;
        if (drive != drive_ || ampMix_ < 0)
            amp_->setDrive (drive_ = drive);
        if (ampMix_ < 0)
        {
            ampMix_ = on ? 1.0f : 0.0f;
            amp_->reset();
        }
    }
    void setMicrophones (float cm, float width)
    {
        micTarget_ = cm;
        if (mic_ < 0)
            openb3_whirl_set_mic (whirl_.get(), mic_ = cm);
        fsetHornMicWidth (whirl_.get(), 1.0f - width);
        fsetDrumMicWidth (whirl_.get(), 1.0f - width);
    }
    // horn against drum, and the share that leaves the cabinet past the rotors
    void setBalance (float hornDb, float direct)
    {
        auto* w = whirl_.get();
        w->hornLevel = 0.7f * std::pow (10.0f, 0.05f * hornDb);
        w->leakLevel = direct;
        w->leakage = w->leakLevel * w->hornLevel;
    }

    void process (float* in, float* left, float* right, int n)
    {
        for (int at = 0; at < n; at += kChunk)
        {
            const int m = std::min (kChunk, n - at);
            if (const float step = micTarget_ - mic_; step != 0)
                openb3_whirl_set_mic (whirl_.get(), mic_ += std::clamp (step, -0.1f, 0.1f));
            amplify (in + at, m);
            whirlProc3 (whirl_.get(), in + at, left + at, right + at, a_, b_, size_t (m));
        }
    }

    double hornTurns() const { return whirl_->hornIncr * rate_ * 60.0; } // a minute
    double drumTurns() const { return whirl_->drumIncr * rate_ * 60.0; }

private:
    static int code (Speed s) { return s == Slow ? WHIRL_SLOW : s == Fast ? WHIRL_FAST : WHIRL_STOP; }

    void amplify (float* x, int n)
    {
        const float goal = ampOn_ ? 1.0f : 0.0f;
        if (ampMix_ <= 0 && goal <= 0)
            return;
        if (ampMix_ <= 0)
            amp_->reset();
        std::copy_n (x, n, a_);
        amp_->process (a_, n);
        const float step = float (1.0 / (0.03 * rate_));
        for (int i = 0; i < n; ++i)
        {
            ampMix_ += std::clamp (goal - ampMix_, -step, step);
            x[i] += ampMix_ * (a_[i] - x[i]);
        }
    }

    struct Free { void operator() (b_whirl* w) const { freeWhirl (w); } };
    std::unique_ptr<b_whirl, Free> whirl_;
    std::unique_ptr<lazywheel::LeslieAmp> amp_;
    double rate_ = 48000;
    Speed speed_ = Slow;
    bool ampOn_ = true;
    float ampMix_ = -1, drive_ = -1, mic_ = -1, micTarget_ = 42, slow_ = -1, fast_ = -1, ramp_ = -1;
    float a_[kChunk] {}, b_[kChunk] {};
};
