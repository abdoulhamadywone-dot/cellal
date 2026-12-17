// CELLAL — the screen: analyser (before / after / side-chain), the EQ curve with one point per band,
// the problem zones detected live, and the resonances being smoothed.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Style.h"
#include "../plugin/PluginProcessor.h"

namespace cellal::ui {

class EqDisplay : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit EqDisplay(CellalProcessor& p);
    void tick();
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    int selected = -1;
    std::function<void(int)> onSelect;
    void select(int b) { selected = b; repaint(); }

private:
    struct Analyser {
        std::vector<float> ring;      // last samples
        int write = 0;
        std::vector<float> shown;     // dB per pixel column (smoothed)
        bool fresh = false;
    };
    void pull(SampleRing& r, Analyser& a);
    void compute(Analyser& a, bool accumulateLtas);
    void buildColumns();
    float xToFreq(float x) const;
    float freqToX(float f) const;
    float dbToY(float db) const;
    float yToDb(float y) const;
    float anToY(float db) const;
    int hitNode(juce::Point<float> p) const;
    juce::Point<float> nodePos(int b) const;
    juce::RangedAudioParameter* param(int b, const char* what) const;
    float pv(int b, const char* what) const;
    void setPv(int b, const char* what, float v);
    void showBandMenu(int b);
    void showScreenMenu();
    float curveDb(const cellal::dsp::EngineParams& p, float f, int which, bool live) const;   // which: 0 main (stereo+mid), 1 side

    CellalProcessor& proc;
    juce::Rectangle<float> plot;
    float dbRange = 18.0f;
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    std::vector<float> window, work;
    Analyser pre, post, sc;
    std::vector<std::pair<int, int>> columnBins;
    double columnsSr = 0;
    std::vector<float> ltas;          // long-term power per column (for the zones)
    std::vector<float> zoneDev;
    std::vector<float> curveMain, curveSide, curveLive;
    bool anySide = false, anyDyn = false;
    int hover = -1, drag = -1;
    bool dragGain = false;
    juce::Point<float> dragStart;
    float startFreq = 1000, startGain = 0;
};

} // namespace cellal::ui
