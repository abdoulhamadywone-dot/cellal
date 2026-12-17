// CELLAL — DSP and assistant tests (no JUCE needed)
#include "../src/dsp/CellalEngine.h"
#include "../src/assistant/VoiceDoctor.h"
#include <chrono>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using namespace cellal;
using namespace cellal::dsp;

static int failures = 0;
static void check(bool ok, const std::string& what) {
    std::printf("  %s %s\n", ok ? "ok:  " : "FAIL:", what.c_str());
    if (! ok) ++failures;
}

static constexpr double SR = 48000.0;

// level of a sine of frequency f after the engine (dB relative to the input), measured once settled
static float engineGainAt(const EngineParams& p, float f, int ch = 2, int which = 0, float inL = 1.0f, float inR = 1.0f) {
    CellalEngine e;
    e.prepare(SR, 512);
    const int n = (int) (1.2 * SR);
    std::vector<float> L((size_t) n), R((size_t) n);
    for (int i = 0; i < n; ++i) {
        const float s = 0.25f * (float) std::sin(2 * kPi * f * i / SR);
        L[(size_t) i] = s * inL; R[(size_t) i] = s * inR;
    }
    for (int s = 0; s < n; s += 512) {
        float* io[2] = { L.data() + s, R.data() + s };
        e.process(io, ch, std::min(512, n - s), nullptr, p);
    }
    double a = 0;
    const auto& v = which == 0 ? L : R;
    for (int i = n / 2; i < n; ++i) a += (double) v[(size_t) i] * v[(size_t) i];
    const double ref = 0.25 * 0.25 * 0.5 * (n - n / 2);
    return (float) (10.0 * std::log10(a / ref + 1e-30));
}

static EngineParams flat() {
    EngineParams p;
    for (int b = 0; b < kNumBands; ++b) { p.bands[(size_t) b] = BandSettings(); p.bands[(size_t) b].on = false; }
    return p;
}

int main() {
    std::printf("[CELLAL tests]\n");

    // ------------------------------------------------------------ 1. filter shapes = drawn curves
    {
        struct Case { int type; float f, g, q; int slope; float probe; };
        const Case cases[] = {
            { Bell, 1000, 6, 1.0f, 1, 1000 }, { Bell, 1000, -9, 4.0f, 1, 1100 }, { LowShelf, 200, 5, 0.71f, 1, 60 },
            { HighShelf, 8000, -4, 0.71f, 1, 15000 }, { LowCut, 100, 0, 0.71f, 1, 50 }, { LowCut, 100, 0, 0.71f, 5, 50 },
            { LowCut, 100, 0, 0.71f, 2, 70 }, { HighCut, 5000, 0, 0.71f, 3, 10000 }, { HighCut, 5000, 0, 0.71f, 0, 10000 },
            { Notch, 1000, 0, 4.0f, 1, 1030 }, { BandPassT, 1000, 0, 2.0f, 1, 2000 }, { Tilt, 1000, 8, 0.71f, 1, 100 },
            { FlatTilt, 1000, 10, 0.71f, 1, 8000 }, { AllPassT, 1000, 0, 1.0f, 1, 700 },
        };
        float worst = 0;
        for (const auto& c : cases) {
            EngineParams p = flat();
            p.bands[2] = { true, c.type, c.f, c.g, c.q, c.slope, 0, Stereo };
            const float meas = engineGainAt(p, c.probe);
            BandDesign d; designBand(d, p.bands[2], c.g, Modern, SR);
            const float pred = (float) (20.0 * std::log10(std::abs(bandResponse(d, c.probe, SR))));
            worst = std::max(worst, std::fabs(meas - pred));
            if (std::fabs(meas - pred) > 0.25f) std::printf("    type %d at %.0f Hz: measured %.2f dB, curve %.2f dB\n", c.type, c.probe, meas, pred);
        }
        check(worst < 0.25f, "every filter type sounds exactly like the curve drawn (worst " + std::to_string(worst) + " dB)");
        // cut slopes
        auto cutAt = [&](int slope) {
            EngineParams p = flat();
            p.bands[0] = { true, LowCut, 1000, 0, 0.7071f, slope, 0, Stereo };
            return engineGainAt(p, 250);   // two octaves below
        };
        const float s6 = cutAt(0), s24 = cutAt(3), s48 = cutAt(5);
        std::printf("    coupe-bas 2 octaves below: 6 dB/oct %.1f, 24 dB/oct %.1f, 48 dB/oct %.1f dB\n", s6, s24, s48);
        check(s6 < -10 && s6 > -14 && s24 < -46 && s24 > -50 && s48 < -92, "cut slopes are 6 .. 48 dB per octave");
        // flat tilt: about gain/10 dB per octave
        EngineParams p = flat();
        p.bands[3] = { true, FlatTilt, 1000, 10, 0.71f, 1, 0, Stereo };
        const float lo = engineGainAt(p, 125), hi = engineGainAt(p, 8000);
        std::printf("    tilt plat +10: 125 Hz %.2f dB, 8 kHz %.2f dB (slope %.2f dB/oct)\n", lo, hi, (hi - lo) / 6.0f);
        check((hi - lo) / 6.0f > 0.7f && (hi - lo) / 6.0f < 1.3f, "tilt plat is a steady slope (about gain/10 dB per octave)");
    }

    // ------------------------------------------------------------ 2. transparent when flat
    {
        EngineParams p = flat();
        for (int b = 1; b <= 6; ++b) p.bands[(size_t) b] = { true, Bell, 300.0f * (float) b, 0, 0.71f, 1, 0, Stereo };
        CellalEngine e; e.prepare(SR, 512);
        std::mt19937 rng(3); std::normal_distribution<float> nd(0, 0.2f);
        const int n = 48000;
        std::vector<float> L((size_t) n), R((size_t) n), L0, R0;
        for (int i = 0; i < n; ++i) { L[(size_t) i] = nd(rng); R[(size_t) i] = nd(rng); }
        L0 = L; R0 = R;
        for (int s = 0; s < n; s += 333) { float* io[2] = { L.data() + s, R.data() + s }; e.process(io, 2, std::min(333, n - s), nullptr, p); }
        float md = 0;
        for (int i = 0; i < n; ++i) md = std::max({ md, std::fabs(L[(size_t) i] - L0[(size_t) i]), std::fabs(R[(size_t) i] - R0[(size_t) i]) });
        check(md < 1e-6f, "flat settings leave the sound untouched (max difference " + std::to_string(md) + ")");
    }

    // ------------------------------------------------------------ 3. Mid / Side
    {
        EngineParams p = flat();
        p.bands[2] = { true, Bell, 1000, 6.0206f, 1.0f, 1, 0, Mid };
        const float l = engineGainAt(p, 1000, 2, 0, 1.0f, 0.0f), r = engineGainAt(p, 1000, 2, 1, 1.0f, 0.0f);
        // M doubled, S unchanged: L = 1.5, R = 0.5
        check(std::fabs(l - 20 * std::log10(1.5f)) < 0.15f && std::fabs(r - 20 * std::log10(0.5f)) < 0.15f,
              "a Mid band acts on the centre only (L " + std::to_string(l) + " dB, R " + std::to_string(r) + " dB)");
        p.bands[2].place = Side;
        const float l2 = engineGainAt(p, 1000, 2, 0, 1.0f, 1.0f);
        check(std::fabs(l2) < 0.05f, "a Side band leaves a centred (mono) sound alone");
    }

    // ------------------------------------------------------------ 4. no clicks when anything moves
    {
        CellalEngine e; e.prepare(SR, 256);
        EngineParams p = flat();
        const int n = (int) (4 * SR);
        std::vector<float> L((size_t) n), R((size_t) n);
        for (int i = 0; i < n; ++i) L[(size_t) i] = R[(size_t) i] = 0.5f * (float) std::sin(2 * kPi * 440 * i / SR);
        const float clean = 0.5f * (float) (2 * kPi * 440 / SR);
        float worst = 0, prev = 0;
        for (int s = 0, blk = 0; s < n; s += 256, ++blk) {
            switch (blk % 40) {   // a brutal sequence of changes
                case 1: p.bands[2] = { true, Bell, 450, 12, 2, 1, 0, Stereo }; break;
                case 6: p.bands[2].freq = 2000; break;
                case 10: p.bands[2].type = LowShelf; break;
                case 14: p.bands[2].gain = -18; break;
                case 18: p.bands[0] = { true, LowCut, 500, 0, 0.71f, 5, 0, Stereo }; break;
                case 22: p.bands[0].slope = 0; break;
                case 26: p.bands[2].on = false; p.bands[0].on = false; break;
                case 28: p.character = (p.character + 1) % kNumCharacters; p.colour = 0.8f; p.magic = 0.7f; break;
                case 32: p.listenBand = 2; p.bands[2].on = true; break;
                case 36: p.listenBand = -1; p.colour = 0; p.magic = 0; p.outputDb = -6; p.autoGain = true; break;
                case 39: p.outputDb = 0; p.autoGain = false; break;
                default: break;
            }
            float* io[2] = { L.data() + s, R.data() + s };
            e.process(io, 2, 256, nullptr, p);
            for (int i = s; i < s + 256; ++i) { worst = std::max(worst, std::fabs(L[(size_t) i] - prev)); prev = L[(size_t) i]; }
        }
        std::printf("    largest step %.4f (clean sine %.4f)\n", worst, clean);
        check(worst < 4.2f * clean, "switching, retyping and moving bands never clicks");
    }

    // ------------------------------------------------------------ 5. dynamic band (de-essing)
    {
        CellalEngine e; e.prepare(SR, 512);
        EngineParams p = flat();
        p.bands[5] = { true, Bell, 6500, -9, 2.5f, 1, 1.0f, Stereo };
        const int n = (int) (4 * SR);
        std::vector<float> L((size_t) n), R((size_t) n), in((size_t) n);
        std::mt19937 rng(9); std::normal_distribution<float> nd(0, 1);
        for (int i = 0; i < n; ++i) {
            const double t = i / SR;
            const bool burst = std::fmod(t, 0.5) > 0.40;                 // an "s" every half second
            float x = 0.2f * (float) std::sin(2 * kPi * 300 * t) + 0.02f * (float) std::sin(2 * kPi * 6500 * t);
            if (burst) x += 0.25f * (float) std::sin(2 * kPi * 6500 * t + 0.3);
            L[(size_t) i] = R[(size_t) i] = in[(size_t) i] = x;
        }
        float minG = 0, idleG = -100;
        for (int s = 0; s < n; s += 512) {
            float* io[2] = { L.data() + s, R.data() + s };
            e.process(io, 2, 512, nullptr, p);
            const double t = (s + 256) / SR;
            if (t > 1.0) {
                const float g = e.bandGainNow(5);
                minG = std::min(minG, g);
                if (std::fmod(t, 0.5) > 0.10 && std::fmod(t, 0.5) < 0.35) idleG = std::max(idleG, g);
            }
        }
        std::printf("    de-esser band: %.1f dB on the s, %.1f dB between\n", minG, idleG);
        check(minG < -6.5f && idleG > -2.5f, "a dynamic band only cuts while the sibilance is there");
    }

    // ------------------------------------------------------------ 6. Lissage finds a ringing resonance
    {
        ResonanceBank bank; bank.prepare((float) SR); bank.smooth = 0.8f;
        std::mt19937 rng(5); std::normal_distribution<float> nd(0, 0.05f);
        SvfCoeffs peak = makeSvf(SvfKind::Bell, 2520, 8, 15, SR);
        SvfState st;
        float worstK = 0; int at = -1;
        for (int i = 0; i < (int) (2 * SR); ++i) {
            float x = st.process(nd(rng), peak);
            float l = x, r = x;
            bank.process(l, r, 0.0f);
        }
        for (int k = 0; k < ResonanceBank::kBands; ++k) if (bank.bandCutDb(k) < worstK) { worstK = bank.bandCutDb(k); at = k; }
        std::printf("    deepest cut %.1f dB at %.0f Hz\n", worstK, at >= 0 ? ResonanceBank::bandHz(at) : 0.0f);
        check(at >= 0 && std::fabs(std::log2(ResonanceBank::bandHz(at) / 2520.0f)) < 0.3f && worstK < -4.0f,
              "Lissage cuts the resonance where it rings");
    }

    // ------------------------------------------------------------ 7. Démasquage
    {
        ResonanceBank bank; bank.prepare((float) SR); bank.unmask = 1.0f; bank.sidechainPresent = true;
        std::mt19937 rng(8); std::normal_distribution<float> nd(0, 0.1f);
        SvfCoeffs voiceBp = makeSvf(SvfKind::BandPass, 1000, 2.0, 0, SR);
        SvfState vs;
        for (int i = 0; i < (int) (2 * SR); ++i) {
            const float beat = nd(rng);
            const float voice = 1.5f * vs.process(nd(rng), voiceBp);
            float l = beat, r = beat;
            bank.process(l, r, voice);
        }
        float c1k = bank.bandCutDb(3), c4k = bank.bandCutDb(12), c300 = bank.bandCutDb(0);
        for (int k = 0; k < ResonanceBank::kBands; ++k)
            if (std::fabs(std::log2(ResonanceBank::bandHz(k) / 1000.0f)) < 0.2f) c1k = std::min(c1k, bank.bandCutDb(k));
        std::printf("    beat pulled back: %.1f dB near 1 kHz (voice), %.1f dB at 4 kHz, %.1f dB at 250 Hz\n", c1k, c4k, c300);
        check(c1k < -3.0f && c4k > -1.5f && c300 > -1.0f, "Démasquage makes room only where the voice sings");
    }

    // ------------------------------------------------------------ 8. Assistant Perfect
    auto voice = [](bool problems, unsigned seed) {
        std::vector<float> v((size_t) (10 * SR));
        std::mt19937 rng(seed); std::normal_distribution<float> nd(0, 1);
        const float notes[] = { 196, 220, 247, 262, 220, 196, 175, 196 };
        double ph = 0;
        SvfCoeffs f1 = makeSvf(SvfKind::Bell, 500, 2, 6, SR), f2 = makeSvf(SvfKind::Bell, 1500, 3, 5, SR),
                  f3 = makeSvf(SvfKind::Bell, 2600, 4, 5, SR), tilt = makeSvf(SvfKind::Bell, 3400, 4, 4, SR),
                  mud = makeSvf(SvfKind::Bell, 300, 1.4, 9, SR), harsh = makeSvf(SvfKind::Bell, 3600, 5, 10, SR),
                  sibBp = makeSvf(SvfKind::BandPass, 7000, 2, 0, SR), body = makeSvf(SvfKind::HighPass, 90, 0.7, 0, SR),
                  top = makeSvf(SvfKind::LowPass, 7000, 0.7, 0, SR);
        SvfState s1, s2, s3, s4, s5, s6, s7, s8, s9;
        for (size_t i = 0; i < v.size(); ++i) {
            const double t = (double) i / SR;
            const int ni = (int) (t / 1.25) % 8;
            const bool gap = std::fmod(t, 1.25) > 1.05;
            const double f0 = notes[ni] * std::pow(2.0, 0.25 / 12.0 * std::sin(2 * kPi * 5.2 * t));
            ph += 2 * kPi * f0 / SR;
            // a glottal-like pulse train: rich harmonics falling with frequency
            float src = 0;
            for (int h = 1; h <= 90; ++h) if (h * f0 < 0.45 * SR) src += (float) (std::sin(h * ph) / std::pow((double) h, 0.8));
            float x = s4.process(src, tilt);
            x = s1.process(x, f1); x = s2.process(x, f2); x = s3.process(x, f3);
            x = s8.process(x, body);
            x = s9.process(x, top);
            x *= gap ? 0.0f : 0.08f;
            const bool ess = std::fmod(t, 1.25) < 0.08;                      // a sibilant at each word
            if (ess) x += (problems ? 0.25f : 0.05f) * s7.process(nd(rng), sibBp);
            if (problems) {
                x = s5.process(x, mud);
                x = s6.process(x, harsh);
                x += 0.004f * (float) std::sin(2 * kPi * 50 * t) + 0.002f * (float) std::sin(2 * kPi * 100 * t + 1);   // hum
                x += 0.0012f * nd(rng);                                                                                // hiss
                x += 0.02f * (float) std::sin(2 * kPi * 22 * t);                                                       // rumble
            } else {
                x += 0.00003f * nd(rng);
            }
            v[i] = x;
        }
        return v;
    };
    {
        const auto v = voice(true, 1);
        const auto t0 = std::chrono::steady_clock::now();
        const auto d = assist::analyse(v.data(), (int) v.size(), SR, assist::Source::Sung);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::printf("    diagnosis in %.0f ms, lowest note %.0f Hz\n", ms, d.lowestNoteHz);
        auto has = [&](assist::Kind k, float lo, float hi) {
            for (const auto& f : d.findings) if (f.kind == k && (lo <= 0 || (f.freq >= lo && f.freq <= hi))) return true;
            return false;
        };
        const char* names[] = { "Rumble", "Hum", "Boom", "Mud", "Boxy", "Resonance", "Harsh", "Sibilance", "PresenceLow", "AirLow", "Hiss", "Healthy" };
        for (const auto& f : d.findings) std::printf("      - %s %.0f Hz (%.1f dB)\n", names[(int) f.kind], f.freq, f.amount);
        for (int b = 0; b < 8; ++b) {
            const auto& pb = d.bands[(size_t) b];
            if (pb.on) std::printf("      band %d: type %d %.0f Hz %+.1f dB Q %.2f dyn %.0f%%\n", b + 1, pb.type, pb.freq, pb.gain, pb.q, pb.dyn * 100);
        }
        check(d.valid, "the assistant gives a diagnosis");
        check(d.lowestNoteHz > 150 && d.lowestNoteHz < 200, "it hears the lowest note sung (175 Hz)");
        check(d.bands[0].on && d.bands[0].type == LowCut && d.bands[0].freq > 100 && d.bands[0].freq < 140, "coupe-bas set under the voice");
        check(has(assist::Kind::Hum, 45, 55), "it finds the 50 Hz hum");
        check(has(assist::Kind::Mud, 220, 400), "it finds the mud around 300 Hz");
        check(has(assist::Kind::Harsh, 3000, 4300), "it finds the harsh peak at 3.6 kHz");
        check(has(assist::Kind::Sibilance, 5500, 9000), "it finds the sibilance");
        check(has(assist::Kind::Hiss, 0, 0), "it hears the hiss in the pauses");
        check(has(assist::Kind::Rumble, 0, 0), "it hears the rumble");

        const auto c = voice(false, 2);
        const auto dc = assist::analyse(c.data(), (int) c.size(), SR, assist::Source::Sung);
        int cuts = 0;
        for (int b = 1; b < 7; ++b) if (dc.bands[(size_t) b].on && dc.bands[(size_t) b].gain < -3.0f) ++cuts;
        std::printf("    clean voice: %d findings, %d cuts\n", (int) dc.findings.size(), cuts);
        for (int b = 0; b < 8; ++b) if (dc.bands[(size_t) b].on) std::printf("      band %d: type %d %.0f Hz %+.1f dB\n", b + 1, dc.bands[(size_t) b].type, dc.bands[(size_t) b].freq, dc.bands[(size_t) b].gain);
        for (const auto& f : dc.findings) std::printf("      - %s %.0f Hz (%.1f dB)\n", names[(int) f.kind], f.freq, f.amount);
        auto hasC = [&](assist::Kind k) { for (const auto& f : dc.findings) if (f.kind == k) return true; return false; };
        check(! hasC(assist::Kind::Hum) && ! hasC(assist::Kind::Hiss) && ! hasC(assist::Kind::Resonance) && cuts <= 2,
              "a clean voice is left mostly alone");
        std::vector<float> silence((size_t) SR * 8, 0.0f);
        check(assist::analyse(silence.data(), (int) silence.size(), SR, assist::Source::Sung).notEnough, "silence: asks for more voice");
    }

    // ------------------------------------------------------------ 9. CPU
    {
        CellalEngine e; e.prepare(SR, 256);
        EngineParams p = flat();
        for (int b = 0; b < kNumBands; ++b) p.bands[(size_t) b] = { true, b == 0 ? LowCut : b == 7 ? HighCut : Bell, 60.0f * std::pow(2.0f, (float) b * 1.2f), -4, 1.5f, 5, 1.0f, b % 3 };
        p.magic = 1; p.colour = 1; p.smooth = 1; p.unmask = 1; p.character = SoftP; p.autoGain = true;
        std::vector<float> L(256), R(256), sc(256);
        std::mt19937 rng(1); std::normal_distribution<float> nd(0, 0.1f);
        const int blocks = (int) (10 * SR / 256);
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b) {
            for (int i = 0; i < 256; ++i) { L[(size_t) i] = nd(rng); R[(size_t) i] = nd(rng); sc[(size_t) i] = nd(rng); }
            float* io[2] = { L.data(), R.data() };
            e.process(io, 2, 256, sc.data(), p);
        }
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("    everything on, stereo 48 kHz: %.1f %% of one core\n", 100.0 * s / 10.0);
        check(s / 10.0 < 0.25, "light enough to run on many tracks");
        bool finite = true;
        for (float v : L) finite = finite && std::isfinite(v);
        check(finite, "output stays finite with everything on");
    }

    std::printf(failures == 0 ? "ALL PASSED\n" : "%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
