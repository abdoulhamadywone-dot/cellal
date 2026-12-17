// CELLAL — band strips, Assistant Perfect, Magic & output
#pragma once
#include "Style.h"
#include "../plugin/PluginProcessor.h"

namespace cellal::ui {

class BandStrip : public juce::Component {
public:
    BandStrip(CellalProcessor& p, int band);
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void refreshText();
    void refreshState();
    std::function<void(int)> onSelect;
    bool selected = false;
    int index() const { return b; }
private:
    CellalProcessor& proc;
    int b;
    juce::ToggleButton power;
    juce::ComboBox type, slope, place;
    Knob freq { Knob::Big }, gain { Knob::Big }, q { Knob::Small }, dyn { Knob::Small };
    juce::ToggleButton listen;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> powerAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, slopeAtt, placeAtt;
    int lastType = -1;
    bool lastOn = true;
};

class AssistantPanel : public juce::Component {
public:
    explicit AssistantPanel(CellalProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refreshText();
    void refreshState();
private:
    void rebuildFindings();
    CellalProcessor& proc;
    juce::TextButton analyse, undo;
    juce::ComboBox source;
    Knob intensity { Knob::Small };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sourceAtt;
    struct Line { juce::String text; juce::Colour col; };
    std::vector<Line> lines;
    juce::String status;
    int lastSerial = -1;
    CellalProcessor::AssistantState lastState = CellalProcessor::AssistantState::Idle;
    juce::Rectangle<int> listArea;
    int waitTicks = 0;
};

class MagicPanel : public juce::Component, public juce::SettableTooltipClient {
public:
    explicit MagicPanel(CellalProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void refreshText();
    void refreshState();
private:
    CellalProcessor& proc;
    Knob magic { Knob::Small }, smooth { Knob::Small }, unmask { Knob::Small }, colour { Knob::Small }, output { Knob::Small };
    bool scLit = false;
};

} // namespace cellal::ui
