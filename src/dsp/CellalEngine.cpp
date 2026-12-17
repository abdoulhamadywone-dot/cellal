#include "CellalEngine.h"

namespace cellal::dsp {

void CellalEngine::prepare(double sampleRate, int /*maxBlock*/) {
    sr = sampleRate;
    srf = (float) sampleRate;
    const float upd = (float) kUpd;
    aGlide = std::exp(-upd / (0.03f * srf));
    aDynAtk = std::exp(-upd / (0.003f * srf));
    aDynRel = std::exp(-upd / (0.07f * srf));
    aFast = onePole(8.0f, srf);
    aRefRise = std::exp(-upd / (2.5f * srf));     // the usual share of the band rises slowly...
    aRefFall = std::exp(-upd / (0.4f * srf));     // ...and comes back down quickly
    aLevel = onePole(1500.0f, srf);
    aSmoothUp = std::exp(-upd / (0.35f * srf));
    mixStep = 1.0f / (0.02f * srf);
    bank.prepare(srf);
    magic.prepare(srf);
    colour.prepare(srf);
    reset();
}

void CellalEngine::reset() {
    for (auto& b : bands) {
        b.running = false;
        b.mix = b.mixTarget = 0;
        for (auto& ch : b.st) for (auto& s : ch) s.reset();
        for (auto& s : b.det) s.reset();
        b.envFast = 0; b.refDb = 0; b.refInit = false; b.dynDb = 0; b.act = 0;
        b.lf = -1; b.ldf = -1;
    }
    bank.reset();
    magic.reset();
    colour.reset();
    inP = outP = 0;
    envBroad[0] = envBroad[1] = 0;
    autoDb = 0; autoG = 1; autoStep = 0;
    outStep = 0;
    for (auto& s : listenSt) s.reset();
    listenMix = 0; listenBandNow = -1;
    for (auto& a : bandGainShown) a.store(0.0f);
    for (auto& a : bandAct) a.store(0.0f);
    for (auto& a : bankCut) a.store(0.0f);
    autoShown.store(0.0f);
}

void CellalEngine::updateBand(int bi, const BandSettings& want, int ch) {
    Band& B = bands[(size_t) bi];
    if (! B.running) {
        if (! want.on) { bandGainShown[(size_t) bi].store(0.0f, std::memory_order_relaxed); return; }
        B.cur = want;
        B.f = want.freq; B.g = want.gain; B.q = want.q;
        B.mix = 0; B.running = true;
        for (auto& c : B.st) for (auto& s : c) s.reset();
        for (auto& s : B.det) s.reset();
        B.envFast = 0; B.refInit = false; B.dynDb = want.gain; B.act = 0;
        B.lf = -1; B.ldf = -1;
    }
    const bool structural = want.type != B.cur.type || (typeIsCut(want.type) && want.slope != B.cur.slope)
                            || want.place != B.cur.place;
    if (structural) {
        B.mixTarget = 0;
        if (B.mix <= 0.0f) {                    // faded out: switch, then fade back in
            B.cur.type = want.type; B.cur.slope = want.slope; B.cur.place = want.place;
            for (auto& c : B.st) for (auto& s : c) s.reset();
            for (auto& s : B.det) s.reset();
            B.envFast = 0; B.refInit = false;
            B.f = want.freq; B.g = want.gain; B.q = want.q; B.dynDb = want.gain;
            B.lf = -1; B.ldf = -1;
            B.mixTarget = want.on ? 1.0f : 0.0f;
        }
    } else {
        B.mixTarget = want.on ? 1.0f : 0.0f;
    }
    if (B.mix <= 0.0f && B.mixTarget <= 0.0f && ! structural) {
        B.running = false;
        bandGainShown[(size_t) bi].store(0.0f, std::memory_order_relaxed);
        bandAct[(size_t) bi].store(0.0f, std::memory_order_relaxed);
        return;
    }
    // glide frequency, gain and Q
    const float k = 1.0f - aGlide;
    B.f *= std::pow(std::max(want.freq, 10.0f) / B.f, k);
    B.g += k * (want.gain - B.g);
    B.q *= std::pow(std::max(want.q, 0.05f) / B.q, k);
    B.cur.dyn = want.dyn;

    float gEff = B.g;
    const bool dynOn = typeUsesDyn(B.cur.type) && want.dyn > 0.001f;
    if (dynOn) {
        if (std::fabs(B.f - B.ldf) > 0.003f * B.f || std::fabs(B.q - B.ldq) > 0.01f * B.q) {
            B.ldf = B.f; B.ldq = B.q;
            const float dq = B.cur.type == Bell ? std::clamp(B.q, 0.7f, 8.0f) : 0.9f;
            B.detC = makeSvf(SvfKind::BandPass, B.f, dq, 0, sr);
        }
        // the band acts when its share of the sound rises above its usual share (an "s", a ringing note)
        float act = 0.0f;
        const float broad = envBroad[B.cur.place == Side ? 1 : 0];
        if (broad > 1e-9f && B.envFast > 1e-14f) {
            const float rDb = 10.0f * std::log10(B.envFast / broad);
            if (! B.refInit) { B.refDb = rDb; B.refInit = true; }
            const float a = rDb > B.refDb ? aRefRise : aRefFall;
            B.refDb = a * B.refDb + (1.0f - a) * rDb;
            act = std::clamp((rDb - B.refDb - 2.0f) / 8.0f, 0.0f, 1.0f);
        }
        B.act = act;
        const float target = B.g * ((1.0f - want.dyn) + want.dyn * act);
        const float a = std::fabs(target) > std::fabs(B.dynDb) ? aDynAtk : aDynRel;
        B.dynDb = a * B.dynDb + (1.0f - a) * target;
        gEff = B.dynDb;
    } else {
        B.dynDb = B.g;
        B.act = 0.0f;
    }

    if (std::fabs(B.f - B.lf) > 1e-4f * B.f || std::fabs(gEff - B.lg) > 0.005f || std::fabs(B.q - B.lq) > 1e-4f * B.q
        || ch != B.lc) {
        B.lf = B.f; B.lg = gEff; B.lq = B.q; B.lc = ch;
        BandSettings s = B.cur;
        s.freq = B.f; s.q = B.q;
        designBand(B.design, s, gEff, ch, sr);
    }
    bandGainShown[(size_t) bi].store(typeUsesGain(B.cur.type) ? gEff * B.mix : 0.0f, std::memory_order_relaxed);
    bandAct[(size_t) bi].store(B.act, std::memory_order_relaxed);
}

void CellalEngine::process(float* const* io, int numCh, int n, const float* sc, const EngineParams& p) {
    if (numCh <= 0 || n <= 0) return;
    const bool stereo = numCh >= 2;
    float* L0 = io[0];
    float* R0 = stereo ? io[1] : nullptr;
    character = p.character;

    bank.smooth = std::max(p.smooth, 0.55f * p.magic);
    bank.unmask = p.unmask;
    bank.sidechainPresent = sc != nullptr;
    magic.amount = p.magic;
    colour.amount = std::clamp(std::max(p.colour, 0.25f * p.magic), 0.0f, 1.0f);
    colour.character = p.character;

    for (int start = 0; start < n; start += kUpd) {
        const int len = std::min(kUpd, n - start);
        for (int b = 0; b < kNumBands; ++b) updateBand(b, p.bands[(size_t) b], p.character);

        // listen (solo a band)
        int lb = p.listenBand;
        if (lb >= 0 && lb < kNumBands && ! p.bands[(size_t) lb].on) lb = -1;
        float listenTarget = 0.0f;
        if (lb >= 0) {
            const auto& wb = p.bands[(size_t) lb];
            if (lb != listenBandNow) { for (auto& s : listenSt) s.reset(); listenBandNow = lb; }
            const float q = (wb.type == Bell || wb.type == Notch || wb.type == BandPassT) ? std::clamp(wb.q, 0.7f, 12.0f) : 0.9f;
            listenC = makeSvf(SvfKind::BandPass, std::clamp(wb.freq, 20.0f, 0.45f * srf), q, 0, sr);
            listenTarget = 1.0f;
        }

        // output gain and auto gain: glide over this slice
        outStep = (dbToGain(std::clamp(p.outputDb, -24.0f, 24.0f)) - outG) / (float) len;
        float autoTarget = 0.0f;
        if (p.autoGain && inP > 1e-6f && outP > 1e-10f)
            autoTarget = std::clamp(10.0f * std::log10(inP / outP), -12.0f, 12.0f);
        else if (p.autoGain)
            autoTarget = autoDb;                           // silence: hold
        autoDb = aSmoothUp * autoDb + (1.0f - aSmoothUp) * autoTarget;
        if (std::fabs(autoDb) < 1e-4f && ! p.autoGain) autoDb = 0.0f;
        autoStep = (dbToGain(autoDb) - autoG) / (float) len;

        for (int i = start; i < start + len; ++i) {
            const float inL = L0[i];
            const float inR = stereo ? R0[i] : inL;
            float M = stereo ? 0.5f * (inL + inR) : inL;
            float S = stereo ? 0.5f * (inL - inR) : 0.0f;
            envBroad[0] = aFast * envBroad[0] + (1 - aFast) * M * M;
            envBroad[1] = aFast * envBroad[1] + (1 - aFast) * S * S;
            for (int b = 0; b < kNumBands; ++b) {
                Band& B = bands[(size_t) b];
                if (! B.running) continue;
                if (B.mix < B.mixTarget) B.mix = std::min(B.mixTarget, B.mix + mixStep);
                else if (B.mix > B.mixTarget) B.mix = std::max(B.mixTarget, B.mix - mixStep);
                if (typeUsesDyn(B.cur.type) && B.cur.dyn > 0.001f) {
                    const float dx = B.cur.place == Side ? S : M;
                    const float y = B.det[1].process(B.det[0].process(dx, B.detC), B.detC);
                    B.envFast = aFast * B.envFast + (1 - aFast) * y * y;
                }
                const float m = B.mix;
                if (B.cur.place != Side) {
                    float y = M;
                    for (int s = 0; s < B.design.n; ++s) y = B.st[0][(size_t) s].process(y, B.design.st[(size_t) s]);
                    M = m >= 1.0f ? y : M + m * (y - M);
                }
                if (stereo && B.cur.place != Mid) {
                    float y = S;
                    for (int s = 0; s < B.design.n; ++s) y = B.st[1][(size_t) s].process(y, B.design.st[(size_t) s]);
                    S = m >= 1.0f ? y : S + m * (y - S);
                }
            }
            float L = stereo ? M + S : M;
            float R = stereo ? M - S : M;
            bank.process(L, R, sc != nullptr ? sc[i] : 0.0f);
            magic.process(L, R);
            colour.process(L, R);
            inP = aLevel * inP + (1 - aLevel) * 0.5f * (inL * inL + inR * inR);
            outP = aLevel * outP + (1 - aLevel) * 0.5f * (L * L + R * R);
            autoG += autoStep;
            outG += outStep;
            const float g = autoG * outG;
            L *= g; R *= g;
            if (listenTarget > 0.0f || listenMix > 0.0f) {
                if (listenMix < listenTarget) listenMix = std::min(listenTarget, listenMix + mixStep);
                else if (listenMix > listenTarget) listenMix = std::max(listenTarget, listenMix - mixStep);
                const float lL = listenSt[0].process(inL, listenC) * outG;
                const float lR = stereo ? listenSt[1].process(inR, listenC) * outG : lL;
                L += listenMix * (lL - L);
                R += listenMix * (lR - R);
            }
            L0[i] = L;
            if (stereo) R0[i] = R;
        }
    }
    for (auto& b : bands)
        for (auto& c : b.st) for (auto& s : c) s.flush();
    for (int k = 0; k < ResonanceBank::kBands; ++k) bankCut[(size_t) k].store(bank.bandCutDb(k), std::memory_order_relaxed);
    autoShown.store(autoDb, std::memory_order_relaxed);
}

} // namespace cellal::dsp
