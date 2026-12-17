/* LazyWheel: the power amplifier of a Leslie 122, Dec 2026.
 *
 * Circuit (Leslie 122 as documented by uneeda-audio.com/leslie and the
 * Benton service notes): balanced input, a 12AU7 as push-pull driver, a
 * pair of 6550 in class AB with a shared cathode resistor, B+ about 430 V
 * from a solid-state rectifier with choke, screens held at 310 V by an OC3,
 * about 60 W into the speakers, no global feedback.
 *
 * What is modelled, each from its circuit law:
 *  - each tube by the 3/2 power law with its datasheet mu and perveance,
 *    the triodes solved against their plate load (tables built once);
 *  - grid current into the 6550 grids charging the coupling capacitors
 *    (bias shift after loud chords: "blocking", recovery 22 ms);
 *  - the shared cathode resistor with its bypass capacitor: the cathode
 *    rises with the class AB current, so the stage pulls back over about
 *    40 ms (the 122's "breathing");
 *  - the pentode knee: plate current fails as the plate swings low;
 *  - B+ sag through the supply resistance (small: solid-state rectifier);
 *  - the output transformer's primary inductance (bass corner 25 Hz).
 * Estimates (not in the sources) are marked "est.".
 *
 * Runs at 4x the host rate; header only, no allocation after setup. */
#pragma once

#include <array>
#include <cmath>

namespace lazywheel {

class LeslieAmp
{
public:
    void setup (double hostRate)
    {
        fs = hostRate * kOver;
        dt = 1.0 / fs;
        buildDriverTable();
        // anti-imaging / anti-aliasing: 12th-order Butterworth at 0.35 x host rate (16.8 kHz at
        // 48 kHz), so what folds below 16 kHz (from 32 kHz up) is down more than 60 dB
        const double fc = 0.35 * hostRate / fs;
        for (int k = 0; k < kSections; ++k)
        {
            const double q = 1.0 / (2.0 * std::cos (M_PI * (2.0 * k + 1.0) / (4.0 * kSections)));
            lowpass (up[(size_t) k], fc, q); lowpass (dn[(size_t) k], fc, q);
        }
        otA = std::exp (-2.0 * M_PI * 25.0 * dt);
        glide = 1.0 - std::exp (-1.0 / (0.02 * hostRate));
        reset();
    }

    /** 0 ... 1: the organ's level at the driver grid, from 0.35 V to 16 V peak for a full-scale
     *  organ signal (the swell pedal sits before this). 0 stays clean, at 0.5 (2.4 V) full chords
     *  start to break up, at 1 they break up clearly. Until 13 Dec 2026 the range was 0.14 ... 8.4 V,
     *  so the lower half of the knob did nothing audible. The output follows a measured loudness
     *  table (kMakeupDb), as if the amp's level were trimmed to match: Drive changes the breakup,
     *  not the volume. */
    void setDrive (float d)
    {
        if (! std::isfinite (d)) d = 0.5f;
        d = d < 0 ? 0 : (d > 1 ? 1 : d);
        inTarget = 0.35 * std::pow (16.0 / 0.35, (double) d);
        const float x = d * 10.0f;
        const int i = x >= 10.0f ? 9 : (int) x;
        const float f = x - (float) i;
        makeTarget = calibrating ? 1.0 : std::pow (10.0, -((1 - f) * kMakeupDb[i] + f * kMakeupDb[i + 1]) / 20.0);
    }
    /** checks: output without the loudness table (to measure it) */
    static inline bool calibrating = false;
    // loudness of the amp against Drive 0 (K-weighted, mean of three chords through the rotor),
    // Drive 0, 0.1 ... 1 (Check/processor/calib.cpp amp, 13 Dec 2026)
    static constexpr float kMakeupDb[11] = { 0.00f, -0.01f, -0.03f, -0.08f, -0.19f, -0.46f, -1.15f, -2.32f, -3.93f, -6.00f, -8.73f };

    void reset()
    {
        inVolts = inTarget;
        make = makeTarget;
        for (auto& b : up) b.z[0] = b.z[1] = 0;
        for (auto& b : dn) b.z[0] = b.z[1] = 0;
        vc[0] = vc[1] = 0;
        // operating point at rest, mismatch and knee included: vk = (I1 + I2) Rk with B+ after its
        // drop (bisection on vk, B+ by fixed point); the transformer starts settled on it
        double lo = 0, hi = kVg2, id = 0, i1 = 0, i2 = 0;
        for (int it = 0; it < 50; ++it)
        {
            const double v = 0.5 * (lo + hi);
            double bp = kB0;
            for (int k = 0; k < 6; ++k) { id = solvePair (-v, -v, v, bp, 0.0, i1, i2); bp = kB0 - kRs * (i1 + i2); }
            ((i1 + i2) * kRk > v ? lo : hi) = v;
        }
        vk = 0.5 * (lo + hi);
        bplus = kB0;
        for (int k = 0; k < 6; ++k) { id = solvePair (-vk, -vk, vk, bplus, 0.0, i1, i2); bplus = kB0 - kRs * (i1 + i2); }
        idLast = id;
        lastOut = otX = id * kRaa4 * 2.0;
        otY = 0;
        // the small-signal gain at rest, so a quiet organ keeps its level
        const double e = 1e-3;
        const double yp = stage (e, false), yn = stage (-e, false);
        unity = yp != yn ? 2.0 * e / (yp - yn) : 1.0;
    }

    /** in place, any length */
    void process (float* x, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            inVolts += glide * (inTarget - inVolts); // 20 ms: no zipper when Drive moves
            make += glide * (makeTarget - make);
            double y = 0;
            for (int k = 0; k < kOver; ++k)
            {
                double s = k == 0 && std::isfinite (x[i]) ? (double) x[i] * kOver : 0.0;
                for (auto& b : up) s = b.run (s);
                s = stage (s * inVolts, true) * unity / inVolts;
                for (auto& b : dn) s = b.run (s);
                if (k == 0) y = s;
            }
            x[i] = (float) (y * make);
        }
    }

    // read by the checks
    double cathodeVolts() const { return vk; }
    double supplyVolts() const { return bplus; }
    double gridShift() const { return 0.5 * (vc[0] + vc[1]); }
    double driveVolts() const { return inVolts; } // in effect now (it glides to the set Drive)
    double cathodeCurrent() const { return vk / kRk; }
    double gridCurrent() const { return lastIg; }    // into both 6550 grids, last sample
    double primaryVolts() const { return lastOut; } // across the whole primary, before the transformer's bass corner

private:
    static constexpr int kOver = 4, kSections = 6;

    // 12AU7 driver (datasheet: mu 17, 10.5 mA at 250 V / -8.5 V), 47k plate load (est.),
    // B+ 260 V after the dropping resistor; biased so its plate sits near 130 V
    static constexpr double kMuD = 17.0, kKD = 0.68e-3, kBD = 260.0, kRLD = 47e3, kBiasD = -5.1;
    // 6550 pair: perveance for 65 mA per tube at rest, screen mu 8 (est.); screens 310 V against ground
    static constexpr double kMuG2 = 8.0, kKP = 3.0e-3, kVg2 = 310.0;
    static constexpr double kRk = 213.0, kCk = 100e-6;           // shared cathode resistor (65 mA idle) and bypass (est.)
    static constexpr double kRg = 220e3, kCc = 0.1e-6;           // grid leak and coupling cap (est.)
    static constexpr double kRgk = 1.5e3, kRsD = 6.6e3;          // grid conduction, driver source impedance
    static constexpr double kB0 = 445.0, kRs = 110.0, kCs = 40e-6; // supply: no-load, series R, reservoir (est.)
    static constexpr double kRaa4 = 1000.0;                      // a quarter of the 4k plate-to-plate load
    static constexpr double kKnee = 40.0;                        // pentode knee voltage (est.)

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z[2] = { 0, 0 };
        double run (double x)
        {
            const double y = b0 * x + z[0];
            z[0] = b1 * x - a1 * y + z[1];
            z[1] = b2 * x - a2 * y;
            return y;
        }
    };

    static void lowpass (Biquad& b, double fc, double q)
    {
        const double w = 2.0 * M_PI * fc, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        b.b0 = b.b2 = (1.0 - c) / 2.0 / a0;
        b.b1 = (1.0 - c) / a0;
        b.a1 = -2.0 * c / a0;
        b.a2 = (1.0 - al) / a0;
    }

    static double law (double k, double a) { return a > 0 ? k * a * std::sqrt (a) : 0.0; }

    /** plate voltage of the driver for a grid voltage: solves
     *  Ip = K (Vg + Vp/mu)^1.5 with Vp = B - Ip RL (bisection, at setup) */
    static double driverPlate (double vg)
    {
        double lo = 0, hi = kBD / kRLD;
        for (int it = 0; it < 60; ++it)
        {
            const double ip = 0.5 * (lo + hi);
            (law (kKD, vg + (kBD - ip * kRLD) / kMuD) > ip ? lo : hi) = ip;
        }
        return kBD - 0.5 * (lo + hi) * kRLD;
    }

    void buildDriverTable()
    {
        for (size_t i = 0; i < drv.size(); ++i)
            drv[i] = driverPlate (kBiasD + kDrvLo + (kDrvHi - kDrvLo) * (double) i / (double) (drv.size() - 1));
        drvRest = driverPlate (kBiasD);
    }

    /** swing of one driver plate for a grid swing (grid current above 0 V caps the input) */
    double driver (double v) const
    {
        double g = v;
        if (kBiasD + g > 0) g = -kBiasD + (kBiasD + g) * 0.05; // the 12AU7 grid conducts
        double p = (g - kDrvLo) / (kDrvHi - kDrvLo) * (double) (drv.size() - 1);
        if (p <= 0) return drv.front() - drvRest;
        if (p >= (double) (drv.size() - 1)) return drv.back() - drvRest;
        const size_t j = (size_t) p;
        const double f = p - (double) j;
        return drv[j] + f * (drv[j + 1] - drv[j]) - drvRest;
    }

    /** one sample at 4x: driver, coupling, output pair, transformer; returns the
     *  primary voltage. With advance false the state only feeds the measurement. */
    double stage (double v, bool advance)
    {
        // push-pull driver: the plates swing in opposite directions (a triode inverts)
        const double d0 = -driver (v), d1 = -driver (-v);
        double g[2];
        const double dd[2] = { d0, d1 };
        double ig = 0;
        for (int s = 0; s < 2; ++s)
        {
            // node at the 6550 grid: fed from the driver (source impedance kRsD) through the
            // coupling capacitor, to ground through the grid leak, and above the cathode into it
            // through kRgk (continuous at the threshold)
            const double open = dd[s] - vc[s];
            double vg = open * kRg / (kRsD + kRg);
            if (vg > vk)
            {
                vg = (open / kRsD + vk / kRgk) / (1.0 / kRsD + 1.0 / kRg + 1.0 / kRgk);
                ig += (vg - vk) / kRgk;
            }
            g[s] = vg - vk;
            // the coupling capacitor carries the whole current from the driver
            if (advance) vc[s] += (open - vg) / kRsD * dt / kCc;
        }
        double i1 = 0, i2 = 0;
        const double id = solvePair (g[0], g[1], vk, bplus, idLast, i1, i2);
        const double out = id * kRaa4 * 2.0;
        if (! advance) return out;
        lastOut = out;
        lastIg = ig;
        idLast = id;
        // cathode: the bypass capacitor takes the current the resistor does not
        vk += ((i1 + i2 + ig) - vk / kRk) * dt / kCk;
        // supply: reservoir capacitor between the series resistance and the pair
        bplus += ((kB0 - bplus) / kRs - (i1 + i2)) * dt / kCs;
        // output transformer: primary inductance as a first-order high-pass
        const double y = otA * (otY + out - otX);
        otX = out; otY = y;
        return y;
    }

    /** the output pair for grid voltages g0, g1 (against the cathode at vkk): Id = I1 - I2 with the
     *  plates at B+ -/+ Id Raa/4. The screens sit at kVg2 against ground (OC3), so a rising cathode
     *  also lowers the screen drive; the knee acts on the plate-to-cathode voltage. f(Id) = I1 - I2 - Id
     *  falls strictly with Id and is bracketed by the plates reaching the cathode: Newton inside the
     *  bracket, bisection where a step would leave it (the knee has no slope there). */
    static double solvePair (double g0, double g1, double vkk, double bp, double idStart, double& i1, double& i2)
    {
        const double screen = (kVg2 - vkk) / kMuG2;
        const double a1 = law (kKP * mismatch[0], g0 + screen), a2 = law (kKP * mismatch[1], g1 + screen);
        const double head = bp - vkk;
        if (head <= 0) { i1 = i2 = 0; return 0; }
        double lo = -head / kRaa4, hi = head / kRaa4;
        double id = std::min (hi, std::max (lo, idStart));
        for (int it = 0; it < 40; ++it)
        {
            const double vp1 = head - id * kRaa4, vp2 = head + id * kRaa4;
            const double f = a1 * knee (vp1) - a2 * knee (vp2) - id;
            if (std::fabs (f) < 1e-9) break;
            if (f > 0) lo = id; else hi = id;
            const double df = -a1 * dknee (vp1) * kRaa4 - a2 * dknee (vp2) * kRaa4 - 1.0;
            double next = id - f / df;
            if (! (next > lo && next < hi)) next = 0.5 * (lo + hi);
            id = next;
            if (hi - lo < 1e-9) break;
        }
        i1 = a1 * knee (head - id * kRaa4);
        i2 = a2 * knee (head + id * kRaa4);
        return id;
    }

    // the two 6550 are not matched exactly (est. 4 %): the second harmonic a real pair leaves
    static constexpr double mismatch[2] = { 1.02, 0.98 };

    // the pentode knee (est.): half the current at kKnee, 99 % at ten times it; rational, no exp
    static double knee (double vp) { return vp > 0 ? vp * vp / (vp * vp + kKnee * kKnee) : 0.0; }
    static double dknee (double vp)
    {
        if (vp <= 0) return 0.0;
        const double d = vp * vp + kKnee * kKnee;
        return 2.0 * vp * kKnee * kKnee / (d * d);
    }

    static constexpr double kDrvLo = -12.0, kDrvHi = 5.1 + 0.05 * 20.0;
    std::array<double, 1024> drv {};
    double drvRest = 130.0;

    double fs = 192000.0, dt = 1.0 / 192000.0;
    double inVolts = 3.0, inTarget = 3.0, glide = 0.001, unity = 1.0, make = 1.0, makeTarget = 1.0;
    std::array<Biquad, kSections> up, dn;
    double vc[2] = { 0, 0 }, vk = 30.0, bplus = kB0, idLast = 0;
    double otA = 0.999, otX = 0, otY = 0, lastOut = 0, lastIg = 0;
};

} // namespace lazywheel
