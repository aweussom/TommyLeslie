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
#include "CalfRotary.h"
#include "leslie_amp.hpp"

class Rotary
{
public:
    enum Speed { Slow, Fast, Stop };
    enum Model { LazyWheel, SetBfree, Calf };
    static constexpr int kChunk = 64; // the rotors' speed moves once per chunk

    // allocates: not on the audio thread
    // functions: the table whirl.c registers its MIDI functions in; the plug-in of this folder has none, an organ has
    void prepare (double rate, Speed speed, Model model, void* functions = nullptr)
    {
        rate_ = rate;
        whirl_.reset (allocWhirl());
        initWhirl (whirl_.get(), functions, rate);
        amp_ = std::make_unique<lazywheel::LeslieAmp>();
        amp_->setup (rate);
        ampMix_ = -1.0f;
        mic_ = -1.0f;
        slow_ = fast_ = up_ = down_ = -1.0f;
        speed_ = speed;
        between_ = -1.0f;
        model_ = model;
        calfMix_ = model == Calf ? 1.0f : 0.0f;
        calf_.prepare (rate);
        calf_.setSpeed (position (speed));
        calf_.jump();
        // LazyWheel's high-pass in the drum is moved in front of the rotors, where it can be faded out without a click (setBfree has none)
        for (auto* f : { whirl_->wofL, whirl_->wofR })
            f[a1] = f[a2] = f[b1] = f[b2] = 0, f[b0] = 1;
        const double w0 = 6.283185307179586 * 80.0 / rate, c = std::cos (w0), al = std::sin (w0) / 1.4, n = 1 + al;
        hp_[0] = (1 + c) / 2 / n, hp_[1] = -2 * hp_[0], hp_[2] = hp_[0], hp_[3] = -2 * c / n, hp_[4] = (1 - al) / n;
        hpX_ = hpY_ = 0;
        tight_ = model == SetBfree ? 0.0f : 1.0f;
        setSpeeds (1.0f, 1.0f, 1.0f, 1.0f);
        auto* w = whirl_.get(); // at speed from the first sample, not starting from a standstill
        w->hornIncr = w->hornTarget;
        w->drumIncr = w->drumTarget;
        w->hornAcDc = w->drumAcDc = 0;
    }

    void setSpeed (Speed s)
    {
        if (s == speed_ && between_ < 0)
            return;
        between_ = -1.0f;
        setRevSelect (whirl_.get(), code (speed_ = s));
        calf_.setSpeed (position (s));
    }
    // a speed between slow (0) and fast (1), in even ratios; the rotors reach it in their own time, as the two fixed ones
    void setSpeedBetween (float at)
    {
        if (at <= 0.0f || at >= 1.0f)
            return setSpeed (at <= 0.0f ? Slow : Fast);
        if (at == between_)
            return;
        speed_ = at < 0.5f ? Slow : Fast;
        between_ = at;
        aimBetween();
    }
    // LazyWheel and setBfree are one rotor: LazyWheel's lets less of the lowest bass through. Calf's is another one, faded in and out
    void setModel (Model m)
    {
        if (m == Calf && model_ != Calf && calfMix_ <= 0)
        {
            calf_.clear();
            calf_.jump();
        }
        model_ = m;
    }
    // as shares of the cabinet's own: 1 is 40 and 423 turns a minute for the horn, 36 and 357 for the drum; up and down: how long
    // they take to a faster and to a slower speed
    void setSpeeds (float slow, float fast, float up, float down)
    {
        if (slow == slow_ && fast == fast_ && up == up_ && down == down_)
            return;
        slow_ = slow, fast_ = fast, up_ = up, down_ = down;
        auto* w = whirl_.get();
        w->hornRPMslow = 40.32f * slow, w->drumRPMslow = 36.0f * slow;
        w->hornRPMfast = 423.36f * fast, w->drumRPMfast = 357.3f * fast;
        w->hornAcc = 0.161f * up, w->hornDec = 0.321f * down;
        w->drumAcc = 4.127f * up, w->drumDec = 1.371f * down;
        calf_.setSpeeds (slow, fast, up, down);
        computeRotationSpeeds (w);
        setRevSelect (w, code (speed_));
        if (between_ >= 0)
            aimBetween();
    }
    void setAmp (bool on, float drive)
    {
        ampOn_ = on;
        if (drive != drive_ || ampMix_ < 0)
            amp_->setDrive (drive_ = drive); // it glides by itself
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
        calf_.setWidth (width);
    }
    // horn against drum, and the share that leaves the cabinet past the rotors
    void setBalance (float hornDb, float direct)
    {
        auto* w = whirl_.get();
        w->hornLevel = 0.7f * std::pow (10.0f, 0.05f * hornDb);
        w->leakLevel = direct;
        calf_.setHorn (std::pow (10.0, 0.05 * hornDb));
        w->leakage = w->leakLevel * w->hornLevel;
    }

    void process (float* in, float* left, float* right, int n)
    {
        for (int at = 0; at < n; at += kChunk)
        {
            const int m = std::min (kChunk, n - at);
            if (const float step = micTarget_ - mic_; step != 0)
                openb3_whirl_set_mic (whirl_.get(), mic_ += std::clamp (step, -0.03f, 0.03f));
            amplify (in + at, m);
            const float goal = model_ == Calf ? 1.0f : 0.0f;
            // the rotor of whirl.c always turns: its speed must not stand still while it is not heard
            const float fade = float (1.0 / (0.03 * rate_));
            for (int i = 0; i < m; ++i)
            {
                const double x = in[at + i], y = hp_[0] * x + hpX_;
                hpX_ = hp_[1] * x - hp_[3] * y + hpY_;
                hpY_ = hp_[2] * x - hp_[4] * y;
                tight_ += std::clamp ((model_ == SetBfree ? 0.0f : 1.0f) - tight_, -fade, fade);
                rotorIn_[i] = float (x + tight_ * (y - x));
            }
            whirlProc3 (whirl_.get(), rotorIn_, left + at, right + at, a_, b_, size_t (m));
            if (calfMix_ > 0 || goal > 0)
            {
                calf_.process (in + at, a_, b_, m);
                for (int i = 0; i < m; ++i)
                {
                    calfMix_ += std::clamp (goal - calfMix_, -fade, fade);
                    left[at + i] += calfMix_ * (kCalfLevel * a_[i] - left[at + i]);
                    right[at + i] += calfMix_ * (kCalfLevel * b_[i] - right[at + i]);
                }
            }
        }
    }

    double hornTurns() const { return model_ == Calf ? calf_.hornTurns() : whirl_->hornIncr * rate_ * 60.0; } // a minute
    double drumTurns() const { return whirl_->drumIncr * rate_ * 60.0; }

private:
    static constexpr float kCalfLevel = 1.45f; // as loud as the others, an organ and a Rhodes phrase
    void aimBetween()
    {
        auto* w = whirl_.get();
        auto aim = [this] (double slow, double fast, double& target, double now, int& direction)
        {
            target = slow * std::pow (fast / slow, double (between_)) / (60.0 * rate_);
            direction = now < target ? 1 : now > target ? -1 : 0;
        };
        aim (w->hornRPMslow, w->hornRPMfast, w->hornTarget, w->hornIncr, w->hornAcDc);
        aim (w->drumRPMslow, w->drumRPMfast, w->drumTarget, w->drumIncr, w->drumAcDc);
        const double ratio = 400.0 * fast_ / (48.0 * slow_);
        calf_.setSpeed (std::abs (ratio - 1.0) < 1e-6 ? 0.0 : (std::pow (ratio, double (between_)) - 1.0) / (ratio - 1.0));
    }
    float between_ = -1.0f; // a speed between slow and fast; below 0: one of the fixed ones
    static int position (Speed s) { return s == Slow ? 0 : s == Fast ? 1 : -1; }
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
    CalfRotary calf_;
    Model model_ = LazyWheel;
    float calfMix_ = 0;
    double hp_[5] {}, hpX_ = 0, hpY_ = 0;
    float tight_ = 1, rotorIn_[kChunk] {};
    double rate_ = 48000;
    Speed speed_ = Slow;
    bool ampOn_ = true;
    float ampMix_ = -1, drive_ = -1, mic_ = -1, micTarget_ = 42, slow_ = -1, fast_ = -1, up_ = -1, down_ = -1;
    float a_[kChunk] {}, b_[kChunk] {};
};
