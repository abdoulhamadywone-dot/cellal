// CELLAL — the plugin itself, end to end: Assistant Perfect (listen -> diagnosis -> EQ applied ->
// intensity -> undo), presets, A/B, state.
#include "../src/plugin/PluginProcessor.h"
#include "../src/core/Params.h"
#include <cstdio>
#include <random>

static int failures = 0;
static void check(bool ok, const juce::String& what) {
    std::printf("  %s %s\n", ok ? "ok:  " : "FAIL:", what.toRawUTF8());
    if (! ok) ++failures;
    std::fflush(stdout);
}

int main() {
    juce::ScopedJuceInitialiser_GUI init;
    std::printf("[processor test]\n");
    CellalProcessor p;
    const double sr = 44100.0;
    const int block = 256;
    p.setRateAndBufferSizeDetails(sr, block);
    p.prepareToPlay(sr, block);
    auto val = [&](const juce::String& id) { return p.apvts.getRawParameterValue(id)->load(); };

    // a muddy, hissy, humming voice
    std::mt19937 rng(4);
    std::normal_distribution<float> nd(0, 1);
    double ph = 0;
    auto voice = [&](juce::AudioBuffer<float>& b, int start) {
        for (int i = 0; i < b.getNumSamples(); ++i) {
            const double t = (start + i) / sr;
            const double f0 = (t - std::floor(t) < 0.5 ? 220.0 : 247.0) * (1.0 + 0.004 * std::sin(2 * juce::MathConstants<double>::pi * 5 * t));
            ph += 2 * juce::MathConstants<double>::pi * f0 / sr;
            float v = 0;
            for (int h = 1; h <= 50; ++h) if (h * f0 < 18000) v += (float) (std::sin(h * ph) / std::pow(h, 0.85));
            v *= std::fmod(t, 1.0) > 0.85 ? 0.0f : 0.05f;
            v += 0.004f * (float) std::sin(2 * juce::MathConstants<double>::pi * 50 * t) + 0.0015f * nd(rng);
            b.setSample(0, i, v);
            b.setSample(1, i, v);
        }
    };
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    int pos = 0;
    p.startAssistant();
    check(p.assistantState() == CellalProcessor::AssistantState::Listening, "assistant starts listening");
    for (int k = 0; k < (int) (12 * sr / block) && p.assistantState() == CellalProcessor::AssistantState::Listening; ++k) {
        voice(buf, pos); pos += block;
        p.processBlock(buf, midi);
        if ((k & 15) == 0) juce::MessageManager::getInstance()->runDispatchLoopUntil(1);
    }
    for (int i = 0; i < 300 && p.assistantState() != CellalProcessor::AssistantState::Done
                     && p.assistantState() != CellalProcessor::AssistantState::NotEnough; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
    check(p.assistantState() == CellalProcessor::AssistantState::Done, "diagnosis done and applied");
    const auto d = p.lastDiagnosis();
    std::printf("  %d findings\n", (int) d.findings.size());
    check(val(cellal::params::bandId(0, "on")) > 0.5f && (int) val(cellal::params::bandId(0, "type")) == cellal::dsp::LowCut,
          "coupe-bas switched on by the assistant (" + juce::String(val(cellal::params::bandId(0, "freq")), 0) + " Hz)");
    bool notch50 = false;
    for (int b = 1; b < 7; ++b)
        if (val(cellal::params::bandId(b, "on")) > 0.5f && (int) val(cellal::params::bandId(b, "type")) == cellal::dsp::Notch
            && std::abs(val(cellal::params::bandId(b, "freq")) - 50.0f) < 1.0f) notch50 = true;
    check(notch50, "50 Hz hum notched");
    check(p.canUndoAssistant(), "the assistant can be undone");

    // intensity re-applies the gains
    float g70 = 0, g35 = 0; int gb = -1;
    for (int b = 1; b < 7; ++b) {
        const int t = (int) val(cellal::params::bandId(b, "type"));
        if (val(cellal::params::bandId(b, "on")) > 0.5f && t == cellal::dsp::Bell && std::abs(val(cellal::params::bandId(b, "gain"))) > 0.5f
            && d.bands[(size_t) b].scalesWithIntensity) { gb = b; g70 = val(cellal::params::bandId(b, "gain")); break; }
    }
    if (gb >= 0) {
        auto* ip = p.apvts.getParameter(cellal::params::kIntensity);
        ip->setValueNotifyingHost(ip->convertTo0to1(35.0f));
        for (int i = 0; i < 20; ++i) juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
        g35 = val(cellal::params::bandId(gb, "gain"));
        check(std::abs(g35 - 0.5f * g70) < 0.2f, "Intensité doses the corrections (" + juce::String(g70, 2) + " -> " + juce::String(g35, 2) + " dB)");
    }
    p.undoAssistant();
    check(val(cellal::params::bandId(0, "on")) < 0.5f && ! p.canUndoAssistant(), "Annuler gives back the EQ as it was");

    // silence: the assistant waits, then reports not enough sound
    p.startAssistant();
    buf.clear();
    for (int k = 0; k < (int) (3 * sr / block); ++k) { buf.clear(); p.processBlock(buf, midi); }
    check(p.assistantState() == CellalProcessor::AssistantState::Listening && ! p.captureHasStarted(), "silence: still waiting for the music");
    p.cancelAssistant();

    // presets and A/B
    p.setCurrentProgram(9);
    check(std::abs(val(cellal::params::bandId(2, "freq")) - 476.0f) < 1.0f, "preset « Caisse claire — résonance 476 Hz »");
    p.selectSlot(1);
    p.setCurrentProgram(0);
    p.selectSlot(0);
    check(std::abs(val(cellal::params::bandId(2, "freq")) - 476.0f) < 1.0f, "A keeps its settings while B is changed");
    p.selectSlot(1);
    check(val(cellal::params::bandId(2, "gain")) == 0.0f, "B comes back as it was left");

    juce::MemoryBlock mb;
    p.getStateInformation(mb);
    CellalProcessor q;
    q.setStateInformation(mb.getData(), (int) mb.getSize());
    check(q.apvts.getRawParameterValue(cellal::params::bandId(2, "gain"))->load() == 0.0f, "state reloads in a new instance");

    std::printf(failures == 0 ? "PROCESSOR TEST PASSED\n" : "PROCESSOR TEST FAILED (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
