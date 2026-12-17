// CELLAL — editor. Everything is laid out on a 1120 x 700 design surface, scaled as a whole.
#pragma once
#include "PluginProcessor.h"
#include "../ui/EqDisplay.h"
#include "../ui/Panels.h"
#include "../core/Updater.h"

class CellalContent : public juce::Component {
public:
    static constexpr int kW = 1120, kH = 700;
    explicit CellalContent(CellalProcessor& p);
    void paint(juce::Graphics&) override;
    void resized() override;
    void tick();
    void refreshText();
    std::function<void()> onSizeMenu;
    void checkUpdatesOnOpen();
private:
    void selectBand(int b);
    void refreshUpdate();
    void showUpdateMenu();
    juce::SharedResourcePointer<Updater> updater;
    juce::TextButton updBtn;
    CellalProcessor& proc;
    cellal::ui::EqDisplay display;
    cellal::ui::AssistantPanel assistant;
    cellal::ui::MagicPanel magic;
    std::vector<std::unique_ptr<cellal::ui::BandStrip>> strips;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, aBtn { "A" }, bBtn { "B" }, copyBtn, sizeBtn;
    juce::ComboBox presetBox, langBox, analyserBox;
    std::array<juce::ToggleButton, 5> chips;
    juce::ToggleButton autoGain, zones, ears;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoAtt;
    float inDb = -100, outDb = -100;
    int lastChar = -1;
};

class CellalEditor : public juce::AudioProcessorEditor, private juce::Timer {
public:
    explicit CellalEditor(CellalProcessor&);
    ~CellalEditor() override;
    void paint(juce::Graphics& g) override { g.fillAll(cellal::ui::colours::bg); }
    void resized() override;
private:
    void timerCallback() override;
    void setScale(float s);
    CellalProcessor& proc;
    cellal::ui::LookAndFeel lnf;
    CellalContent content;
    juce::TooltipWindow tooltips { this, 650 };
    juce::ComponentBoundsConstrainer constrainer;
    bool constructed = false;
};
