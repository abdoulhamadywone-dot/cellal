#include "Panels.h"
#include "../core/Lang.h"
#include "../core/Params.h"

namespace cellal::ui {

using namespace cellal::lang;
using namespace cellal::dsp;

// ============================================================================ band strip
BandStrip::BandStrip(CellalProcessor& p, int band) : proc(p), b(band) {
    auto& st = proc.apvts;
    power.getProperties().set("style", "power");
    addAndMakeVisible(power);
    powerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(st, params::bandId(b, "on"), power);

    for (int i = 0; i < kNumTypes; ++i) type.addItem("-", i + 1);
    for (int i = 0; i < kNumSlopes; ++i) slope.addItem(juce::String(kSlopes[i]) + " dB", i + 1);
    for (int i = 0; i < kNumPlacements; ++i) place.addItem("-", i + 1);
    for (auto* c : { &type, &slope, &place }) addAndMakeVisible(*c);
    typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(st, params::bandId(b, "type"), type);
    slopeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(st, params::bandId(b, "slope"), slope);
    placeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(st, params::bandId(b, "place"), place);

    freq.attach(st, params::bandId(b, "freq"));
    gain.attach(st, params::bandId(b, "gain"));
    q.attach(st, params::bandId(b, "q"));
    dyn.attach(st, params::bandId(b, "dyn"));
    for (auto* k : { &freq, &gain, &q, &dyn }) {
        k->slider.setColour(juce::Slider::rotarySliderFillColourId, colours::band(b));
        addAndMakeVisible(*k);
    }
    listen.getProperties().set("style", "ear");
    listen.getProperties().set("colour", (juce::int64) colours::accent.getARGB());
    listen.setClickingTogglesState(false);
    listen.onClick = [this] { proc.listenBand = proc.listenBand.load() == b ? -1 : b; refreshState(); };
    addAndMakeVisible(listen);
    refreshText();
    refreshState();
}

void BandStrip::refreshText() {
    const juce::String names[] = { tr(T::TBell), tr(T::TLowShelf), tr(T::THighShelf), tr(T::TLowCut), tr(T::THighCut),
                                   tr(T::TNotch), tr(T::TBandPass), tr(T::TTilt), tr(T::TFlatTilt), tr(T::TAllPass) };
    relabel(type, juce::StringArray(names, kNumTypes));
    relabel(place, { tr(T::PStereo), tr(T::PMid), tr(T::PSide) });
    freq.setName(tr(T::Freq));
    gain.setName(tr(T::Gain));
    q.setName(tr(T::Q));
    dyn.setName(tr(T::Dyn));
    freq.setHint(tr(T::FreqHint));
    gain.setHint(tr(T::GainHint));
    q.setHint(tr(T::QHint));
    dyn.setHint(tr(T::DynHint));
    type.setTooltip(tr(T::TypeHint));
    slope.setTooltip(tr(T::SlopeHint));
    place.setTooltip(tr(T::PlaceHint));
    power.setTooltip(tr(T::BandOnHint));
    listen.setButtonText(tr(T::Listen));
    listen.setTooltip(tr(T::ListenHint));
    repaint();
}

void BandStrip::refreshState() {
    const int t = (int) std::lround(proc.apvts.getRawParameterValue(params::bandId(b, "type"))->load());
    const bool on = power.getToggleState();
    if (t != lastType || on != lastOn) {
        lastType = t; lastOn = on;
        gain.setEnabled(typeUsesGain(t));
        slope.setEnabled(typeIsCut(t));
        dyn.setEnabled(typeUsesDyn(t));
        q.setEnabled(t != FlatTilt);
        for (auto* k : { &freq, &gain, &q, &dyn }) k->setAlpha(on ? 1.0f : 0.55f);
        repaint();
    }
    const bool l = proc.listenBand.load() == b;
    if (listen.getToggleState() != l) listen.setToggleState(l, juce::dontSendNotification);
}

void BandStrip::resized() {
    const int w = getWidth();
    power.setBounds(w - 42, 7, 36, 18);
    type.setBounds(8, 32, w - 16, 22);
    const int half = (w - 20) / 2;
    slope.setBounds(8, 58, half, 20);
    place.setBounds(12 + half, 58, w - 20 - half, 20);
    const int kw = (w - 8) / 2;
    freq.setBounds(4, 82, kw, 80);
    gain.setBounds(4 + kw, 82, kw, 80);
    q.setBounds(4, 164, kw, 64);
    dyn.setBounds(4 + kw, 164, kw, 64);
    listen.setBounds(10, 231, w - 20, 20);
}

void BandStrip::paint(juce::Graphics& g) {
    drawPlate(g, getLocalBounds().toFloat(), {}, {}, 0, (float) b * 0.7f, selected);
    const auto col = colours::band(b);
    const bool on = power.getToggleState();
    // number badge
    const juce::Point<float> c(17.0f, 16.0f);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillEllipse(c.x - 9.0f, c.y - 8.0f, 18.0f, 18.0f);
    juce::ColourGradient bg(col.brighter(0.3f), c.x - 4, c.y - 6, col.darker(0.5f), c.x + 8, c.y + 9, true);
    if (! on) bg.multiplyOpacity(0.35f);
    g.setGradientFill(bg);
    g.fillEllipse(c.x - 9.0f, c.y - 9.0f, 18.0f, 18.0f);
    g.setColour(on ? juce::Colour(0xff15120e) : colours::muted);
    g.setFont(font(11.0f, true));
    g.drawText(juce::String(b + 1), juce::Rectangle<float>(c.x - 9, c.y - 9, 18, 18).toNearestInt(), juce::Justification::centred);
    g.setColour(on ? colours::text : colours::dim);
    g.setFont(spaced(10.0f, 0.08f, true));
    g.drawText(tr(T::Band).toUpperCase() + " " + juce::String(b + 1), 31, 6, getWidth() - 78, 20, juce::Justification::centredLeft, true);
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.drawLine(8.0f, 28.0f, (float) getWidth() - 8.0f, 28.0f, 1.0f);
}

void BandStrip::paintOverChildren(juce::Graphics& g) {
    if (! selected) return;
    g.setColour(colours::band(b).withAlpha(0.8f));
    g.fillRoundedRectangle(14.0f, (float) getHeight() - 3.5f, (float) getWidth() - 28.0f, 2.0f, 1.0f);
}

void BandStrip::mouseDown(const juce::MouseEvent&) { if (onSelect) onSelect(b); }

// ============================================================================ Assistant Perfect
AssistantPanel::AssistantPanel(CellalProcessor& p) : proc(p) {
    analyse.getProperties().set("primary", true);
    analyse.getProperties().set("fontSize", 13.0f);
    analyse.onClick = [this] {
        if (proc.assistantState() == CellalProcessor::AssistantState::Listening) proc.cancelAssistant();
        else { proc.startAssistant(); waitTicks = 0; }
        refreshState();
    };
    undo.onClick = [this] { proc.undoAssistant(); refreshState(); };
    for (int i = 0; i < 5; ++i) source.addItem("-", i + 1);
    sourceAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, params::kSource, source);
    intensity.attach(proc.apvts, params::kIntensity);
    for (juce::Component* c : { (juce::Component*) &analyse, (juce::Component*) &undo, (juce::Component*) &source, (juce::Component*) &intensity })
        addAndMakeVisible(c);
    refreshText();
}

void AssistantPanel::refreshText() {
    const juce::String s[] = { tr(T::SrcSung), tr(T::SrcRap), tr(T::SrcSpoken), tr(T::SrcInstrument), tr(T::SrcMix) };
    relabel(source, juce::StringArray(s, 5));
    source.setTooltip(tr(T::Source));
    intensity.setName(tr(T::Intensity));
    intensity.setHint(tr(T::IntensityHint));
    undo.setButtonText(tr(T::UndoAssistant));
    analyse.setTooltip(tr(T::AssistantHint));
    lastSerial = -1;
    lastState = CellalProcessor::AssistantState::Idle;
    refreshState();
    repaint();
}

void AssistantPanel::rebuildFindings() {
    lines.clear();
    const auto d = proc.lastDiagnosis();
    const float scale = juce::jlimit(0.0f, 1.5f, proc.apvts.getRawParameterValue(params::kIntensity)->load() / 70.0f);
    auto gainNear = [&](float f, float fallback) {
        for (const auto& b : d.bands)
            if (b.on && f > 0 && std::abs(std::log2(b.freq / f)) < 0.05f) return b.scalesWithIntensity ? b.gain * scale : b.gain;
        return fallback;
    };
    for (const auto& f : d.findings) {
        using K = assist::Kind;
        const auto fz = hz(f.freq);
        juce::String t;
        juce::Colour c = colours::accent;
        switch (f.kind) {
            case K::Rumble: t = tr(T::FRumble, { { "f", hz(d.bands[0].on ? d.bands[0].freq : f.freq) } }); break;
            case K::Hum: t = tr(T::FHum, { { "f", fz } }); c = colours::red; break;
            case K::Boom: t = tr(T::FBoom); break;
            case K::Mud: t = tr(T::FMud, { { "f", fz }, { "g", db(gainNear(f.freq, -f.amount)) } }); break;
            case K::Boxy: t = tr(T::FBoxy, { { "f", fz }, { "g", db(gainNear(f.freq, -f.amount)) } }); break;
            case K::Resonance: t = tr(T::FResonance, { { "f", fz }, { "g", db(gainNear(f.freq, -f.amount)) } }); c = colours::red; break;
            case K::Harsh: t = tr(T::FHarsh, { { "f", fz }, { "g", db(gainNear(f.freq, -f.amount)) } }); c = colours::red; break;
            case K::Sibilance: t = tr(T::FSibilance, { { "f", fz }, { "g", db(gainNear(f.freq, -f.amount)) } }); c = juce::Colour(0xffef6890); break;
            case K::PresenceLow: t = tr(T::FPresence, { { "f", fz }, { "g", db(gainNear(f.freq, 0)) } }); c = colours::teal; break;
            case K::AirLow: t = tr(T::FAir, { { "f", hz(10000) }, { "g", db(gainNear(10000.0f, 0)) } }); c = colours::teal; break;
            case K::Hiss: t = f.freq > 0 ? tr(T::FHissCut, { { "f", fz } }) : tr(T::FHiss); c = juce::Colour(0xff6fa8e0); break;
            case K::Healthy: t = tr(T::FHealthy); c = juce::Colour(0xff9fcf6a); break;
        }
        lines.push_back({ t, c });
    }
}

void AssistantPanel::refreshState() {
    using S = CellalProcessor::AssistantState;
    const auto st = proc.assistantState();
    analyse.setButtonText(st == S::Listening ? tr(T::Stop) : tr(T::Analyse));
    analyse.setToggleState(st == S::Listening, juce::dontSendNotification);
    undo.setEnabled(proc.canUndoAssistant());
    juce::String s;
    if (st == S::Listening) {
        s = proc.captureHasStarted() ? tr(T::Listening, { { "p", juce::String(juce::roundToInt(proc.assistantProgress() * 100.0f)) } })
                                     : tr(T::WaitPlay);
        if (! proc.captureHasStarted() && ++waitTicks > 30 * 40) { proc.cancelAssistant(); s = tr(T::NotEnough); }
    } else if (st == S::Analysing) {
        s = tr(T::Analysing);
    } else if (st == S::NotEnough) {
        s = tr(T::NotEnough);
    }
    const int serial = proc.diagnosisSerial.load();
    if (serial != lastSerial) {
        lastSerial = serial;
        if (proc.hasDiagnosis()) rebuildFindings(); else lines.clear();
        repaint();
    }
    if (s != status || st != lastState) { status = s; lastState = st; repaint(); }
}

void AssistantPanel::resized() {
    analyse.setBounds(12, 36, 176, 28);
    source.setBounds(196, 38, getWidth() - 208, 24);
    listArea = { 12, 72, getWidth() - 104, getHeight() - 84 };
    intensity.setBounds(getWidth() - 86, 68, 76, 74);
    undo.setBounds(getWidth() - 84, getHeight() - 36, 72, 22);
}

void AssistantPanel::paint(juce::Graphics& g) {
    drawPlate(g, getLocalBounds().toFloat(), tr(T::Assistant), tr(T::AssistantEyebrow), 28, 2.3f);
    auto r = listArea.toFloat();
    g.setColour(juce::Colour(0xff0d0f10));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(juce::Colours::black.withAlpha(0.8f));
    g.drawRoundedRectangle(r, 5.0f, 1.2f);
    g.setColour(juce::Colours::white.withAlpha(0.05f));
    g.drawLine(r.getX() + 5, r.getBottom() + 0.5f, r.getRight() - 5, r.getBottom() + 0.5f, 1.0f);
    auto in = r.reduced(8.0f, 5.0f);
    if (status.isNotEmpty()) {
        g.setColour(colours::accent);
        g.setFont(font(12.0f, true));
        juce::AttributedString as;
        as.append(status, font(12.0f, true), colours::accent);
        juce::TextLayout tl;
        tl.createLayout(as, in.getWidth());
        tl.draw(g, in.removeFromTop(std::min(in.getHeight(), tl.getHeight() + 4)));
        if (proc.assistantState() == CellalProcessor::AssistantState::Listening && proc.captureHasStarted()) {
            const auto bar = in.removeFromTop(6.0f).reduced(0, 1);
            g.setColour(juce::Colour(0xff2a2c2e));
            g.fillRoundedRectangle(bar, 2.0f);
            g.setColour(colours::accent);
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth() * proc.assistantProgress()), 2.0f);
        }
        return;
    }
    if (lines.empty()) {
        juce::AttributedString as;
        as.append(tr(T::AssistantHint), font(10.5f), colours::dim);
        juce::TextLayout tl;
        tl.createLayout(as, in.getWidth());
        tl.draw(g, in);
        return;
    }
    const float lh = juce::jlimit(11.0f, 14.0f, in.getHeight() / (float) lines.size());
    g.setFont(font(lh < 13.0f ? 10.5f : 11.5f));
    for (const auto& l : lines) {
        if (in.getHeight() < lh - 1) break;
        auto row = in.removeFromTop(lh);
        drawLed(g, { row.getX() + 3.0f, row.getCentreY() }, 2.4f, l.col, true);
        g.setColour(colours::text.withAlpha(0.92f));
        g.drawText(l.text, row.withTrimmedLeft(10).toNearestInt(), juce::Justification::centredLeft, true);
    }
}

// ============================================================================ Magic & output
MagicPanel::MagicPanel(CellalProcessor& p) : proc(p) {
    magic.attach(proc.apvts, params::kMagic);
    smooth.attach(proc.apvts, params::kSmooth);
    unmask.attach(proc.apvts, params::kUnmask);
    colour.attach(proc.apvts, params::kColour);
    output.attach(proc.apvts, params::kOutput);
    magic.slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffffd27a));
    unmask.slider.setColour(juce::Slider::rotarySliderFillColourId, colours::teal);
    output.slider.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffd6cfc2));
    for (auto* k : { &magic, &smooth, &unmask, &colour, &output }) addAndMakeVisible(*k);
    refreshText();
}

void MagicPanel::refreshText() {
    magic.setName(tr(T::MagicKnob));
    smooth.setName(tr(T::Smooth));
    unmask.setName(tr(T::Unmask));
    colour.setName(tr(T::Colour));
    output.setName(tr(T::Output));
    magic.setHint(tr(T::MagicHint));
    smooth.setHint(tr(T::SmoothHint));
    unmask.setHint(tr(T::UnmaskHint));
    colour.setHint(tr(T::ColourHint));
    output.setHint(tr(T::OutputHint));
    setTooltip({});
    refreshState();
    repaint();
}

void MagicPanel::refreshState() {
    const bool sc = proc.sidechainActive.load();
    if (sc != scLit || getTooltip().isEmpty()) { scLit = sc; setTooltip(sc ? tr(T::SidechainOn) : tr(T::SidechainOff)); repaint(); }
}

void MagicPanel::resized() {
    const int n = 5, w = (getWidth() - 16) / n;
    juce::Component* ks[] = { &magic, &smooth, &unmask, &colour, &output };
    for (int i = 0; i < n; ++i) ks[i]->setBounds(8 + i * w, 32, w, getHeight() - 40);
}

void MagicPanel::paint(juce::Graphics& g) {
    drawPlate(g, getLocalBounds().toFloat(), tr(T::Magic), {}, 28, 4.1f);
    const float x = (float) getWidth() - 96.0f;
    drawLed(g, { x, 15.0f }, 3.2f, colours::teal, scLit);
    g.setColour(scLit ? colours::muted : colours::dim);
    g.setFont(spaced(9.5f, 0.08f));
    g.drawText(tr(T::Sidechain).toUpperCase(), (int) x + 8, 5, 84, 20, juce::Justification::centredLeft, true);
}

} // namespace cellal::ui
