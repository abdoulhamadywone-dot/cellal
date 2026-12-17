// CELLAL — colour and magic.
//   Couleur : the harmonic signature of the chosen character (transformer, tube, console), the same
//             amount whatever the level of the track. Harmonics are made from the body of the sound
//             only and filtered again afterwards, so nothing folds back (no aliasing).
//   Magie   : one knob that embellishes the way the video describes "l'esthétique": round lows
//             without boom (the Pultec trick: boost the lows and dig just above), less mud, a soft
//             presence, silky air made of real harmonics, and — in the engine — resonance smoothing.
#pragma once
#include "EqDesign.h"

namespace cellal::dsp {

// linear ramp towards a target, per sample
struct Ramp {
    float current = 0, target = 0, step = 0; int left = 0, len = 1;
    void setLength(int n) { len = std::max(1, n); }
    void reset(float v) { current = target = v; left = 0; }
    void setTarget(float t) {
        if (std::fabs(t - target) < 1e-7f) return;
        target = t; left = len; step = (target - current) / (float) len;
    }
    inline float next() {
        if (left > 0) { current += step; if (--left == 0) current = target; }
        return current;
    }
    bool moving() const { return left > 0; }
};

struct ColourStage {
    float amount = 0.0f;   // 0..1
    int character = Modern;

    void prepare(float sampleRate) {
        sr = sampleRate;
        aEnvRel = onePole(250.0f, sr);
        dcA = std::exp(-2.0f * (float) kPi * 15.0f / sr);
        mix.setLength((int) (0.03f * sr));
        mix.reset(0.0f);
        lastChar = -1;
        reset();
    }
    void reset() {
        env = 0;
        for (int c = 0; c < 2; ++c) { body[c].reset(); post[c].reset(); soft[c].reset(); dcX[c] = dcY[c] = 0; }
        mix.reset(std::clamp(amount, 0.0f, 1.0f));
        idle = true;
    }

    inline void process(float& l, float& r) {
        mix.setTarget(std::clamp(amount, 0.0f, 1.0f));
        const float a = mix.next();
        if (a <= 0.0005f && ! mix.moving()) { idle = true; return; }
        if (idle || character != lastChar) configure(idle);
        idle = false;
        const float xl[2] = { body[0].process(l, bodyC), body[1].process(r, bodyC) };
        const float pk = std::max(std::max(std::fabs(l), std::fabs(r)), std::max(std::fabs(xl[0]), std::fabs(xl[1])));
        env = pk > env ? pk : aEnvRel * env + (1 - aEnvRel) * pk;
        const float e = std::max(env, 1.0e-6f);
        // glide the harmonic recipe when the character changes
        h2 += 0.002f * (h2t - h2); h3 += 0.002f * (h3t - h3);
        const float k2 = h2 * a, k3 = h3 * a;
        float* ch[2] = { &l, &r };
        for (int c = 0; c < 2; ++c) {
            const float v = xl[c] / e;
            const float added = post[c].process(e * (k2 * v * v - k3 * v * v * v), postC);
            const float d = added - dcX[c] + dcA * dcY[c];
            dcX[c] = added; dcY[c] = d;
            float y = *ch[c] + d;
            if (softTop) y = soft[c].process(y, softC[(size_t) std::clamp((int) (a * 8.0f), 0, 8)]);
            *ch[c] = y;
        }
    }

private:
    void configure(bool snap) {
        lastChar = character;
        float bodyHz = 5000.0f;
        switch (character) {
            case WarmN:      h2t = 0.13f; h3t = 0.06f; bodyHz = 3000.0f; break;   // transformer: thick lows and mids
            case PunchA:     h2t = 0.07f; h3t = 0.11f; bodyHz = 5000.0f; break;   // punchy, a little edge
            case PrecisionE: h2t = 0.03f; h3t = 0.07f; bodyHz = 6500.0f; break;   // clean console, slight bite
            case SoftP:      h2t = 0.17f; h3t = 0.04f; bodyHz = 4000.0f; break;   // tube: sweet 2nd harmonic
            default:         h2t = 0.02f; h3t = 0.08f; bodyHz = 6000.0f; break;   // modern: discreet console
        }
        if (snap) { h2 = h2t; h3 = h3t; }
        bodyC = makeSvf(SvfKind::LowPass, std::min(bodyHz, 0.4f * sr), 0.7071, 0, sr);
        postC = makeSvf(SvfKind::LowPass, std::min(9000.0f, 0.42f * sr), 0.7071, 0, sr);
        softTop = character == SoftP || character == WarmN;
        const float softMax = character == SoftP ? -2.0f : -1.0f;
        for (int i = 0; i <= 8; ++i)
            softC[(size_t) i] = makeSvf(SvfKind::HighShelf, std::min(9500.0f, 0.42f * sr), 0.6, softMax * (float) i / 8.0f, sr);
    }

    float sr = 48000.0f, aEnvRel = 0, env = 0, dcA = 0.999f, h2 = 0, h3 = 0, h2t = 0, h3t = 0;
    float dcX[2] {}, dcY[2] {};
    SvfState body[2], post[2], soft[2];
    SvfCoeffs bodyC, postC;
    std::array<SvfCoeffs, 9> softC {};
    Ramp mix;
    int lastChar = -1;
    bool idle = true, softTop = false;
};

struct MagicStage {
    float amount = 0.0f;   // 0..1

    void prepare(float sampleRate) {
        sr = sampleRate;
        mix.setLength((int) (0.05f * sr));
        mix.reset(0.0f);
        aEnvRel = onePole(120.0f, sr);
        dcA = std::exp(-2.0f * (float) kPi * 20.0f / sr);
        bandHp = makeSvf(SvfKind::HighPass, std::min(5000.0f, 0.4f * sr), 0.7071, 0, sr);
        bandLp = makeSvf(SvfKind::LowPass, std::min(10000.0f, 0.42f * sr), 0.7071, 0, sr);
        addHp = makeSvf(SvfKind::HighPass, std::min(5500.0f, 0.4f * sr), 0.7071, 0, sr);
        lastA = -1.0f;
        reset();
    }
    void reset() {
        for (int c = 0; c < 2; ++c) {
            for (auto& s : eq[c]) s.reset();
            hp[c].reset(); lp[c].reset(); ah[c].reset(); dcX[c] = dcY[c] = 0;
        }
        env = 0; counter = 0; idle = true;
        mix.reset(std::clamp(amount, 0.0f, 1.0f));
        lastA = -1.0f;
    }

    inline void process(float& l, float& r) {
        mix.setTarget(std::clamp(amount, 0.0f, 1.0f));
        const float a = mix.next();
        if (a <= 0.0005f && ! mix.moving()) { if (! idle) reset(); idle = true; return; }
        idle = false;
        if ((counter++ & 31) == 0 && std::fabs(a - lastA) > 0.002f) updateCurves(a);
        float* ch[2] = { &l, &r };
        float hb[2];
        for (int c = 0; c < 2; ++c) hb[c] = lp[c].process(hp[c].process(*ch[c], bandHp), bandLp);
        const float pk = std::max(std::fabs(hb[0]), std::fabs(hb[1]));
        env = pk > env ? pk : aEnvRel * env + (1 - aEnvRel) * pk;
        const float e = std::max(env, 1.0e-6f);
        for (int c = 0; c < 2; ++c) {
            float x = *ch[c];
            for (int s = 0; s < 4; ++s) x = eq[c][(size_t) s].process(x, eqC[(size_t) s]);
            // silky air: the 2nd harmonic of 5..10 kHz lands at 10..20 kHz
            const float v = hb[c] / e;
            const float raw = ah[c].process(e * v * v, addHp);
            const float d = raw - dcX[c] + dcA * dcY[c];
            dcX[c] = raw; dcY[c] = d;
            *ch[c] = x + 0.32f * a * d;
        }
    }

private:
    void updateCurves(float a) {
        lastA = a;
        eqC[0] = makeSvf(SvfKind::LowShelf, 80.0f, 1.1, 2.5f * a, sr);                  // round lows...
        eqC[1] = makeSvf(SvfKind::Bell, 320.0f, 0.9, -2.2f * a, sr);                     // ...without mud
        eqC[2] = makeSvf(SvfKind::Bell, 3200.0f, 0.7, 1.3f * a, sr);                     // soft presence
        eqC[3] = makeSvf(SvfKind::HighShelf, std::min(12000.0f, 0.42f * sr), 0.6, 2.0f * a, sr); // air
    }
    float sr = 48000.0f, aEnvRel = 0, env = 0, dcA = 0.999f, lastA = -1.0f;
    float dcX[2] {}, dcY[2] {};
    std::array<SvfState, 4> eq[2];
    std::array<SvfCoeffs, 4> eqC {};
    SvfState hp[2], lp[2], ah[2];
    SvfCoeffs bandHp, bandLp, addHp;
    Ramp mix;
    unsigned counter = 0;
    bool idle = true;
};

} // namespace cellal::dsp
