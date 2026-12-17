// CELLAL — the look shared with KoraVox and YO WELL: brushed graphite plates, screws, Sahel-style
// geometric motifs, warm amber, teal LEDs — and raised, machined 3D knobs in the spirit of Waves
// hardware emulations.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace cellal::ui {

namespace colours {
const juce::Colour bg       { 0xff111315 };
const juce::Colour shell    { 0xff191b1d };
const juce::Colour panel    { 0xff252729 };
const juce::Colour panelHi  { 0xff2c2e30 };
const juce::Colour line     { 0xff444342 };
const juce::Colour border   { 0xff514f49 };
const juce::Colour bevel    { 0xff716d65 };
const juce::Colour text     { 0xfff3eee4 };
const juce::Colour muted    { 0xffb9b2a5 };
const juce::Colour dim      { 0xff817b71 };
const juce::Colour accent   { 0xffe7a64a };   // amber
const juce::Colour accent2  { 0xffbd742f };   // burnt amber
const juce::Colour teal     { 0xff69c8bb };
const juce::Colour red      { 0xffef6860 };
const juce::Colour cream    { 0xfffff0c7 };
// one colour per band, warm to cool like a sunset over the river
inline juce::Colour band(int b) {
    static const juce::Colour c[8] = { juce::Colour(0xffef6860), juce::Colour(0xfff08a4b), juce::Colour(0xffe7a64a), juce::Colour(0xffd9c75a),
                                       juce::Colour(0xff9fcf6a), juce::Colour(0xff69c8bb), juce::Colour(0xff6fa8e0), juce::Colour(0xffb08be0) };
    return c[juce::jlimit(0, 7, b)];
}
} // namespace colours

juce::Font font(float size, bool bold = false);
juce::Font spaced(float size, float kerning, bool bold = false);
const juce::Image& brushedTexture();
void drawScrew(juce::Graphics&, juce::Point<float> c, float r, float angle);
void drawMotifBand(juce::Graphics&, juce::Rectangle<float> r, float alpha);
void drawSwitch(juce::Graphics&, juce::Rectangle<float> track, bool on, bool highlighted);
void drawLed(juce::Graphics&, juce::Point<float> c, float r, juce::Colour col, bool lit);
// a module plate with a title bar (amber accent, engraved title, eyebrow), bevels and screws
void drawPlate(juce::Graphics&, juce::Rectangle<float> r, const juce::String& title, const juce::String& eyebrow,
               int titleH, float screwSeed, bool selected = false);
// a dark glass screen
void drawScreen(juce::Graphics&, juce::Rectangle<float> r);
// the CELLAL brand mark: a heartbeat that turns into an EQ bell (Cellal = santé)
void drawBrandMark(juce::Graphics&, juce::Rectangle<float> r);
// small ear icon for "Écoute"
void drawEar(juce::Graphics&, juce::Rectangle<float> r, juce::Colour c);

class LookAndFeel : public juce::LookAndFeel_V4 {
public:
    LookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
    juce::Font getComboBoxFont(juce::ComboBox& b) override;
    juce::Font getPopupMenuFont() override { return font(14.0f); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return font(12.5f); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawTooltip(juce::Graphics&, const juce::String& text, int width, int height) override;
    juce::Rectangle<int> getTooltipBounds(const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawPopupMenuBackground(juce::Graphics&, int width, int height) override;
};

// renames the items of a combo box and keeps its selection shown
void relabel(juce::ComboBox& box, const juce::StringArray& names);

// knob with its name above and its value below, bound to a parameter
class Knob : public juce::Component {
public:
    enum Size { Big, Small };
    Knob(Size s = Big);
    void attach(juce::AudioProcessorValueTreeState& st, const juce::String& paramId);
    void setName(const juce::String& n) { label.setText(n, juce::dontSendNotification); }
    void setHint(const juce::String& h) { slider.setTooltip(h); label.setTooltip(h); }
    void resized() override;
    juce::Slider slider;
    juce::Label label;
    Size size;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

} // namespace cellal::ui
