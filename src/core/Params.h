// CELLAL — parameter identifiers and layout
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/EqDesign.h"

namespace cellal::params {

inline juce::String bandId(int b, const char* what) { return "b" + juce::String(b + 1) + "_" + what; }

constexpr const char* kCharacter = "character";
constexpr const char* kColour = "colour";
constexpr const char* kMagic = "magic";
constexpr const char* kSmooth = "smooth";
constexpr const char* kUnmask = "unmask";
constexpr const char* kOutput = "output";
constexpr const char* kAutoGain = "autogain";
constexpr const char* kIntensity = "intensity";
constexpr const char* kSource = "source";

struct BandDefault { int type; float freq; bool on; int slope; };
inline BandDefault bandDefault(int b) {
    using namespace cellal::dsp;
    static const BandDefault d[kNumBands] = {
        { LowCut, 80.0f, false, 2 },
        { LowShelf, 120.0f, true, 1 },
        { Bell, 300.0f, true, 1 },
        { Bell, 800.0f, true, 1 },
        { Bell, 2000.0f, true, 1 },
        { Bell, 4500.0f, true, 1 },
        { HighShelf, 10000.0f, true, 1 },
        { HighCut, 18000.0f, false, 1 },
    };
    return d[std::clamp(b, 0, kNumBands - 1)];
}

inline juce::NormalisableRange<float> freqRange() {
    juce::NormalisableRange<float> r(20.0f, 20000.0f,
        [](float s, float e, float t) { return s * std::pow(e / s, t); },
        [](float s, float e, float v) { return std::log(v / s) / std::log(e / s); },
        [](float s, float e, float v) { return std::clamp(v, s, e); });
    return r;
}
inline juce::NormalisableRange<float> qRange() {
    juce::NormalisableRange<float> r(0.1f, 30.0f,
        [](float s, float e, float t) { return s * std::pow(e / s, t); },
        [](float s, float e, float v) { return std::log(v / s) / std::log(e / s); },
        [](float s, float e, float v) { return std::clamp(v, s, e); });
    return r;
}

inline juce::StringArray typeNamesEn() {
    return { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt", "Flat Tilt", "All Pass" };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout() {
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto hz = [](float v, int) { return v >= 1000.0f ? String(v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String(juce::roundToInt(v)) + " Hz"; };
    const auto db = [](float v, int) { return (v > 0.005f ? "+" : "") + String(v, 1) + " dB"; };
    const auto pc = [](float v, int) { return String(juce::roundToInt(v)) + " %"; };
    for (int b = 0; b < dsp::kNumBands; ++b) {
        const auto d = bandDefault(b);
        const String n = "Band " + String(b + 1) + " ";
        auto grp = std::make_unique<AudioProcessorParameterGroup>("band" + String(b + 1), "Band " + String(b + 1), "|");
        grp->addChild(std::make_unique<AudioParameterBool>(ParameterID { bandId(b, "on"), 1 }, n + "On", d.on));
        grp->addChild(std::make_unique<AudioParameterChoice>(ParameterID { bandId(b, "type"), 1 }, n + "Type", typeNamesEn(), d.type));
        grp->addChild(std::make_unique<AudioParameterFloat>(ParameterID { bandId(b, "freq"), 1 }, n + "Freq", freqRange(), d.freq,
            AudioParameterFloatAttributes().withStringFromValueFunction(hz)));
        grp->addChild(std::make_unique<AudioParameterFloat>(ParameterID { bandId(b, "gain"), 1 }, n + "Gain",
            NormalisableRange<float>(-24.0f, 24.0f, 0.05f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(db)));
        grp->addChild(std::make_unique<AudioParameterFloat>(ParameterID { bandId(b, "q"), 1 }, n + "Q", qRange(), 0.71f,
            AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String(v, v < 10.0f ? 2 : 1); })));
        grp->addChild(std::make_unique<AudioParameterChoice>(ParameterID { bandId(b, "slope"), 1 }, n + "Slope",
            StringArray { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, d.slope));
        grp->addChild(std::make_unique<AudioParameterFloat>(ParameterID { bandId(b, "dyn"), 1 }, n + "Dynamic",
            NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(pc)));
        grp->addChild(std::make_unique<AudioParameterChoice>(ParameterID { bandId(b, "place"), 1 }, n + "Stereo",
            StringArray { "Stereo", "Mid", "Side" }, 0));
        layout.add(std::move(grp));
    }
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { kCharacter, 1 }, "Character",
        StringArray { "Modern", "Warm N", "Punch A", "Precision E", "Soft P" }, 0));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { kColour, 1 }, "Colour",
        NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(pc)));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { kMagic, 1 }, "Magic",
        NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(pc)));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { kSmooth, 1 }, "Resonance Smoothing",
        NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(pc)));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { kUnmask, 1 }, "Unmask",
        NormalisableRange<float>(0.0f, 100.0f, 0.5f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(pc)));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { kOutput, 1 }, "Output",
        NormalisableRange<float>(-24.0f, 24.0f, 0.05f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction(db)));
    layout.add(std::make_unique<AudioParameterBool>(ParameterID { kAutoGain, 1 }, "Auto Gain", false));
    layout.add(std::make_unique<AudioParameterFloat>(ParameterID { kIntensity, 1 }, "Assistant Intensity",
        NormalisableRange<float>(0.0f, 100.0f, 1.0f), 70.0f, AudioParameterFloatAttributes().withStringFromValueFunction(pc)));
    layout.add(std::make_unique<AudioParameterChoice>(ParameterID { kSource, 1 }, "Assistant Source",
        StringArray { "Sung Voice", "Rap Voice", "Spoken Voice", "Instrument", "Beat / Mix" }, 0));
    return layout;
}

} // namespace cellal::params
