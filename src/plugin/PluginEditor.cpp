#include "PluginEditor.h"
#include "../core/Lang.h"
#include "../core/Params.h"
#include "../core/Presets.h"

using namespace cellal;
using namespace cellal::ui;
using namespace cellal::lang;

// ============================================================================ content
CellalContent::CellalContent(CellalProcessor& p) : proc(p), display(p), assistant(p), magic(p) {
    addAndMakeVisible(display);
    addAndMakeVisible(assistant);
    addAndMakeVisible(magic);
    for (int b = 0; b < dsp::kNumBands; ++b) {
        auto s = std::make_unique<BandStrip>(proc, b);
        s->onSelect = [this](int i) { selectBand(i); };
        addAndMakeVisible(*s);
        strips.push_back(std::move(s));
    }
    display.onSelect = [this](int i) { selectBand(i); };

    for (int i = 0; i < presets::kCount; ++i) presetBox.addItem("-", i + 1);
    presetBox.onChange = [this] {
        const int i = presetBox.getSelectedId() - 1;
        if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram(i);
    };
    prevBtn.onClick = [this] { proc.setCurrentProgram((proc.getCurrentProgram() + presets::kCount - 1) % presets::kCount); presetBox.setSelectedItemIndex(proc.getCurrentProgram(), juce::dontSendNotification); };
    nextBtn.onClick = [this] { proc.setCurrentProgram((proc.getCurrentProgram() + 1) % presets::kCount); presetBox.setSelectedItemIndex(proc.getCurrentProgram(), juce::dontSendNotification); };
    aBtn.onClick = [this] { proc.selectSlot(0); };
    bBtn.onClick = [this] { proc.selectSlot(1); };
    copyBtn.onClick = [this] { proc.copyToOtherSlot(); };
    sizeBtn.onClick = [this] { if (onSizeMenu) onSizeMenu(); };
    langBox.addItemList(languageNames(), 1);
    langBox.setSelectedId(language() + 1, juce::dontSendNotification);
    langBox.onChange = [this] { if (langBox.getSelectedId() > 0) { setLanguage(langBox.getSelectedId() - 1); refreshText(); } };
    for (int i = 0; i < 3; ++i) analyserBox.addItem("-", i + 1);
    analyserBox.onChange = [this] { if (analyserBox.getSelectedId() > 0) proc.analyserMode = analyserBox.getSelectedId() - 1; };
    for (juce::Component* c : { (juce::Component*) &prevBtn, (juce::Component*) &nextBtn, (juce::Component*) &aBtn, (juce::Component*) &bBtn,
                                (juce::Component*) &copyBtn, (juce::Component*) &sizeBtn, (juce::Component*) &presetBox,
                                (juce::Component*) &langBox, (juce::Component*) &analyserBox })
        addAndMakeVisible(c);
    for (int i = 0; i < 5; ++i) {
        auto& c = chips[(size_t) i];
        c.getProperties().set("style", "chip");
        c.setClickingTogglesState(false);
        c.onClick = [this, i] {
            if (auto* pr = proc.apvts.getParameter(params::kCharacter)) {
                pr->beginChangeGesture();
                pr->setValueNotifyingHost(pr->convertTo0to1((float) i));
                pr->endChangeGesture();
            }
        };
        addAndMakeVisible(c);
    }
    autoGain.getProperties().set("style", "chip");
    autoGain.getProperties().set("colour", (juce::int64) colours::teal.getARGB());
    autoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, params::kAutoGain, autoGain);
    zones.getProperties().set("style", "chip");
    zones.onClick = [this] { proc.showZones = zones.getToggleState(); };
    ears.getProperties().set("style", "ear");
    ears.getProperties().set("colour", (juce::int64) colours::accent.getARGB());
    ears.onClick = [this] { proc.earsMode = ears.getToggleState(); display.repaint(); };
    for (auto* c : { &autoGain, &zones, &ears }) addAndMakeVisible(c);
    updBtn.getProperties().set("fontSize", 10.5f);
    updBtn.onClick = [this] {
        const auto st = updater->getInfo().state;
        if (st == Updater::State::Available || st == Updater::State::Downloaded) updater->downloadAndInstall();
        else showUpdateMenu();
    };
    addAndMakeVisible(updBtn);
    refreshText();
}

void CellalContent::checkUpdatesOnOpen() {
    if (Updater::autoCheckEnabled()) updater->check(false);
}

void CellalContent::refreshUpdate() {
    const auto i = updater->getInfo();
    const auto cur = Updater::currentVersion();
    juce::String text, tip = tr(T::UpdHint);
    bool hl = false;
    switch (i.state) {
        case Updater::State::Checking: text = tr(T::UpdChecking); break;
        case Updater::State::Available: text = tr(T::UpdAvailable, { { "v", i.latestVersion } }); hl = true; break;
        case Updater::State::Downloading: text = tr(T::UpdDownloading, { { "p", juce::String(juce::roundToInt(i.progress * 100.0f)) } }); hl = true; break;
        case Updater::State::Downloaded: text = tr(T::UpdInstall, { { "v", i.latestVersion } }); hl = true; break;
        case Updater::State::UpToDate: text = tr(T::UpdUpToDate, { { "v", cur } }); break;
        case Updater::State::Failed: text = tr(T::UpdOffline, { { "v", cur } }); tip = tr(T::UpdOfflineHint, { { "e", i.error } }); break;
        case Updater::State::Idle: text = "v" + cur; break;
    }
    text = "CELLAL  " + text;
    if (updBtn.getButtonText() != text) updBtn.setButtonText(text);
    if (updBtn.getTooltip() != tip) updBtn.setTooltip(tip);
    if ((bool) updBtn.getProperties()["primary"] != hl) { updBtn.getProperties().set("primary", hl); updBtn.repaint(); }
    if (i.state == Updater::State::Available && isShowing() && updater->claimNotification()) {
        auto notes = i.notes.length() > 600 ? i.notes.substring(0, 600) + "..." : i.notes;
        const auto body = tr(T::DlgBody, { { "v", i.latestVersion }, { "c", cur }, { "n", notes } });
        juce::AlertWindow::showAsync(juce::MessageBoxOptions()
                                         .withIconType(juce::MessageBoxIconType::InfoIcon)
                                         .withTitle(tr(T::DlgTitle))
                                         .withMessage(body)
                                         .withButton(tr(T::DlgInstall))
                                         .withButton(tr(T::DlgLater))
                                         .withAssociatedComponent(this),
                                     [u = updater](int r) { if (r == 1) u->downloadAndInstall(); });
    }
}

void CellalContent::showUpdateMenu() {
    const auto i = updater->getInfo();
    juce::PopupMenu m;
    if (i.state == Updater::State::Available || i.state == Updater::State::Downloaded)
        m.addItem(1, tr(T::MenuInstallUpd, { { "v", i.latestVersion } }));
    m.addItem(2, tr(T::MenuCheckNow), i.state != Updater::State::Checking && i.state != Updater::State::Downloading);
    m.addItem(3, tr(T::MenuAutoCheck), true, Updater::autoCheckEnabled());
    m.addItem(4, tr(T::MenuReleasePage));
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&updBtn), [u = updater](int r) {
        if (r == 1) u->downloadAndInstall();
        else if (r == 2) u->check(true);
        else if (r == 3) { const bool on = ! Updater::autoCheckEnabled(); Updater::setAutoCheckEnabled(on); if (on) u->check(false); }
        else if (r == 4) u->openReleasePage();
    });
}

void CellalContent::refreshText() {
    {
        juce::StringArray pn;
        for (int i = 0; i < presets::kCount; ++i) pn.add(tr((T) ((int) T::P0 + i)));
        relabel(presetBox, pn);
        presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }
    presetBox.setTooltip(tr(T::Preset));
    prevBtn.setTooltip(tr(T::PrevPreset));
    nextBtn.setTooltip(tr(T::NextPreset));
    aBtn.setTooltip(tr(T::ABHint));
    bBtn.setTooltip(tr(T::ABHint));
    copyBtn.setButtonText(juce::String::fromUTF8("A ⇄ B"));
    copyBtn.setTooltip(tr(T::CopyAB));
    sizeBtn.setButtonText(tr(T::Size));
    langBox.setTooltip(tr(T::Language));
    langBox.setSelectedId(language() + 1, juce::dontSendNotification);
    relabel(analyserBox, { tr(T::AnOff), tr(T::AnAfter), tr(T::AnBoth) });
    analyserBox.setSelectedId(juce::jlimit(0, 2, proc.analyserMode) + 1, juce::dontSendNotification);
    const T names[] = { T::ChModern, T::ChWarm, T::ChPunch, T::ChPrecision, T::ChSoft };
    const T hints[] = { T::ChModernHint, T::ChWarmHint, T::ChPunchHint, T::ChPrecisionHint, T::ChSoftHint };
    for (int i = 0; i < 5; ++i) { chips[(size_t) i].setButtonText(tr(names[i])); chips[(size_t) i].setTooltip(tr(hints[i])); }
    autoGain.setButtonText(tr(T::AutoGain));
    autoGain.setTooltip(tr(T::AutoGainHint));
    zones.setButtonText(tr(T::Zones));
    zones.setTooltip(tr(T::ZonesHint));
    ears.setButtonText(tr(T::Ears));
    ears.setTooltip(tr(T::EarsHint));
    display.setTooltip(tr(T::DisplayHint));
    for (auto& s : strips) s->refreshText();
    assistant.refreshText();
    magic.refreshText();
    repaint();
}

void CellalContent::selectBand(int b) {
    display.select(b);
    for (auto& s : strips) {
        const bool sel = s->index() == b;
        if (s->selected != sel) { s->selected = sel; s->repaint(); }
    }
}

void CellalContent::resized() {
    // header
    prevBtn.setBounds(330, 16, 28, 28);
    presetBox.setBounds(362, 16, 250, 28);
    nextBtn.setBounds(616, 16, 28, 28);
    aBtn.setBounds(660, 16, 32, 28);
    bBtn.setBounds(696, 16, 32, 28);
    copyBtn.setBounds(732, 16, 66, 28);
    sizeBtn.setBounds(812, 16, 76, 28);
    langBox.setBounds(896, 16, 110, 28);
    // motif bar
    int x = 104;
    for (auto& c : chips) { c.setBounds(x, 66, 94, 24); x += 98; }
    analyserBox.setBounds(kW - 12 - 160, 66, 160, 24);
    ears.setBounds(analyserBox.getX() - 6 - 98, 66, 98, 24);
    zones.setBounds(ears.getX() - 6 - 86, 66, 86, 24);
    autoGain.setBounds(zones.getX() - 6 - 108, 66, 108, 24);
    // main
    display.setBounds(12, 104, 762, 300);
    assistant.setBounds(784, 104, 324, 184);
    magic.setBounds(784, 294, 324, 110);
    updBtn.setBounds(10, 679, 230, 18);
    const float sw = (float) (kW - 24 - 7 * 6) / 8.0f;
    for (int b = 0; b < (int) strips.size(); ++b)
        strips[(size_t) b]->setBounds(juce::roundToInt(12.0f + (float) b * (sw + 6.0f)), 414, juce::roundToInt(sw), 258);
}

void CellalContent::paint(juce::Graphics& g) {
    const float W = (float) kW, H = (float) kH;
    juce::ColourGradient bg(juce::Colour(0xff292b2c), 0, 0, juce::Colour(0xff242526), W, H, false);
    bg.addColour(0.48, juce::Colour(0xff17191a));
    g.setGradientFill(bg);
    g.fillAll();

    // ---- header plate
    const float hh = 60.0f;
    juce::ColourGradient hg(juce::Colour(0xff3a3b3b), 0, 0, juce::Colour(0xff202223), 0, hh, false);
    hg.addColour(0.24, juce::Colour(0xff2b2d2e));
    g.setGradientFill(hg);
    g.fillRect(0.0f, 0.0f, W, hh);
    g.setTiledImageFill(brushedTexture(), 0, 0, 1.0f);
    g.fillRect(0.0f, 0.0f, W, hh);
    g.setColour(juce::Colour(0xff777168).withAlpha(0.8f));
    g.drawHorizontalLine(0, 0, W);
    g.setColour(juce::Colour(0xff57534b));
    g.drawHorizontalLine((int) hh - 1, 0, W);
    drawScrew(g, { 9.0f, 9.0f }, 3.0f, 0.6f);
    drawScrew(g, { 9.0f, hh - 9.0f }, 3.0f, 2.1f);
    drawScrew(g, { W - 9.0f, 9.0f }, 3.0f, 1.2f);
    drawScrew(g, { W - 9.0f, hh - 9.0f }, 3.0f, 0.2f);

    // logo: CELLAL + the heartbeat that becomes an EQ bell
    const auto lf = font(26.0f, true).withExtraKerningFactor(0.04f);
    const float lw = juce::GlyphArrangement::getStringWidth(lf, "CELLAL");
    g.setFont(lf);
    g.setColour(juce::Colours::black.withAlpha(0.7f));
    g.drawText("CELLAL", 25, 5, (int) lw + 8, 30, juce::Justification::centredLeft);
    juce::ColourGradient lg(juce::Colour(0xfffaf5ea), 0, 8, juce::Colour(0xffd9cdb6), 0, 32, false);
    g.setGradientFill(lg);
    g.drawText("CELLAL", 24, 4, (int) lw + 8, 30, juce::Justification::centredLeft);
    drawBrandMark(g, { 24.0f + lw + 10.0f, 7.0f, 74.0f, 26.0f });
    g.setColour(juce::Colour(0xffc2b9a8));
    g.setFont(spaced(9.0f, 0.13f));
    g.drawText(tr(T::Subtitle), 25, 33, 300, 12, juce::Justification::centredLeft);
    g.setFont(font(9.5f));
    const float mbw = juce::GlyphArrangement::getStringWidth(font(9.5f), "Made By ");
    g.setColour(juce::Colour(0xff8e8a80));
    g.drawText("Made By ", 25, 45, 60, 12, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffd6b580));
    g.setFont(font(9.5f, true));
    g.drawText("Diagnostic Music (Khus)", 25 + (int) mbw, 45, 200, 12, juce::Justification::centredLeft);

    // IN / OUT meters
    auto meter = [&](float y, const juce::String& cap, float dbv) {
        const float x0 = 1046.0f, w = 60.0f;
        g.setColour(colours::dim);
        g.setFont(spaced(8.5f, 0.1f));
        g.drawText(cap, 1016, (int) y - 5, 28, 10, juce::Justification::centredLeft);
        g.setColour(juce::Colour(0xff111213));
        g.fillRoundedRectangle(x0, y - 3.5f, w, 7.0f, 3.0f);
        const float t = juce::jlimit(0.0f, 1.0f, (dbv + 60.0f) / 60.0f);
        juce::ColourGradient mg(colours::teal, x0, 0, juce::Colour(0xffa8e5b6), x0 + w, 0, false);
        mg.addColour(0.9, colours::accent);
        mg.addColour(0.98, colours::red);
        g.setGradientFill(mg);
        g.fillRoundedRectangle(x0, y - 3.5f, w * t, 7.0f, 3.0f);
    };
    meter(22.0f, "IN", inDb);
    meter(38.0f, "OUT", outDb);

    // ---- motif bar
    const float by = hh, bh = 36.0f;
    g.setColour(juce::Colour(0xff151718));
    g.fillRect(0.0f, by, W, bh);
    drawMotifBand(g, { 0.0f, by + 3.0f, W, bh - 6.0f }, 0.20f);
    g.setColour(juce::Colour(0xf0151718));
    g.fillRoundedRectangle(chips[0].getBounds().getUnion(chips[4].getBounds()).withLeft(10).expanded(6, 3).toFloat(), 6.0f);
    g.fillRoundedRectangle(autoGain.getBounds().getUnion(analyserBox.getBounds()).expanded(6, 3).toFloat(), 6.0f);
    g.setColour(colours::muted);
    g.setFont(spaced(10.0f, 0.12f, true));
    g.drawText(tr(T::Character), 16, (int) by, 84, (int) bh, juce::Justification::centredLeft, true);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawHorizontalLine((int) (by + bh) - 1, 0, W);

    // ---- footer
    const int fy = 676;
    g.setColour(juce::Colour(0xff151718));
    g.fillRect(0, fy, kW, kH - fy);
    g.setColour(juce::Colour(0xff57534b));
    g.drawHorizontalLine(fy, 0, W);
    g.setFont(font(10.5f));
    g.setColour(colours::muted);
    g.setColour(colours::dim);
    g.setFont(font(10.0f));
    g.drawText(tr(T::DisplayHint), 280, fy, 620, kH - fy, juce::Justification::centred, true);
    const double sr = proc.currentSampleRate();
    juce::String right = juce::String(sr / 1000.0, std::abs(sr - std::floor(sr / 1000.0) * 1000.0) < 1.0 ? 0 : 1) + " kHz  " + juce::String::fromUTF8("·") + "  " + tr(T::Latency);
    g.setColour(colours::muted);
    g.drawText(right, kW - 230, fy, 216, kH - fy, juce::Justification::centredRight, true);
}

void CellalContent::tick() {
    display.tick();
    refreshUpdate();
    assistant.refreshState();
    magic.refreshState();
    for (auto& s : strips) s->refreshState();
    const int ch = (int) std::lround(proc.apvts.getRawParameterValue(params::kCharacter)->load());
    if (ch != lastChar) {
        lastChar = ch;
        for (int i = 0; i < 5; ++i) chips[(size_t) i].setToggleState(i == ch, juce::dontSendNotification);
    }
    if (zones.getToggleState() != proc.showZones) zones.setToggleState(proc.showZones, juce::dontSendNotification);
    if (ears.getToggleState() != proc.earsMode) ears.setToggleState(proc.earsMode, juce::dontSendNotification);
    if (analyserBox.getSelectedId() != proc.analyserMode + 1) analyserBox.setSelectedId(proc.analyserMode + 1, juce::dontSendNotification);
    aBtn.setToggleState(proc.abSlot() == 0, juce::dontSendNotification);
    bBtn.setToggleState(proc.abSlot() == 1, juce::dontSendNotification);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId(proc.getCurrentProgram() + 1, juce::dontSendNotification);
    // meters with a gentle fall
    const float ip = proc.inPeak.exchange(0.0f), op = proc.outPeak.exchange(0.0f);
    const float idb = 20.0f * std::log10(ip + 1e-9f), odb = 20.0f * std::log10(op + 1e-9f);
    const float ni = std::max(idb, inDb - 1.2f), no = std::max(odb, outDb - 1.2f);
    if (std::abs(ni - inDb) > 0.05f || std::abs(no - outDb) > 0.05f) {
        inDb = ni; outDb = no;
        repaint(1010, 10, 100, 40);
    }
}

// ============================================================================ editor
CellalEditor::CellalEditor(CellalProcessor& p) : AudioProcessorEditor(p), proc(p), content(p) {
    lang::loadSavedLanguage();
    setLookAndFeel(&lnf);
    juce::LookAndFeel::setDefaultLookAndFeel(&lnf);
    content.refreshText();
    addAndMakeVisible(content);
    content.setBounds(0, 0, CellalContent::kW, CellalContent::kH);
    content.onSizeMenu = [this] {
        juce::PopupMenu m;
        const float sizes[] = { 0.70f, 0.85f, 1.0f, 1.2f };
        const lang::T names[] = { lang::T::Size70, lang::T::Size85, lang::T::Size100, lang::T::Size120 };
        for (int i = 0; i < 4; ++i) m.addItem(i + 1, lang::tr(names[i]), true, std::abs(proc.uiScale - sizes[i]) < 0.01f);
        m.showMenuAsync(juce::PopupMenu::Options(), [this, sizes](int r) { if (r > 0) setScale(sizes[r - 1]); });
    };
    const float s = juce::jlimit(0.6f, 1.4f, proc.uiScale);
    constrainer.setFixedAspectRatio((double) CellalContent::kW / CellalContent::kH);
    constrainer.setSizeLimits((int) (CellalContent::kW * 0.6f), (int) (CellalContent::kH * 0.6f),
                              (int) (CellalContent::kW * 1.4f), (int) (CellalContent::kH * 1.4f));
    setConstrainer(&constrainer);
    setResizable(true, true);
    setSize(juce::roundToInt(CellalContent::kW * s), juce::roundToInt(CellalContent::kH * s));
    constructed = true;
    resized();
    content.checkUpdatesOnOpen();
    startTimerHz(30);
}

CellalEditor::~CellalEditor() {
    stopTimer();
    juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

void CellalEditor::setScale(float s) {
    proc.uiScale = s;
    setSize(juce::roundToInt(CellalContent::kW * s), juce::roundToInt(CellalContent::kH * s));
}

void CellalEditor::resized() {
    const float s = (float) getWidth() / (float) CellalContent::kW;
    content.setTransform(juce::AffineTransform::scale(s));
    if (constructed) proc.uiScale = s;
}

void CellalEditor::timerCallback() { content.tick(); }
