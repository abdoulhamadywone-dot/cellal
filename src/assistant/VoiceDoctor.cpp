#include "VoiceDoctor.h"
#include "../dsp/EqDesign.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

namespace cellal::assist {

namespace {

struct Pt { float hz, db; };

const std::vector<Pt>& curve(Source s) {
    static const std::vector<Pt> sung { {20,-30},{50,-18},{100,-9},{200,-2},{400,0},{800,-3},{1500,-7},{3000,-10},{5000,-14},{8000,-19},{12000,-25},{16000,-31},{20000,-38} };
    static const std::vector<Pt> rap { {20,-28},{50,-17},{100,-8},{200,-2},{400,0},{800,-3},{1500,-6.5f},{3000,-9},{5000,-12.5f},{8000,-17.5f},{12000,-23},{16000,-29},{20000,-36} };
    static const std::vector<Pt> spoken { {20,-34},{50,-22},{100,-12},{200,-3},{400,0},{800,-3},{1500,-7},{3000,-10.5f},{5000,-15},{8000,-21},{12000,-28},{16000,-34},{20000,-40} };
    static const std::vector<Pt> instr { {20,0},{30,3},{50,4.5f},{100,3},{200,0},{400,-3.5f},{800,-7},{1600,-10.5f},{3200,-14},{6400,-17.5f},{12800,-21},{20000,-25} };
    static const std::vector<Pt> mix { {20,4},{30,7},{60,6.5f},{120,3},{240,0},{480,-4.5f},{960,-9},{1920,-13.5f},{3840,-18},{7680,-22.5f},{15360,-27},{20000,-30} };
    switch (s) {
        case Source::Rap: return rap;
        case Source::Spoken: return spoken;
        case Source::Instrument: return instr;
        case Source::Mix: return mix;
        default: return sung;
    }
}

float interp(const std::vector<Pt>& c, float hz) {
    if (hz <= c.front().hz) return c.front().db;
    if (hz >= c.back().hz) return c.back().db;
    for (size_t i = 1; i < c.size(); ++i) {
        if (hz <= c[i].hz) {
            const float t = std::log2(hz / c[i - 1].hz) / std::log2(c[i].hz / c[i - 1].hz);
            return c[i - 1].db + t * (c[i].db - c[i - 1].db);
        }
    }
    return c.back().db;
}

void fft(std::vector<std::complex<float>>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        const double ang = -2.0 * dsp::kPi / (double) len;
        const std::complex<float> wl((float) std::cos(ang), (float) std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t j = 0; j < len / 2; ++j) {
                const auto u = a[i + j], v = a[i + j + len / 2] * w;
                a[i + j] = u + v;
                a[i + j + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

float percentile(std::vector<float> v, float p) {
    if (v.empty()) return 0.0f;
    std::sort(v.begin(), v.end());
    const size_t i = (size_t) std::clamp((int) std::lround(p * (float) (v.size() - 1)), 0, (int) v.size() - 1);
    return v[i];
}

float toDb(double p) { return (float) (10.0 * std::log10(std::max(p, 1e-20))); }

// Spectrum on a 1/24-octave grid from 20 Hz
struct Grid {
    std::vector<float> hz;
    float fmax = 20000;
    void build(double sr) {
        hz.clear();
        fmax = (float) std::min(20000.0, 0.45 * sr);
        for (int k = 0;; ++k) {
            const float f = 20.0f * std::pow(2.0f, (float) k / 24.0f);
            if (f > fmax) break;
            hz.push_back(f);
        }
    }
    int index(float f) const {
        return std::clamp((int) std::lround(24.0f * std::log2(std::max(f, 20.0f) / 20.0f)), 0, (int) hz.size() - 1);
    }
};

std::vector<float> toGrid(const std::vector<double>& power, double binHz, const Grid& g) {
    std::vector<float> out(g.hz.size(), -200.0f);
    const int nb = (int) power.size();
    for (size_t k = 0; k < g.hz.size(); ++k) {
        const double f = g.hz[k];
        const double lo = f * std::pow(2.0, -1.0 / 48.0), hi = f * std::pow(2.0, 1.0 / 48.0);
        const int b0 = (int) std::ceil(lo / binHz), b1 = (int) std::floor(hi / binHz);
        double p = 0;
        if (b1 >= b0 && b0 >= 1) {
            for (int b = b0; b <= std::min(b1, nb - 1); ++b) p += power[(size_t) b];
            p /= (double) (std::min(b1, nb - 1) - b0 + 1);
        } else {
            const double x = f / binHz;
            const int i0 = std::clamp((int) std::floor(x), 1, nb - 2);
            const double t = std::clamp(x - i0, 0.0, 1.0);
            p = (1 - t) * power[(size_t) i0] + t * power[(size_t) i0 + 1];
        }
        out[k] = toDb(p);
    }
    return out;
}

std::vector<float> smoothDb(const std::vector<float>& db, int half) {
    std::vector<float> out(db.size());
    for (int k = 0; k < (int) db.size(); ++k) {
        double p = 0; int n = 0;
        for (int j = std::max(0, k - half); j <= std::min((int) db.size() - 1, k + half); ++j) {
            p += std::pow(10.0, db[(size_t) j] / 10.0); ++n;
        }
        out[(size_t) k] = toDb(p / std::max(1, n));
    }
    return out;
}

// peak of an array over a frequency range
struct Peak { float hz = 0, v = -1e9f; };
Peak maxIn(const std::vector<float>& v, const Grid& g, float lo, float hi) {
    Peak p;
    for (size_t k = 0; k < g.hz.size(); ++k)
        if (g.hz[k] >= lo && g.hz[k] <= hi && v[k] > p.v) { p.v = v[k]; p.hz = g.hz[k]; }
    return p;
}
[[maybe_unused]] Peak minIn(const std::vector<float>& v, const Grid& g, float lo, float hi) {
    Peak p; p.v = 1e9f;
    for (size_t k = 0; k < g.hz.size(); ++k)
        if (g.hz[k] >= lo && g.hz[k] <= hi && v[k] < p.v) { p.v = v[k]; p.hz = g.hz[k]; }
    return p;
}
float meanIn(const std::vector<float>& v, const Grid& g, float lo, float hi) {
    double s = 0; int n = 0;
    for (size_t k = 0; k < g.hz.size(); ++k)
        if (g.hz[k] >= lo && g.hz[k] <= hi) { s += v[k]; ++n; }
    return n > 0 ? (float) (s / n) : 0.0f;
}

bool isVoice(Source s) { return s == Source::Sung || s == Source::Rap || s == Source::Spoken; }

} // namespace

float targetDb(float hz, Source src) { return interp(curve(src), hz); }

const std::vector<Zone>& zones() {
    static const std::vector<Zone> z {
        { Kind::Rumble, 20.0f, 60.0f },
        { Kind::Boom, 70.0f, 180.0f },
        { Kind::Mud, 180.0f, 500.0f },
        { Kind::Boxy, 500.0f, 1500.0f },
        { Kind::Harsh, 2000.0f, 5000.0f },
        { Kind::Sibilance, 5000.0f, 10000.0f },
        { Kind::AirLow, 10000.0f, 16000.0f },
    };
    return z;
}

std::vector<float> zoneDeviations(const std::function<float(float)>& spec, Source src) {
    // level reference: median deviation between 150 Hz and 5 kHz
    std::vector<float> d;
    for (float f = 150.0f; f <= 5000.0f; f *= 1.0905f) d.push_back(spec(f) - targetDb(f, src));
    const float off = percentile(d, 0.5f);
    std::vector<float> out;
    for (const auto& z : zones()) {
        double s = 0; int n = 0;
        for (float f = z.lo; f <= z.hi; f *= 1.0905f) { s += spec(f) - targetDb(f, src) - off; ++n; }
        out.push_back(n > 0 ? (float) (s / n) : 0.0f);
    }
    return out;
}

Diagnosis analyse(const float* x, int n, double sr, Source src) {
    using namespace dsp;
    Diagnosis D;
    const int N = sr > 60000.0 ? 8192 : 4096;
    const int hop = N / 4;
    if (x == nullptr || n < N * 6) { D.notEnough = true; return D; }

    // ---------------------------------------------------------------- frames
    std::vector<float> win((size_t) N);
    for (int i = 0; i < N; ++i) win[(size_t) i] = 0.5f - 0.5f * (float) std::cos(2.0 * kPi * i / (N - 1));
    const int frames = 1 + (n - N) / hop;
    const int nb = N / 2 + 1;
    const double binHz = sr / N;
    const auto bin = [&](double hz) { return std::clamp((int) std::lround(hz / binHz), 1, nb - 1); };
    // every frame's power spectrum; the level of a frame is measured above 150 Hz, so rumble and hum
    // in the pauses do not hide them
    std::vector<float> spectra((size_t) frames * (size_t) nb);
    std::vector<float> frameDb((size_t) frames);
    std::vector<std::complex<float>> buf((size_t) N);
    const double wNorm = std::accumulate(win.begin(), win.end(), 0.0, [](double acc, float w) { return acc + (double) w * w; });
    for (int f = 0; f < frames; ++f) {
        for (int i = 0; i < N; ++i) buf[(size_t) i] = { x[(size_t) (f * hop + i)] * win[(size_t) i], 0.0f };
        fft(buf);
        double e = 0;
        float* row = spectra.data() + (size_t) f * (size_t) nb;
        for (int b = 0; b < nb; ++b) {
            row[b] = std::norm(buf[(size_t) b]);
            if (b >= bin(150)) e += row[b];
        }
        frameDb[(size_t) f] = toDb(2.0 * e / (wNorm * N));
    }
    const float maxDb = *std::max_element(frameDb.begin(), frameDb.end());
    if (maxDb < -60.0f) { D.notEnough = true; return D; }

    std::vector<double> ltasA((size_t) nb, 0.0), ltasQ((size_t) nb, 0.0), ltasSib((size_t) nb, 0.0),
                        ltasBody((size_t) nb, 0.0), ltasA1((size_t) nb, 0.0), ltasA2((size_t) nb, 0.0);
    int nA = 0, nQ = 0, nSib = 0, nBody = 0, nA1 = 0, nA2 = 0;
    std::vector<int> activeFrames;
    // a sibilant frame is a burst of 4.5 .. 11 kHz well above what the voice usually has there
    std::vector<float> hfDb((size_t) frames, -200.0f);
    float hfMedian = 0.0f;
    {
        std::vector<float> act;
        for (int f = 0; f < frames; ++f) {
            const float* pw = spectra.data() + (size_t) f * (size_t) nb;
            double hf = 0;
            for (int b = bin(4500); b <= bin(std::min(11000.0, 0.45 * sr)); ++b) hf += pw[b];
            hfDb[(size_t) f] = toDb(hf);
            if (frameDb[(size_t) f] > std::max(maxDb - 28.0f, -62.0f)) act.push_back(hfDb[(size_t) f]);
        }
        hfMedian = percentile(act, 0.5f);
    }
    for (int f = 0; f < frames; ++f) {
        const float fd = frameDb[(size_t) f];
        const bool active = fd > std::max(maxDb - 28.0f, -62.0f);
        const bool quiet = fd < maxDb - 32.0f && fd > -120.0f;
        if (! active && ! quiet) continue;
        const float* pw = spectra.data() + (size_t) f * (size_t) nb;
        if (active) {
            activeFrames.push_back(f);
            for (int b = 0; b < nb; ++b) ltasA[(size_t) b] += pw[b];
            ++nA;
            auto& half = f < frames / 2 ? ltasA1 : ltasA2;
            for (int b = 0; b < nb; ++b) half[(size_t) b] += pw[b];
            (f < frames / 2 ? nA1 : nA2)++;
            if (isVoice(src) && hfDb[(size_t) f] > hfMedian + 6.0f) {
                for (int b = 0; b < nb; ++b) ltasSib[(size_t) b] += pw[b];
                ++nSib;
            } else {
                for (int b = 0; b < nb; ++b) ltasBody[(size_t) b] += pw[b];
                ++nBody;
            }
        } else {
            for (int b = 0; b < nb; ++b) ltasQ[(size_t) b] += pw[b];
            ++nQ;
        }
    }
    if (nA < 8) { D.notEnough = true; return D; }
    auto norm = [](std::vector<double>& v, int c) { if (c > 0) for (auto& e : v) e /= c; };
    norm(ltasA, nA); norm(ltasQ, nQ); norm(ltasSib, nSib); norm(ltasBody, nBody); norm(ltasA1, nA1); norm(ltasA2, nA2);

    Grid G; G.build(sr);
    const auto A24 = toGrid(ltasA, binHz, G);
    const auto A6 = smoothDb(A24, 2), A3 = smoothDb(A24, 4), A1 = smoothDb(A24, 12);
    const bool haveQuiet = nQ >= 6;
    const auto Q24 = haveQuiet ? toGrid(ltasQ, binHz, G) : std::vector<float>();
    const auto Q1 = haveQuiet ? smoothDb(Q24, 12) : std::vector<float>();

    // ---------------------------------------------------------------- lowest notes (YIN)
    float f0Median = 0.0f;
    std::vector<float> f0All;
    if (isVoice(src) || src == Source::Instrument) {
        const int dec = std::max(1, (int) std::lround(sr / 12000.0));
        const double dsr = sr / dec;
        std::vector<float> y((size_t) (n / dec));
        for (size_t i = 0; i < y.size(); ++i) {
            double s = 0;
            for (int j = 0; j < dec; ++j) s += x[i * (size_t) dec + (size_t) j];
            y[i] = (float) (s / dec);
        }
        const int W = (int) (0.045 * dsr), tmax = (int) (dsr / 55.0), tmin = std::max(2, (int) (dsr / 1000.0));
        std::vector<float> d((size_t) tmax + 1);
        std::vector<float> f0s;
        for (int f : activeFrames) {
            const int c = (f * hop + N / 2) / dec;
            const int s0 = c - (W + tmax) / 2;
            if (s0 < 0 || s0 + W + tmax >= (int) y.size()) continue;
            for (int t = 1; t <= tmax; ++t) {
                double acc = 0;
                for (int j = 0; j < W; ++j) { const double e = y[(size_t) (s0 + j)] - y[(size_t) (s0 + j + t)]; acc += e * e; }
                d[(size_t) t] = (float) acc;
            }
            double run = 0;
            int best = -1;
            std::vector<float> cm((size_t) tmax + 1, 1.0f);
            for (int t = 1; t <= tmax; ++t) {
                run += d[(size_t) t];
                cm[(size_t) t] = run > 0 ? (float) (d[(size_t) t] * t / run) : 1.0f;
            }
            for (int t = tmin; t < tmax; ++t) {
                if (cm[(size_t) t] < 0.15f) {
                    while (t + 1 < tmax && cm[(size_t) t + 1] < cm[(size_t) t]) ++t;
                    best = t;
                    break;
                }
            }
            if (best > 0) {
                const float a = cm[(size_t) best - 1], b = cm[(size_t) best], cc = cm[(size_t) best + 1];
                const float den = a - 2 * b + cc;
                const float off = std::fabs(den) > 1e-9f ? 0.5f * (a - cc) / den : 0.0f;
                f0s.push_back((float) (dsr / (best + std::clamp(off, -0.5f, 0.5f))));
            }
        }
        f0All = f0s;
        if (f0s.size() >= 12) { D.lowestNoteHz = percentile(f0s, 0.08f); f0Median = percentile(f0s, 0.5f); }
    }

    // ---------------------------------------------------------------- deviation from the target
    std::vector<float> dev(G.hz.size());
    {
        std::vector<float> dd;
        for (size_t k = 0; k < G.hz.size(); ++k)
            if (G.hz[k] >= 150 && G.hz[k] <= 5000) dd.push_back(A3[k] - targetDb(G.hz[k], src));
        const float off = percentile(dd, 0.5f);
        for (size_t k = 0; k < G.hz.size(); ++k) dev[k] = A3[k] - targetDb(G.hz[k], src) - off;
    }
    const float bodyDb = meanIn(A1, G, 200, 2000);

    std::vector<BandProposal> props;   // parametric bands (bands 2..7)
    std::vector<int> prio;
    auto add = [&](BandProposal p, int priority) { p.on = true; props.push_back(p); prio.push_back(priority); };

    // ---------------------------------------------------------------- coupe-bas and rumble
    BandProposal hpf;
    if (isVoice(src)) {
        float fc = D.lowestNoteHz > 0 ? std::clamp(0.72f * D.lowestNoteHz, 60.0f, 150.0f)
                                      : (src == Source::Spoken ? 90.0f : src == Source::Rap ? 80.0f : 75.0f);
        const float sub = meanIn(A1, G, 20, std::max(40.0f, 0.8f * fc));
        const float rumble = sub - bodyDb;
        if (rumble > -18.0f) D.findings.push_back({ Kind::Rumble, 0.8f * fc, rumble + 18.0f });
        hpf = { true, LowCut, fc, 0, 0.71f, src == Source::Spoken ? 3 : 2, 0, false };
    } else {
        const float sub = meanIn(A1, G, 20, 28), ref = meanIn(A1, G, 45, 90);
        if (sub - ref > -8.0f) {
            D.findings.push_back({ Kind::Rumble, 25.0f, sub - ref + 8.0f });
            hpf = { true, LowCut, src == Source::Mix ? 24.0f : 30.0f, 0, 0.71f, 3, 0, false };
        }
    }

    // ---------------------------------------------------------------- hum (50 / 60 Hz and harmonics)
    // a long analysis (about 1.4 s windows, 0.7 Hz resolution) tells a steady mains tone from the voice
    {
        int NL = 1 << 15;
        while (NL * 2 <= n && NL * 2 <= (int) (1.6 * sr)) NL *= 2;
        if (NL <= n) {
            std::vector<double> lp((size_t) NL / 2 + 1, 0.0);
            std::vector<std::complex<float>> lb((size_t) NL);
            int segs = 0;
            for (int s0 = 0; s0 + NL <= n; s0 += NL / 2, ++segs) {
                for (int i = 0; i < NL; ++i)
                    lb[(size_t) i] = { x[(size_t) (s0 + i)] * (0.5f - 0.5f * (float) std::cos(2.0 * kPi * i / (NL - 1))), 0.0f };
                fft(lb);
                for (size_t b = 0; b < lp.size(); ++b) lp[b] += (double) std::norm(lb[b]);
            }
            const double lhz = sr / NL;
            auto peakness = [&](double h) {
                const int c = (int) std::lround(h / lhz);
                double pk = 0;
                for (int b = c - 2; b <= c + 2; ++b) if (b > 0 && b < (int) lp.size()) pk = std::max(pk, lp[(size_t) b]);
                std::vector<float> ref;
                for (int b = (int) (0.80 * h / lhz); b <= (int) (1.20 * h / lhz); ++b) {
                    const double fh = b * lhz;
                    if (b > 0 && b < (int) lp.size() && std::fabs(fh / h - 1.0) > 0.07) ref.push_back((float) lp[(size_t) b]);
                }
                return ref.empty() ? 0.0f : toDb(pk) - toDb(percentile(ref, 0.5f));
            };
            int bestBase = 0; float bestScore = 0;
            for (int base : { 50, 60 }) {
                const float sc = peakness(base) + 0.5f * peakness(2.0 * base);
                if (sc > bestScore) { bestScore = sc; bestBase = base; }
            }
            if (bestBase > 0 && peakness(bestBase) > 12.0f) {
                D.findings.push_back({ Kind::Hum, (float) bestBase, peakness(bestBase) });
                add({ true, Notch, (float) bestBase, 0, 16.0f, 1, 0, false }, 0);
                if (peakness(2.0 * bestBase) > 12.0f) add({ true, Notch, (float) (2 * bestBase), 0, 22.0f, 1, 0, false }, 1);
            }
        }
    }

    // ---------------------------------------------------------------- hiss / high noise
    bool hiss = false;
    BandProposal lpf;
    if (haveQuiet) {
        // the floor of the pauses compared with the body of the voice
        const float noiseRel = meanIn(Q1, G, 4000, std::min(16000.0f, G.fmax)) - meanIn(A1, G, 200, 2000);
        float cut = 0;
        for (size_t k = 0; k < G.hz.size(); ++k) {
            if (G.hz[k] < 7000) continue;
            if (A1[k] - Q1[k] < 14.0f) { cut = G.hz[k]; break; }
        }
        if (noiseRel > -58.0f || cut > 0) {
            hiss = true;
            const float fc = cut > 0 ? std::clamp(cut * 1.05f, 8000.0f, 18000.0f) : 0.0f;
            D.findings.push_back({ Kind::Hiss, fc, noiseRel + 58.0f });
            // a coupe-haut only helps where the hiss is above the voice itself
            if (cut > 0 && fc < G.fmax * 0.95f) lpf = { true, HighCut, fc, 0, 0.71f, 1, 0, false };
        }
    }

    // ---------------------------------------------------------------- boom (proximity), mud, boxy
    const float lowZoneStart = hpf.on ? std::max(70.0f, hpf.freq * 1.3f) : 70.0f;
    const float boomTop = (isVoice(src) && D.lowestNoteHz > 0) ? std::min(180.0f, 0.85f * D.lowestNoteHz) : 180.0f;
    if (isVoice(src) && boomTop > lowZoneStart * 1.15f) {
        const float boom = meanIn(dev, G, lowZoneStart, boomTop);
        if (boom > 3.5f) {
            D.findings.push_back({ Kind::Boom, 150.0f, boom });
            add({ true, LowShelf, 160.0f, -std::clamp(0.65f * boom - 0.5f, 1.5f, 5.0f), 0.71f, 1, 0, true }, 5);
        }
    }
    // the fundamental of the voice is not mud: the zone starts above the notes sung
    const float mudLo = (isVoice(src) && f0Median > 0) ? std::clamp(1.3f * f0Median, 180.0f, 400.0f) : 180.0f;
    {
        const auto pk = maxIn(dev, G, mudLo, 500);
        const float zm = meanIn(dev, G, mudLo, 500);
        const float x = std::max(pk.v - 1.5f, zm);
        if (x > 2.5f) {
            D.findings.push_back({ Kind::Mud, pk.hz, x });
            add({ true, Bell, pk.hz, -std::clamp(0.75f * x - 0.4f, 1.5f, 6.0f), 1.1f, 1, 0, true }, 3);
        }
    }
    {
        const auto pk = maxIn(dev, G, 500, 1500);
        const float zm = meanIn(dev, G, 500, 1500);
        const float x = std::max(pk.v - 1.5f, zm);
        if (x > 3.0f) {
            D.findings.push_back({ Kind::Boxy, pk.hz, x });
            add({ true, Bell, pk.hz, -std::clamp(0.7f * x - 0.4f, 1.5f, 5.0f), 1.6f, 1, 0, true }, 4);
        }
    }

    // ---------------------------------------------------------------- narrow, steady resonances
    if (nA1 >= 3 && nA2 >= 3) {
        const auto H1 = toGrid(ltasA1, binHz, G), H2 = toGrid(ltasA2, binHz, G);
        Peak best;
        for (size_t k = 4; k + 4 < G.hz.size(); ++k) {
            const float f = G.hz[k];
            if (f < 150 || f > 2000) continue;
            auto nar = [&](const std::vector<float>& S) { return S[k] - 0.5f * (S[k - 4] + S[k + 4]); };
            const float r = std::min(nar(H1), nar(H2));
            const bool localMax = A24[k] >= A24[k - 1] && A24[k] >= A24[k + 1];
            // a harmonic of notes the singer keeps coming back to is music, not a resonance
            bool sung = false;
            for (int h = 1; h <= 12 && ! sung && ! f0All.empty(); ++h) {
                int near = 0;
                for (float f0 : f0All) if (std::fabs(f * (1.0f / (float) h) / f0 - 1.0f) < 0.035f) ++near;
                sung = (float) near > 0.06f * (float) f0All.size();
            }
            if (localMax && ! sung && r > 6.0f && r > best.v) { best.v = r; best.hz = f; }
        }
        bool near = false;
        for (const auto& p : props) if (p.type == Bell && std::fabs(std::log2(p.freq / std::max(best.hz, 1.0f))) < 0.33f) near = true;
        if (best.hz > 0 && ! near) {
            D.findings.push_back({ Kind::Resonance, best.hz, best.v });
            add({ true, Bell, best.hz, -std::clamp(0.6f * best.v, 2.0f, 7.0f), 7.0f, 1, 0.5f, true }, 6);
            D.smoothSuggestion = std::max(D.smoothSuggestion, 0.25f);
        }
    }

    // ---------------------------------------------------------------- harshness / presence
    {
        const auto pk = maxIn(dev, G, 2000, 5000);
        const auto nar6 = [&](size_t k) { return A6[k] - A1[k]; };
        Peak np;
        for (size_t k = 0; k < G.hz.size(); ++k)
            if (G.hz[k] >= 2000 && G.hz[k] <= 5000 && nar6(k) > np.v) { np.v = nar6(k); np.hz = G.hz[k]; }
        if (pk.v > 2.5f || np.v > 3.0f) {
            const bool narrow = np.v > 3.0f && np.v * 0.8f > pk.v - 2.5f;
            const float f = narrow ? np.hz : pk.hz;
            const float x = narrow ? np.v : pk.v;
            D.findings.push_back({ Kind::Harsh, f, x });
            add({ true, Bell, f, -std::clamp(0.8f * x - 0.5f, 2.0f, 6.0f), narrow ? 4.0f : 2.0f, 1, 0.7f, true }, 2);
            if (narrow) D.smoothSuggestion = std::max(D.smoothSuggestion, 0.3f);
        } else {
            const float zm = meanIn(dev, G, 2000, 5000);
            if (zm < -2.5f) {
                D.findings.push_back({ Kind::PresenceLow, 3200.0f, zm });
                add({ true, Bell, 3200.0f, std::clamp(0.6f * -zm - 0.3f, 1.0f, 4.0f), 0.9f, 1, 0, true }, 7);
            }
        }
    }

    // ---------------------------------------------------------------- sibilance
    if (isVoice(src) && nSib >= 2 && nBody >= 4) {
        const double frac = (double) nSib / (double) nA;
        double sibE = 0, bodyE = 0;
        for (int b = bin(4500); b <= bin(std::min(11000.0, 0.45 * sr)); ++b) sibE += ltasSib[(size_t) b];
        for (int b = bin(150); b <= bin(3000); ++b) bodyE += ltasBody[(size_t) b];
        const float rel = toDb(sibE) - toDb(bodyE);
        if (frac > 0.02 && rel > -16.0f) {
            const auto S24s = toGrid(ltasSib, binHz, G);
            const auto S3s = smoothDb(S24s, 4);
            const auto pk = maxIn(S3s, G, 4500, std::min(11000.0f, G.fmax));
            D.findings.push_back({ Kind::Sibilance, pk.hz, rel + 16.0f });
            add({ true, Bell, pk.hz, -std::clamp(0.45f * (rel + 16.0f) + 2.5f, 3.0f, 9.0f), 2.5f, 1, 1.0f, false }, 1);
        }
    }

    // ---------------------------------------------------------------- air
    if (! hiss && G.fmax > 13000) {
        const float zm = meanIn(dev, G, 10000, std::min(16000.0f, G.fmax));
        const bool cleanTop = ! haveQuiet || meanIn(A1, G, 10000, 16000) - meanIn(Q1, G, 10000, 16000) > 20.0f;
        if (zm < -3.0f && cleanTop) {
            D.findings.push_back({ Kind::AirLow, 11000.0f, zm });
            add({ true, HighShelf, 10000.0f, std::clamp(0.5f * -zm, 1.0f, 4.0f), 0.71f, 1, 0, true }, 8);
        }
    }

    // ---------------------------------------------------------------- bands
    std::vector<size_t> order(props.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return prio[a] < prio[b]; });
    if (order.size() > 6) order.resize(6);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return props[a].freq < props[b].freq; });
    D.bands[0] = hpf;
    D.bands[7] = lpf;
    for (size_t i = 0; i < order.size(); ++i) D.bands[i + 1] = props[order[i]];
    if (D.findings.empty() || (D.findings.size() == 1 && D.findings[0].kind == Kind::Rumble && D.findings[0].amount < 3.0f))
        D.findings.push_back({ Kind::Healthy, 0, 0 });
    D.valid = true;
    return D;
}

} // namespace cellal::assist
