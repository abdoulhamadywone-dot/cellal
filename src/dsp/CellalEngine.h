// CELLAL — the complete audio engine (zero latency).
//   input -> [8-band EQ: Stereo / Mid / Side, static or dynamic] -> Lissage + Démasquage
//         -> Magie -> Couleur (character) -> Gain auto -> Sortie
// A band that is switched, changes type, slope or placement fades out and back in (20 ms), and
// every frequency, gain and Q glides, so moving anything never clicks.
#pragma once
#include "ColourMagic.h"
#include "ResonanceBank.h"
#include <atomic>

namespace cellal::dsp {

struct EngineParams {
    std::array<BandSettings, kNumBands> bands {};
    int character = Modern;
    float colour = 0.0f;    // 0..1
    float magic = 0.0f;     // 0..1
    float smooth = 0.0f;    // 0..1 Lissage
    float unmask = 0.0f;    // 0..1 Démasquage
    float outputDb = 0.0f;
    bool autoGain = false;
    int listenBand = -1;    // band soloed by "Écoute", -1 = none
};

class CellalEngine {
public:
    void prepare(double sampleRate, int maxBlock);
    void reset();
    // io: 1 or 2 channels processed in place. sc: side-chain (mono mix) or nullptr.
    void process(float* const* io, int numCh, int n, const float* sc, const EngineParams& p);

    // telemetry for the screen (written by the audio thread, read by the UI)
    float bandGainNow(int b) const { return bandGainShown[(size_t) b].load(std::memory_order_relaxed); }
    float bandActivity(int b) const { return bandAct[(size_t) b].load(std::memory_order_relaxed); }
    float bankCutDb(int k) const { return bankCut[(size_t) k].load(std::memory_order_relaxed); }
    float autoGainDb() const { return autoShown.load(std::memory_order_relaxed); }
    double getSampleRate() const { return sr; }

private:
    static constexpr int kUpd = 16;
    struct Band {
        BandSettings cur;                 // what is running now (type / slope / place)
        float f = 1000, g = 0, q = 0.71f;  // glided values
        float mix = 0, mixTarget = 0;
        bool running = false;
        BandDesign design;
        float lf = -1, lg = -1e9f, lq = -1; int lc = -1;
        std::array<std::array<SvfState, BandDesign::kMaxStages>, 2> st {};
        // dynamics
        SvfCoeffs detC; std::array<SvfState, 2> det {};
        float envFast = 0, refDb = 0, dynDb = 0, act = 0;
        bool refInit = false;
        float ldf = -1, ldq = -1;
    };

    void updateBand(int b, const BandSettings& want, int character);

    double sr = 48000.0;
    float srf = 48000.0f;
    std::array<Band, kNumBands> bands {};
    ResonanceBank bank;
    MagicStage magic;
    ColourStage colour;
    // auto gain / output
    float inP = 0, outP = 0, aLevel = 0, autoDb = 0, autoG = 1, autoStep = 0, outG = 1, outStep = 0;
    float aSmoothUp = 0, aDynAtk = 0, aDynRel = 0, aFast = 0, aRefRise = 0, aRefFall = 0, aGlide = 0;
    float envBroad[2] = { 0, 0 };
    int character = Modern;
    // listen
    std::array<SvfState, 2> listenSt {};
    SvfCoeffs listenC;
    float listenMix = 0;
    int listenBandNow = -1;
    float mixStep = 0.001f;

    std::array<std::atomic<float>, kNumBands> bandGainShown {};
    std::array<std::atomic<float>, kNumBands> bandAct {};
    std::array<std::atomic<float>, ResonanceBank::kBands> bankCut {};
    std::atomic<float> autoShown { 0.0f };
};

} // namespace cellal::dsp
