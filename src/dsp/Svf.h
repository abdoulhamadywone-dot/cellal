// CELLAL — state-variable filters (trapezoidal / TPT form, after Andrew Simper).
// They stay stable and click-free while their frequency, gain and Q move, which is what a
// dynamic EQ needs. Every filter here is the bilinear image of an analogue prototype, so the
// exact response of the digital filter is known and drawn on the screen.
#pragma once
#include <algorithm>
#include <cmath>
#include <complex>

namespace cellal::dsp {

constexpr double kPi = 3.14159265358979323846;

inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1.0e-9f)); }
inline float onePole(float ms, float sr) { return ms <= 0.0f ? 0.0f : std::exp(-1.0f / (0.001f * ms * sr)); }

enum class SvfKind { LowPass, HighPass, BandPass, Notch, AllPass, Bell, LowShelf, HighShelf, OnePoleLP, OnePoleHP, OnePoleHighShelf };

// Output = m0 * input + m1 * band + m2 * low  (second order)  — or the one-pole outputs.
struct SvfCoeffs {
    float g = 0, k = 1;                 // prototype: integrator gain and damping
    float a1 = 1, a2 = 0, a3 = 0;       // second-order update
    float m0 = 1, m1 = 0, m2 = 0;       // output mix
    float G = 0;                        // one-pole: g / (1 + g)
    float lpGain = 1, hpGain = 0;       // one-pole: output = lpGain * low + hpGain * high
    bool onePole = false;
};

inline SvfCoeffs makeSvf(SvfKind kind, double fc, double q, double gainDb, double sr) {
    SvfCoeffs c;
    fc = std::clamp(fc, 5.0, 0.4999 * sr);
    q = std::clamp(q, 0.025, 100.0);
    double g = std::tan(kPi * fc / sr);
    double k = 1.0 / q;
    const double A = std::pow(10.0, gainDb / 40.0);
    double m0 = 1, m1 = 0, m2 = 0;
    switch (kind) {
        case SvfKind::LowPass:   m0 = 0; m1 = 0; m2 = 1; break;
        case SvfKind::HighPass:  m0 = 1; m1 = -k; m2 = -1; break;
        case SvfKind::BandPass:  m0 = 0; m1 = k; m2 = 0; break;      // unity gain at the centre
        case SvfKind::Notch:     m0 = 1; m1 = -k; m2 = 0; break;
        case SvfKind::AllPass:   m0 = 1; m1 = -2 * k; m2 = 0; break;
        case SvfKind::Bell:      k = 1.0 / (q * A); m0 = 1; m1 = k * (A * A - 1); m2 = 0; break;
        case SvfKind::LowShelf:  g /= std::sqrt(A); m0 = 1; m1 = k * (A - 1); m2 = A * A - 1; break;
        case SvfKind::HighShelf: g *= std::sqrt(A); m0 = A * A; m1 = k * (1 - A) * A; m2 = 1 - A * A; break;
        case SvfKind::OnePoleLP:
        case SvfKind::OnePoleHP:
        case SvfKind::OnePoleHighShelf: {
            // first-order high shelf centred on fc: pole at fc*sqrt(A2), high frequencies x A2 (A2 = 10^(dB/20))
            const double A2 = std::pow(10.0, gainDb / 20.0);
            if (kind == SvfKind::OnePoleHighShelf) g = std::tan(kPi * std::clamp(fc * std::sqrt(A2), 5.0, 0.4999 * sr) / sr);
            c.onePole = true;
            c.lpGain = kind == SvfKind::OnePoleHP ? 0.0f : 1.0f;
            c.hpGain = kind == SvfKind::OnePoleLP ? 0.0f : kind == SvfKind::OnePoleHP ? 1.0f : (float) A2;
            c.g = (float) g;
            c.G = (float) (g / (1.0 + g));
            return c;
        }
    }
    const double a1 = 1.0 / (1.0 + g * (g + k));
    c.g = (float) g; c.k = (float) k;
    c.a1 = (float) a1; c.a2 = (float) (g * a1); c.a3 = (float) (g * g * a1);
    c.m0 = (float) m0; c.m1 = (float) m1; c.m2 = (float) m2;
    return c;
}

// Exact response of the digital filter at frequency f.
inline std::complex<double> svfResponse(const SvfCoeffs& c, double f, double sr) {
    const double w = std::tan(kPi * std::min(f, 0.49999 * sr) / sr);
    const std::complex<double> s(0.0, w / std::max<double>(c.g, 1e-12));
    if (c.onePole) {
        return ((double) c.lpGain + (double) c.hpGain * s) / (1.0 + s);
    }
    const std::complex<double> D = s * s + (double) c.k * s + 1.0;
    return ((double) c.m0 * D + (double) c.m1 * s + (double) c.m2) / D;
}

struct SvfState {
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    inline float process(float v0, const SvfCoeffs& c) {
        if (c.onePole) {
            const float v = (v0 - ic1) * c.G;
            const float lp = v + ic1;
            ic1 = lp + v;
            return c.lpGain * lp + c.hpGain * (v0 - lp);
        }
        const float v3 = v0 - ic2;
        const float v1 = c.a1 * ic1 + c.a2 * v3;
        const float v2 = ic2 + c.a2 * ic1 + c.a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }
    // keep denormals out of the states when the input goes silent
    void flush() {
        if (std::fabs(ic1) < 1e-20f) ic1 = 0;
        if (std::fabs(ic2) < 1e-20f) ic2 = 0;
    }
};

} // namespace cellal::dsp
