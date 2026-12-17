// SPDX-License-Identifier: LGPL-2.1-or-later
// Copyright (C) 2001-2010 Krzysztof Foltman, Markus Schmidt, Thor Harald Johansen and others
// CalfRotary.h - the rotary speaker of the Calf plugin pack (src/modules_mod.cpp at a1b72e1), written out again for this plug-in on 2026-12-17:
// floating point, any sample rate, its default settings (modulation .6, reflection .3, shift and spacing .5, microphones .7) fixed. Its atan() on
// the input is left out: the amplifier before it does that work.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

class CalfRotary
{
public:
    void prepare (double rate)
    {
        rate_ = rate;
        scale_ = rate / 48000.0; // Calf counts its delays in samples
        delay_.assign (size_t (1) << int (std::ceil (std::log2 (400.0 * scale_))), 0.0f);
        low_[0].lowpass (800.0, 0.7, rate);
        low_[1].lowpass (800.0, 0.7, rate);
        for (auto* f : { &high_[0], &high_[1] })
            f->bandpass (2000.0, 0.7, rate);
        for (auto* f : { &damper_[0], &damper_[1] })
            f->bandpass (1000.0, 0.7, rate);
    }
    void clear()
    {
        std::fill (delay_.begin(), delay_.end(), 0.0f);
        for (auto* pair : { low_, high_, damper_ })
            pair[0].x = pair[0].y = pair[1].x = pair[1].y = 0;
    }
    // -1 standing still, 0 slow, 1 fast, and anything between these two
    void setSpeed (double target) { target_ = target; }
    void jump() { drum_ = horn_ = target_; }
    void setSpeeds (double slow, double fast, double up, double down) { slow_ = slow, fast_ = fast, up_ = up, down_ = down; }
    void setHorn (double gain) { hornGain_ = gain; }
    void setWidth (double w) { mix_ = 0.5 * (1.0 - 0.7 * w); }
    double hornTurns() const { return turns (horn_, 48.0, 400.0); }

    void process (const float* in, float* left, float* right, int n)
    {
        constexpr double m2 = 0.3, m3 = 0.09, am = 0.6;
        const double shift = 2.289 * scale_, gap = shift, md = 60.0 * scale_;
        const double dl = turns (drum_, 40.0, 342.0) / 60.0 / rate_, dh = hornTurns() / 60.0 / rate_;
        for (int i = 0; i < n; ++i)
        {
            const double m = in[i], xl = sine (drumPhase_), yl = sine (drumPhase_ + 0.25), xh = sine (hornPhase_), yh = sine (hornPhase_ + 0.25);
            const double a = get (shift + md * xh) - m2 * get (shift + md + gap - md * yh) + m3 * get (shift + md + 2 * gap - md * xh);
            const double b = get (shift + md - md * yh) - m2 * get (shift + gap + md * xh) + m3 * get (shift + 2 * gap + md * yh);
            const double l = hornGain_ * high_[0].run (blend (m, damper_[0].run (a), blend (0.5, xh, am))) + low_[0].run (blend (m, get (shift + md * xl / 4), blend (0.5, yl, am)));
            const double r = hornGain_ * high_[1].run (blend (m, damper_[1].run (b), blend (0.5, yh, am))) + low_[1].run (blend (m, get (shift + md * yl / 4), blend (0.5, xl, am)));
            left[i] = float (l + mix_ * (r - l));
            right[i] = float (r + mix_ * (l - r));
            delay_[++at_ & (delay_.size() - 1)] = float (m);
            drumPhase_ += dl, drumPhase_ -= std::floor (drumPhase_);
            hornPhase_ += dh, hornPhase_ -= std::floor (hornPhase_);
        }
        drum_ = towards (drum_, 0.2, 0.14, n);
        horn_ = towards (horn_, 1.0, 0.5, n);
    }

private:
    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x = 0, y = 0;
        double run (double in)
        {
            const double o = b0 * in + x;
            x = b1 * in - a1 * o + y;
            y = b2 * in - a2 * o;
            return o;
        }
        void set (double hz, double q, double rate, bool band)
        {
            const double w = 6.283185307179586 * hz / rate, c = std::cos (w), al = std::sin (w) / (2 * q), n = 1 + al;
            b0 = (band ? al : (1 - c) / 2) / n;
            b1 = (band ? 0 : 1 - c) / n;
            b2 = (band ? -al : (1 - c) / 2) / n;
            a1 = -2 * c / n;
            a2 = (1 - al) / n;
        }
        void lowpass (double hz, double q, double rate) { set (hz, q, rate, false); }
        void bandpass (double hz, double q, double rate) { set (hz, q, rate, true); }
    };
    static double blend (double x, double y, double t) { return x + t * (y - x); }
    static double sine (double p) // Calf's cubic: 0 to 1
    {
        double v = 2 * (p - std::floor (p));
        if (v >= 1)
            v -= 2;
        return 0.5 + 0.5 * (v - v * v * v) / 0.3849;
    }
    double get (double back) const
    {
        const int i = int (back);
        const double f = back - i;
        const size_t mask = delay_.size() - 1;
        const float a = delay_[(at_ - size_t (i)) & mask], b = delay_[(at_ - size_t (i) - 1) & mask];
        return a + f * (b - a);
    }
    double turns (double at, double slow, double fast) const { return at >= 0 ? slow * slow_ + (fast * fast_ - slow * slow_) * at : slow * slow_ * (1 + at); }
    double towards (double at, double down, double up, int n) const
    {
        const double step = n / rate_;
        return at < target_ ? std::min (target_, at + up * step / up_) : std::max (target_, at - down * step / down_);
    }

    double rate_ = 48000, scale_ = 1, drum_ = 0, horn_ = 0, slow_ = 1, fast_ = 1, up_ = 1, down_ = 1, hornGain_ = 1, mix_ = 0.15, drumPhase_ = 0, hornPhase_ = 0;
    double target_ = 0;
    size_t at_ = 0;
    std::vector<float> delay_;
    Biquad low_[2], high_[2], damper_[2];
};
