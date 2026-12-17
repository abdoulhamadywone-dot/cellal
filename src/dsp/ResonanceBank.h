// CELLAL — the intelligent dynamic part of the EQ (no added latency):
//   Lissage     : resonances that rise above the natural slope of the sound are cut, only while
//                 they ring (like Soothe / the spectral mode of Pro-Q 4, in the time domain).
//   Démasquage  : with a side-chain (the voice) routed to CELLAL on a beat or an instrument, the
//                 bands where the voice and the instrument hide each other are pulled back in the
//                 instrument, only while the voice is there (like Unmask in Neutron).
// 20 detectors a third of an octave apart (160 Hz .. 12.7 kHz) watch the sound; 16 dynamic bell
// cuts (250 Hz .. 8 kHz) follow them. Every gain glides, so nothing clicks.
#pragma once
#include "Svf.h"
#include <array>

namespace cellal::dsp {

struct ResonanceBank {
    static constexpr int kDet = 20;
    static constexpr int kFirstCut = 2;
    static constexpr int kBands = 16;
    float smooth = 0.0f;   // 0..1 Lissage depth
    float unmask = 0.0f;   // 0..1 Démasquage depth
    bool sidechainPresent = false;

    static float detHz(int j) { return 160.0f * std::pow(2.0f, (float) j / 3.0f); }
    static float bandHz(int k) { return detHz(k + kFirstCut); }

    void prepare(float sampleRate) {
        sr = sampleRate;
        aAtk = onePole(3.0f, sr);
        aRel = onePole(80.0f, sr);
        gAtk = std::exp(-1.0f / (0.001f * 6.0f * sr / (float) kUpdate));
        gRel = std::exp(-1.0f / (0.001f * 70.0f * sr / (float) kUpdate));
        uRel = std::exp(-1.0f / (0.001f * 160.0f * sr / (float) kUpdate));
        for (int j = 0; j < kDet; ++j) {
            valid[(size_t) j] = detHz(j) < 0.45f * sr;
            detC[(size_t) j] = makeSvf(SvfKind::BandPass, std::min(detHz(j), 0.45f * sr), 1.85, 0, sr);
        }
        reset();
    }
    void reset() {
        for (auto& a : detM) for (auto& s : a) s.reset();
        for (auto& a : detS) for (auto& s : a) s.reset();
        for (auto& c : cut) for (auto& s : c) s.reset();
        envM.fill(1e-10f); envS.fill(1e-10f);
        gainDb.fill(0.0f);
        inChain.fill(false);
        counter = 0; warm = 0; active = false; idle = true;
        for (int k = 0; k < kBands; ++k) cutC[(size_t) k] = makeSvf(SvfKind::Bell, bandHz(k), 3.0, 0, sr);
    }

    float bandCutDb(int k) const { return gainDb[(size_t) std::clamp(k, 0, kBands - 1)]; }

    // l, r: the sound being equalised;  sc: the side-chain (voice), mono, or 0 when there is none
    inline void process(float& l, float& r, float sc) {
        const bool want = smooth > 0.001f || (unmask > 0.001f && sidechainPresent);
        if (! want && ! active) { idle = true; return; }
        if (idle) {
            idle = false;
            for (auto& a : detM) for (auto& s : a) s.reset();
            for (auto& a : detS) for (auto& s : a) s.reset();
            envM.fill(1e-10f); envS.fill(1e-10f);
            counter = 0; warm = 0;
        }
        const float m = 0.5f * (l + r);
        const bool useSc = unmask > 0.001f && sidechainPresent;
        for (int j = 0; j < kDet; ++j) {
            if (! valid[(size_t) j]) continue;
            const auto& c = detC[(size_t) j];
            const float y = detM[(size_t) j][1].process(detM[(size_t) j][0].process(m, c), c);
            float& e = envM[(size_t) j];
            const float p = y * y;
            e = p > e ? aAtk * e + (1 - aAtk) * p : aRel * e + (1 - aRel) * p;
            if (useSc) {
                const float z = detS[(size_t) j][1].process(detS[(size_t) j][0].process(sc, c), c);
                float& es = envS[(size_t) j];
                const float ps = z * z;
                es = ps > es ? aAtk * es + (1 - aAtk) * ps : aRel * es + (1 - aRel) * ps;
            }
        }
        if (++counter >= kUpdate) { counter = 0; update(useSc); }
        if (! active) return;
        for (int k = 0; k < kBands; ++k) {
            if (gainDb[(size_t) k] > -0.01f) { inChain[(size_t) k] = false; continue; }
            if (! inChain[(size_t) k]) { inChain[(size_t) k] = true; cut[0][(size_t) k].reset(); cut[1][(size_t) k].reset(); }
            l = cut[0][(size_t) k].process(l, cutC[(size_t) k]);
            r = cut[1][(size_t) k].process(r, cutC[(size_t) k]);
        }
    }

private:
    static constexpr int kUpdate = 16;

    void update(bool useSc) {
        if (warm < 8) { ++warm; return; }
        std::array<float, kDet> db {}, sdb {};
        float scMax = -200.0f;
        for (int j = 0; j < kDet; ++j) {
            db[(size_t) j] = 10.0f * std::log10(envM[(size_t) j] + 1e-12f);
            sdb[(size_t) j] = 10.0f * std::log10(envS[(size_t) j] + 1e-12f);
            if (valid[(size_t) j] && useSc) scMax = std::max(scMax, sdb[(size_t) j]);
        }
        const float sAmt = std::clamp(smooth, 0.0f, 1.0f);
        const float uAmt = std::clamp(unmask, 0.0f, 1.0f);
        const float maxCut = 12.0f * sAmt, thr = 6.0f - 4.0f * sAmt, ratio = 0.6f + 0.4f * sAmt;
        bool any = false;
        for (int k = 0; k < kBands; ++k) {
            const int j0 = k + kFirstCut;
            float target = 0.0f;
            if (sAmt > 0.001f && valid[(size_t) j0] && db[(size_t) j0] > -75.0f) {
                // straight line through the neighbours 2 and 3 thirds of an octave away on each side
                float sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
                for (int o : { -3, -2, 2, 3 }) {
                    const int j = j0 + o;
                    if (j < 0 || j >= kDet || ! valid[(size_t) j]) continue;
                    sx += (float) o; sy += db[(size_t) j]; sxx += (float) (o * o); sxy += (float) o * db[(size_t) j]; ++n;
                }
                if (n >= 2) {
                    const float den = (float) n * sxx - sx * sx;
                    const float ref = den > 1e-6f ? (sy * sxx - sx * sxy) / den : sy / (float) n;
                    const float over = db[(size_t) j0] - ref - thr;
                    if (over > 0.0f) target = -std::min(maxCut, ratio * over);
                }
            }
            float utarget = 0.0f;
            const float hz = bandHz(k);
            if (useSc && uAmt > 0.001f && hz >= 200.0f && hz <= 6000.0f && scMax > -70.0f) {
                const float voice = std::clamp((sdb[(size_t) j0] - (scMax - 10.0f)) / 5.0f, 0.0f, 1.0f);
                const float overlap = std::clamp((db[(size_t) j0] - (sdb[(size_t) j0] - 14.0f)) / 12.0f, 0.0f, 1.0f);
                utarget = -7.0f * uAmt * voice * overlap;
            }
            const float tgt = std::min(target, utarget);
            float& g = gainDb[(size_t) k];
            const float rel = utarget < target ? uRel : gRel;
            g = tgt < g ? gAtk * g + (1 - gAtk) * tgt : rel * g + (1 - rel) * tgt;
            if (g > -0.01f && tgt > -1e-6f) g = 0.0f;
            if (g < -0.01f) {
                any = true;
                cutC[(size_t) k] = makeSvf(SvfKind::Bell, std::min(hz, 0.45f * sr), utarget < target ? 2.2 : 3.2, g, sr);
            }
        }
        active = any;
    }

    float sr = 48000.0f, aAtk = 0, aRel = 0, gAtk = 0, gRel = 0, uRel = 0;
    std::array<std::array<SvfState, 2>, kDet> detM {}, detS {};
    std::array<SvfCoeffs, kDet> detC {};
    std::array<std::array<SvfState, kBands>, 2> cut {};
    std::array<SvfCoeffs, kBands> cutC {};
    std::array<float, kDet> envM {}, envS {};
    std::array<bool, kDet> valid {};
    std::array<float, kBands> gainDb {};
    std::array<bool, kBands> inChain {};
    int counter = 0, warm = 0;
    bool active = false, idle = true;
};

} // namespace cellal::dsp
