// CELLAL — what one band of the equaliser is, and how it becomes filters.
// The "character" of the EQ (Moderne, Chaleur N, Punch A, Précision E, Douceur P) changes the way the
// curves behave, like the console and vintage equalisers explained in the video:
//   Moderne      exact curves, the Q you set is the Q you get (clean digital EQ)
//   Chaleur  N   wide, generous boosts and slightly resonant shelves (inductor EQ, Neve 1073 style)
//   Punch    A   proportional Q: the more you boost or cut, the narrower the band (API 550 style)
//   Précision E  exact, fairly tight, constant Q (SSL E-channel style)
//   Douceur  P   very wide passive curves; a low shelf boost dips just above itself (Pultec style)
#pragma once
#include "Svf.h"
#include <array>

namespace cellal::dsp {

constexpr int kNumBands = 8;

enum BandType {
    Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPassT, Tilt, FlatTilt, AllPassT, kNumTypes
};
enum Placement { Stereo = 0, Mid, Side, kNumPlacements };
enum Character { Modern = 0, WarmN, PunchA, PrecisionE, SoftP, kNumCharacters };

constexpr int kSlopes[] = { 6, 12, 18, 24, 36, 48 };
constexpr int kNumSlopes = 6;

struct BandSettings {
    bool on = false;
    int type = Bell;
    float freq = 1000.0f;   // Hz
    float gain = 0.0f;      // dB
    float q = 0.71f;
    int slope = 1;          // index in kSlopes (cuts only)
    float dyn = 0.0f;       // 0..1 how much of the gain only happens when the band rises
    int place = Stereo;
};

inline bool typeUsesGain(int t) { return t == Bell || t == LowShelf || t == HighShelf || t == Tilt || t == FlatTilt; }
inline bool typeIsCut(int t) { return t == LowCut || t == HighCut; }
inline bool typeUsesDyn(int t) { return typeUsesGain(t) && t != FlatTilt; }

struct BandDesign {
    static constexpr int kMaxStages = 6;
    std::array<SvfCoeffs, kMaxStages> st {};
    int n = 0;
};

inline float characterQ(int character, int type, float q, float gainDb) {
    const float ag = std::fabs(gainDb);
    switch (character) {
        case WarmN:
            if (type == Bell) return gainDb > 0 ? q * 0.72f : q * 0.95f;
            if (type == LowShelf || type == HighShelf) return std::max(q, 0.85f);
            return q;
        case PunchA:
            if (type == Bell) return q * std::clamp(0.5f + 0.09f * ag, 0.5f, 2.4f);
            if (type == LowShelf || type == HighShelf) return q * std::clamp(0.75f + 0.03f * ag, 0.75f, 1.3f);
            return q;
        case PrecisionE:
            return type == Bell ? q * 1.1f : q;
        case SoftP:
            if (type == Bell) return q * 0.58f;
            if (type == LowShelf) return gainDb > 0 ? std::max(q, 1.15f) : q * 0.8f;   // boost + dip above
            if (type == HighShelf) return q * 0.65f;
            return q;
        default:
            return q;
    }
}

// Butterworth sections for a cut filter of a given order (odd orders get a one-pole stage).
inline void designCut(BandDesign& d, bool highPass, float fc, float q, int slopeIdx, double sr) {
    const int order = kSlopes[std::clamp(slopeIdx, 0, kNumSlopes - 1)] / 6;
    const int pairs = order / 2;
    d.n = 0;
    const float res = std::clamp(q / 0.7071f, 0.3f, 8.0f);   // Q above 0.71 = a resonant cut
    for (int k = 1; k <= pairs; ++k) {
        double sq = 1.0 / (2.0 * std::cos((2.0 * k - 1.0) * kPi / (2.0 * order)));
        if (k == pairs) sq *= res;                            // the sharpest section carries the resonance
        d.st[(size_t) d.n++] = makeSvf(highPass ? SvfKind::HighPass : SvfKind::LowPass, fc, sq, 0, sr);
    }
    if (order % 2 == 1)
        d.st[(size_t) d.n++] = makeSvf(highPass ? SvfKind::OnePoleHP : SvfKind::OnePoleLP, fc, 0.7071, 0, sr);
}

// Builds the filters of a band for an effective gain (static gain, dynamics already applied).
inline void designBand(BandDesign& d, const BandSettings& b, float gainDb, int character, double sr) {
    const float f = std::clamp(b.freq, 10.0f, (float) (0.49 * sr));
    const float q = std::clamp(b.q, 0.05f, 40.0f);
    d.n = 0;
    switch (b.type) {
        case Bell:
            d.st[0] = makeSvf(SvfKind::Bell, f, characterQ(character, Bell, q, gainDb), gainDb, sr); d.n = 1; break;
        case LowShelf:
            d.st[0] = makeSvf(SvfKind::LowShelf, f, characterQ(character, LowShelf, q, gainDb), gainDb, sr); d.n = 1; break;
        case HighShelf:
            d.st[0] = makeSvf(SvfKind::HighShelf, f, characterQ(character, HighShelf, q, gainDb), gainDb, sr); d.n = 1; break;
        case LowCut:  designCut(d, true, f, q, b.slope, sr); break;
        case HighCut: designCut(d, false, f, q, b.slope, sr); break;
        case Notch:   d.st[0] = makeSvf(SvfKind::Notch, f, q, 0, sr); d.n = 1; break;
        case BandPassT: d.st[0] = makeSvf(SvfKind::BandPass, f, q, 0, sr); d.n = 1; break;
        case AllPassT:  d.st[0] = makeSvf(SvfKind::AllPass, f, q, 0, sr); d.n = 1; break;
        case Tilt: {     // a balance: lows go one way, highs the other, plateaus on both sides
            const float sq = std::clamp(q, 0.3f, 1.2f);
            d.st[0] = makeSvf(SvfKind::LowShelf, f, sq, -0.5f * gainDb, sr);
            d.st[1] = makeSvf(SvfKind::HighShelf, f, sq, 0.5f * gainDb, sr);
            d.n = 2;
            break;
        }
        case FlatTilt: { // a straight slope over the whole spectrum: gain = dB from 20 Hz to 20 kHz
            // first-order shelves two octaves apart (40 Hz .. 10 kHz) add up to a ripple-free line,
            // then the whole line is turned around the chosen frequency
            const float perOct = gainDb / 10.0f;
            d.n = 0;
            for (int i = 0; i < 5; ++i)
                d.st[(size_t) d.n++] = makeSvf(SvfKind::OnePoleHighShelf, 40.0 * std::pow(4.0, i), 0.71, 2.0f * perOct, sr);
            std::complex<double> h(1.0, 0.0);
            for (int i = 0; i < d.n; ++i) h *= svfResponse(d.st[(size_t) i], f, sr);
            const float norm = (float) (1.0 / std::max(std::abs(h), 1e-6));
            d.st[0].lpGain *= norm; d.st[0].hpGain *= norm;
            break;
        }
        default: break;
    }
}

inline std::complex<double> bandResponse(const BandDesign& d, double f, double sr) {
    std::complex<double> h(1.0, 0.0);
    for (int i = 0; i < d.n; ++i) h *= svfResponse(d.st[(size_t) i], f, sr);
    return h;
}

} // namespace cellal::dsp
