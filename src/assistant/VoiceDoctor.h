// CELLAL — Assistant Perfect: listens to a few seconds of the track and writes the diagnosis, then the
// EQ that treats it, following the three missions of an EQ explained in the video:
//   hygiène   : rumble, hum (50/60 Hz), mud, boxiness, ringing resonances, harshness, sibilance, hiss
//   hiérarchie: a coupe-bas that keeps the body of the voice (set from the lowest notes sung)
//   esthétique: missing presence or air, added gently and only when nothing harsh is there
// Broad, gentle moves for balance; narrow, dynamic cuts only for real problems.
#pragma once
#include <array>
#include <functional>
#include <vector>

namespace cellal::assist {

enum class Source { Sung = 0, Rap, Spoken, Instrument, Mix, kCount };

enum class Kind { Rumble = 0, Hum, Boom, Mud, Boxy, Resonance, Harsh, Sibilance, PresenceLow, AirLow, Hiss, Healthy };

struct Finding {
    Kind kind;
    float freq = 0;      // Hz
    float amount = 0;    // dB of excess / deficit measured
};

struct BandProposal {
    bool on = false;
    int type = 0;        // dsp::BandType
    float freq = 1000, gain = 0, q = 0.71f;
    int slope = 1;
    float dyn = 0;
    bool scalesWithIntensity = true;   // gains follow the Intensité knob; hygiene cuts do not
};

struct Diagnosis {
    bool valid = false;
    bool notEnough = false;
    std::vector<Finding> findings;
    std::array<BandProposal, 8> bands {};
    float smoothSuggestion = 0.0f;   // Lissage 0..1
    float lowestNoteHz = 0.0f;
};

// Long-term reference curve (relative dB) a balanced recording of this source follows.
float targetDb(float hz, Source src);

// zone limits used by the diagnosis and by the live display
struct Zone { Kind kind; float lo, hi; };
const std::vector<Zone>& zones();

// Live deviation of each zone (dB, + = too much, - = missing) from a smoothed spectrum (dB per Hz).
std::vector<float> zoneDeviations(const std::function<float(float)>& spectrumDb, Source src);

// The full diagnosis (runs off the audio thread; a few hundred ms for 10 s of audio).
Diagnosis analyse(const float* mono, int numSamples, double sampleRate, Source src);

} // namespace cellal::assist
