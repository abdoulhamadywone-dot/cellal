#include "EqDisplay.h"
#include "../core/Lang.h"
#include "../core/Params.h"

namespace cellal::ui {

using namespace cellal::lang;
using namespace cellal::dsp;

namespace {
constexpr float kFMin = 20.0f, kFMax = 20000.0f;
constexpr float kAnTop = 6.0f, kAnBottom = -84.0f;
}

EqDisplay::EqDisplay(CellalProcessor& p) : proc(p) {
    setOpaque(true);
    window.resize((size_t) fftSize);
    for (int i = 0; i < fftSize; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos(2.0f * juce::MathConstants<float>::pi * (float) i / (float) (fftSize - 1));
    work.resize((size_t) fftSize * 2);
    for (auto* a : { &pre, &post, &sc }) a->ring.assign((size_t) fftSize * 2, 0.0f);
    setTooltip(tr(T::DisplayHint));
}

void EqDisplay::resized() {
    auto r = getLocalBounds().toFloat().reduced(6.0f);
    plot = r.withTrimmedLeft(28.0f).withTrimmedBottom(16.0f).withTrimmedTop(4.0f).withTrimmedRight(6.0f);
    columnsSr = 0;
    buildColumns();
}

float EqDisplay::freqToX(float f) const { return plot.getX() + plot.getWidth() * std::log(f / kFMin) / std::log(kFMax / kFMin); }
float EqDisplay::xToFreq(float x) const { return kFMin * std::pow(kFMax / kFMin, juce::jlimit(0.0f, 1.0f, (x - plot.getX()) / plot.getWidth())); }
float EqDisplay::dbToY(float db) const { return plot.getCentreY() - db / dbRange * plot.getHeight() * 0.5f * 0.92f; }
float EqDisplay::yToDb(float y) const { return (plot.getCentreY() - y) / (plot.getHeight() * 0.5f * 0.92f) * dbRange; }
float EqDisplay::anToY(float db) const { return plot.getBottom() - (db - kAnBottom) / (kAnTop - kAnBottom) * plot.getHeight(); }

void EqDisplay::buildColumns() {
    const double sr = proc.currentSampleRate() > 0 ? proc.currentSampleRate() : 48000.0;
    const int cols = juce::jmax(1, (int) plot.getWidth());
    if (std::abs(columnsSr - sr) < 0.5 && (int) columnBins.size() == cols) return;
    columnsSr = sr;
    columnBins.assign((size_t) cols, { 1, 1 });
    const double binHz = sr / fftSize;
    for (int c = 0; c < cols; ++c) {
        const double f0 = xToFreq(plot.getX() + (float) c), f1 = xToFreq(plot.getX() + (float) c + 1.0f);
        const int b0 = juce::jlimit(1, fftSize / 2 - 1, (int) std::floor(f0 / binHz));
        const int b1 = juce::jlimit(b0, fftSize / 2 - 1, (int) std::ceil(f1 / binHz));
        columnBins[(size_t) c] = { b0, b1 };
    }
    for (auto* a : { &pre, &post, &sc }) a->shown.assign((size_t) cols, kAnBottom);
    ltas.assign((size_t) cols, 1e-12f);
    curveMain.assign((size_t) cols, 0.0f);
    curveSide.assign((size_t) cols, 0.0f);
    curveLive.assign((size_t) cols, 0.0f);
}

void EqDisplay::pull(SampleRing& r, Analyser& a) {
    float tmp[2048];
    a.fresh = false;
    for (;;) {
        const int n = r.pull(tmp, 2048);
        if (n <= 0) break;
        a.fresh = true;
        for (int i = 0; i < n; ++i) {
            a.ring[(size_t) a.write] = tmp[i];
            a.write = (a.write + 1) % (int) a.ring.size();
        }
    }
}

void EqDisplay::compute(Analyser& a, bool accumulateLtas) {
    const int N = fftSize, R = (int) a.ring.size();
    double e = 0;
    for (int i = 0; i < N; ++i) {
        const float v = a.ring[(size_t) ((a.write - N + i + R) % R)];
        e += (double) v * v;
        work[(size_t) i] = v * window[(size_t) i];
    }
    std::fill(work.begin() + N, work.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform(work.data(), true);
    const float norm = 2.0f / ((float) N * 0.5f);
    const bool loud = 10.0 * std::log10(e / N + 1e-20) > -55.0;
    const double sr = columnsSr > 0 ? columnsSr : 48000.0;
    for (size_t c = 0; c < columnBins.size(); ++c) {
        const auto [b0, b1] = columnBins[c];
        float m = 0;
        double pw = 0;
        for (int b = b0; b <= b1; ++b) { const float v = work[(size_t) b] * norm; m = std::max(m, v); pw += (double) v * v; }
        pw /= (double) (b1 - b0 + 1);
        const float f = xToFreq(plot.getX() + (float) c + 0.5f);
        // +4.5 dB per octave around 1 kHz: a balanced mix looks roughly flat
        float db = 20.0f * std::log10(m + 1e-9f) + 4.5f * std::log2(f / 1000.0f);
        if (f > 0.5 * sr) db = kAnBottom;
        float& s = a.shown[c];
        s = db > s ? db : std::max(db, s - 1.6f);
        if (accumulateLtas && loud) ltas[c] = 0.97f * ltas[c] + 0.03f * (float) pw;
    }
}

float EqDisplay::curveDb(const EngineParams& p, float f, int which, bool live) const {
    const double sr = columnsSr > 0 ? columnsSr : 48000.0;
    std::complex<double> h(1.0, 0.0);
    for (int b = 0; b < kNumBands; ++b) {
        const auto& s = p.bands[(size_t) b];
        if (! s.on) continue;
        if (which == 0 && s.place == Side) continue;
        if (which == 1 && s.place == Mid) continue;
        const float g = live && typeUsesGain(s.type) ? proc.getEngine().bandGainNow(b) : s.gain;
        BandDesign d;
        designBand(d, s, g, p.character, sr);
        h *= bandResponse(d, f, sr);
    }
    return (float) (20.0 * std::log10(std::abs(h) + 1e-12));
}

void EqDisplay::tick() {
    buildColumns();
    pull(proc.preRing, pre);
    pull(proc.postRing, post);
    pull(proc.scRing, sc);
    if (pre.fresh) compute(pre, true);
    if (post.fresh) compute(post, false);
    if (sc.fresh) compute(sc, false);
    const auto p = proc.currentParams();
    anySide = anyDyn = false;
    for (const auto& b : p.bands) {
        if (b.on && b.place == Side) anySide = true;
        if (b.on && b.dyn > 0.001f && typeUsesDyn(b.type)) anyDyn = true;
    }
    for (size_t c = 0; c < curveMain.size(); ++c) {
        const float f = xToFreq(plot.getX() + (float) c + 0.5f);
        curveMain[c] = curveDb(p, f, 0, false);
        if (anySide) curveSide[c] = curveDb(p, f, 1, false);
        if (anyDyn) curveLive[c] = curveDb(p, f, 0, true);
    }
    // live problem zones from the long-term spectrum
    if (proc.showZones && ! ltas.empty()) {
        const auto src = (assist::Source) juce::jlimit(0, 4, (int) std::lround(proc.apvts.getRawParameterValue(params::kSource)->load()));
        float total = 0;
        for (float v : ltas) total = std::max(total, v);
        if (total > 1e-9f) {
            zoneDev = assist::zoneDeviations([this](float f) {
                const int c = juce::jlimit(0, (int) ltas.size() - 1, (int) (freqToX(f) - plot.getX()));
                return 10.0f * std::log10(ltas[(size_t) c] + 1e-14f);
            }, src);
        } else {
            zoneDev.clear();
        }
    }
    repaint();
}

juce::RangedAudioParameter* EqDisplay::param(int b, const char* what) const { return proc.apvts.getParameter(params::bandId(b, what)); }
float EqDisplay::pv(int b, const char* what) const { return proc.apvts.getRawParameterValue(params::bandId(b, what))->load(); }
void EqDisplay::setPv(int b, const char* what, float v) {
    if (auto* p = param(b, what)) p->setValueNotifyingHost(p->convertTo0to1(v));
}

juce::Point<float> EqDisplay::nodePos(int b) const {
    const int type = (int) std::lround(pv(b, "type"));
    const float f = pv(b, "freq");
    const float g = typeUsesGain(type) ? (type == FlatTilt ? 0.0f : pv(b, "gain")) : 0.0f;
    return { freqToX(f), dbToY(juce::jlimit(-dbRange, dbRange, type == Tilt ? 0.5f * g : g)) };
}

int EqDisplay::hitNode(juce::Point<float> p) const {
    int best = -1;
    float bd = 11.0f;
    for (int b = 0; b < kNumBands; ++b) {
        const float d = nodePos(b).getDistanceFrom(p);
        const bool on = pv(b, "on") > 0.5f;
        if (d < bd || (best >= 0 && d <= bd + 0.01f && on)) { bd = d; best = b; }
    }
    return best;
}

void EqDisplay::paint(juce::Graphics& g) {
    g.fillAll(colours::bg);
    drawScreen(g, getLocalBounds().toFloat());
    const auto p = proc.currentParams();

    // ---- grid
    g.setFont(font(10.0f));
    for (float f : { 30.f, 40.f, 60.f, 70.f, 80.f, 90.f, 300.f, 400.f, 600.f, 700.f, 800.f, 900.f, 3000.f, 4000.f, 6000.f, 7000.f, 8000.f, 9000.f }) {
        g.setColour(juce::Colours::white.withAlpha(0.03f));
        g.drawVerticalLine((int) freqToX(f), plot.getY(), plot.getBottom());
    }
    for (float f : { 20.f, 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f, 20000.f }) {
        const float x = freqToX(f);
        g.setColour(juce::Colours::white.withAlpha(0.07f));
        g.drawVerticalLine((int) x, plot.getY(), plot.getBottom());
        g.setColour(colours::dim);
        const juce::String t = f >= 1000 ? juce::String((int) (f / 1000)) + "k" : juce::String((int) f);
        g.drawText(t, (int) x - 16, (int) plot.getBottom() + 2, 32, 12, juce::Justification::centred);
    }
    const float step = dbRange > 20 ? 10.0f : dbRange > 10 ? 6.0f : 3.0f;
    for (float d = -dbRange; d <= dbRange + 0.01f; d += step) {
        const float y = dbToY(d);
        g.setColour(juce::Colours::white.withAlpha(std::abs(d) < 0.01f ? 0.16f : 0.06f));
        g.drawHorizontalLine((int) y, plot.getX(), plot.getRight());
        g.setColour(colours::dim);
        g.drawText((d > 0 ? "+" : "") + juce::String((int) d), (int) plot.getX() - 28, (int) y - 6, 24, 12, juce::Justification::centredRight);
    }

    if (proc.earsMode) {
        g.setColour(juce::Colours::black.withAlpha(0.55f));
        g.fillRect(plot);
        drawEar(g, plot.withSizeKeepingCentre(60, 70).translated(0, -18), colours::accent.withAlpha(0.8f));
        g.setColour(colours::muted);
        g.setFont(font(15.0f));
        g.drawText(tr(T::EarsScreen), plot.withTrimmedTop(plot.getHeight() * 0.5f + 30).toNearestInt(), juce::Justification::centredTop);
        return;
    }

    g.saveState();
    g.reduceClipRegion(plot.toNearestInt());
    // ---- analyser
    auto spectrumPath = [&](const Analyser& a, bool closed) {
        juce::Path path;
        const size_t n = a.shown.size();
        if (n == 0) return path;
        path.startNewSubPath(plot.getX(), closed ? plot.getBottom() : anToY(a.shown[0]));
        for (size_t c = 0; c < n; c += 2) {
            const float v = (c + 1 < n) ? 0.5f * (a.shown[c] + a.shown[c + 1]) : a.shown[c];
            path.lineTo(plot.getX() + (float) c, juce::jlimit(plot.getY(), plot.getBottom(), anToY(v)));
        }
        if (closed) { path.lineTo(plot.getRight(), plot.getBottom()); path.closeSubPath(); }
        return path;
    };
    if (proc.analyserMode >= 2) {
        auto pp = spectrumPath(pre, true);
        g.setColour(juce::Colour(0xff8fa3a8).withAlpha(0.16f));
        g.fillPath(pp);
    }
    if (proc.analyserMode >= 1) {
        auto fp = spectrumPath(post, true);
        juce::ColourGradient gr(colours::accent.withAlpha(0.20f), 0, plot.getY(), colours::accent.withAlpha(0.02f), 0, plot.getBottom(), false);
        g.setGradientFill(gr);
        g.fillPath(fp);
        auto lp = spectrumPath(post, false);
        g.setColour(colours::accent.withAlpha(0.45f));
        g.strokePath(lp, juce::PathStrokeType(1.0f));
        if (proc.sidechainActive.load() && p.unmask > 0.0f) {
            auto sp = spectrumPath(sc, false);
            g.setColour(colours::teal.withAlpha(0.55f));
            g.strokePath(sp, juce::PathStrokeType(1.0f));
        }
    }

    // ---- problem zones
    const auto& zs = assist::zones();
    if (proc.showZones && zoneDev.size() == zs.size()) {
        for (size_t i = 0; i < zs.size(); ++i) {
            const float dv = zoneDev[i];
            juce::String label;
            juce::Colour col;
            float sev = 0;
            switch (zs[i].kind) {
                case assist::Kind::Rumble: if (dv > 6) { label = tr(T::ZRumble); sev = dv - 6; col = colours::red; } break;
                case assist::Kind::Boom: if (dv > 3.5f) { label = tr(T::ZBoom); sev = dv - 3.5f; col = juce::Colour(0xfff08a4b); } break;
                case assist::Kind::Mud: if (dv > 2.5f) { label = tr(T::ZMud); sev = dv - 2.5f; col = juce::Colour(0xffc98a4a); } break;
                case assist::Kind::Boxy: if (dv > 3.0f) { label = tr(T::ZBoxy); sev = dv - 3.0f; col = juce::Colour(0xffd9c75a); } break;
                case assist::Kind::Harsh:
                    if (dv > 2.5f) { label = tr(T::ZHarsh); sev = dv - 2.5f; col = colours::red; }
                    else if (dv < -3.0f) { label = tr(T::ZPresence); sev = -dv - 3.0f; col = colours::teal; }
                    break;
                case assist::Kind::Sibilance: if (dv > 3.0f) { label = tr(T::ZSibil); sev = dv - 3.0f; col = juce::Colour(0xffef6890); } break;
                case assist::Kind::AirLow:
                    if (dv < -3.5f) { label = tr(T::ZAir); sev = -dv - 3.5f; col = juce::Colour(0xff6fa8e0); }
                    break;
                case assist::Kind::Hum: case assist::Kind::Resonance: case assist::Kind::PresenceLow:
                case assist::Kind::Hiss: case assist::Kind::Healthy: break;
            }
            if (label.isEmpty()) continue;
            const float a = juce::jlimit(0.05f, 0.18f, 0.05f + 0.025f * sev);
            auto zr = juce::Rectangle<float>(freqToX(zs[i].lo), plot.getY(), freqToX(zs[i].hi) - freqToX(zs[i].lo), plot.getHeight());
            juce::ColourGradient zg(col.withAlpha(0.0f), 0, plot.getY(), col.withAlpha(a), 0, plot.getBottom(), false);
            g.setGradientFill(zg);
            g.fillRect(zr);
            g.setColour(col.withAlpha(0.85f));
            g.fillRect(zr.removeFromBottom(2.0f));
            g.setFont(spaced(9.5f, 0.06f, true));
            g.drawText(label, zr.withTrimmedBottom(4).toNearestInt(), juce::Justification::centredBottom, false);
        }
    }

    // ---- resonances being smoothed / unmasked (hanging bars from the top)
    for (int k = 0; k < ResonanceBank::kBands; ++k) {
        const float cut = proc.getEngine().bankCutDb(k);
        if (cut > -0.3f) continue;
        const float x = freqToX(ResonanceBank::bandHz(k));
        const float h = juce::jlimit(2.0f, plot.getHeight() * 0.3f, -cut * 5.0f);
        juce::ColourGradient bg(colours::accent.withAlpha(0.9f), x, plot.getY(), colours::accent2.withAlpha(0.2f), x, plot.getY() + h, false);
        g.setGradientFill(bg);
        g.fillRoundedRectangle(x - 2.5f, plot.getY(), 5.0f, h, 2.0f);
    }

    // ---- selected / hovered band: its own curve, filled
    const double sr = columnsSr > 0 ? columnsSr : 48000.0;
    for (int b : { hover, selected }) {
        if (b < 0 || ! p.bands[(size_t) b].on) continue;
        BandDesign d;
        designBand(d, p.bands[(size_t) b], p.bands[(size_t) b].gain, p.character, sr);
        juce::Path bp;
        bp.startNewSubPath(plot.getX(), dbToY(0));
        for (size_t c = 0; c < curveMain.size(); c += 2) {
            const float f = xToFreq(plot.getX() + (float) c);
            const float v = (float) (20.0 * std::log10(std::abs(bandResponse(d, f, sr)) + 1e-12));
            bp.lineTo(plot.getX() + (float) c, juce::jlimit(plot.getY() - 4, plot.getBottom() + 4, dbToY(v)));
        }
        bp.lineTo(plot.getRight(), dbToY(0));
        bp.closeSubPath();
        g.setColour(colours::band(b).withAlpha(b == selected ? 0.16f : 0.10f));
        g.fillPath(bp);
        g.setColour(colours::band(b).withAlpha(0.55f));
        g.strokePath(bp, juce::PathStrokeType(1.0f));
    }

    // ---- total curves
    auto curvePath = [&](const std::vector<float>& v) {
        juce::Path path;
        for (size_t c = 0; c < v.size(); ++c) {
            const float y = juce::jlimit(plot.getY() - 6, plot.getBottom() + 6, dbToY(v[c]));
            if (c == 0) path.startNewSubPath(plot.getX(), y); else path.lineTo(plot.getX() + (float) c, y);
        }
        return path;
    };
    if (anySide) {
        auto sp = curvePath(curveSide);
        juce::Path dashed;
        const float dl[] = { 5.0f, 4.0f };
        juce::PathStrokeType(1.4f).createDashedStroke(dashed, sp, dl, 2);
        g.setColour(colours::teal.withAlpha(0.8f));
        g.fillPath(dashed);
    }
    if (anyDyn) {
        auto lp = curvePath(curveLive);
        g.setColour(juce::Colour(0xffffd98e).withAlpha(0.55f));
        g.strokePath(lp, juce::PathStrokeType(1.2f));
    }
    {
        auto mp = curvePath(curveMain);
        g.setColour(colours::accent.withAlpha(0.18f));
        g.strokePath(mp, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour(colours::cream);
        g.strokePath(mp, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.restoreState();

    // ---- nodes
    const int listening = proc.listenBand.load();
    for (int b = kNumBands - 1; b >= 0; --b) {
        const auto& s = p.bands[(size_t) b];
        const auto pos = nodePos(b);
        const float r = (b == selected || b == hover) ? 9.0f : 8.0f;
        const auto col = colours::band(b);
        if (s.on && typeUsesDyn(s.type) && s.dyn > 0.001f) {
            const float yl = dbToY(juce::jlimit(-dbRange, dbRange, proc.getEngine().bandGainNow(b)));
            g.setColour(col.withAlpha(0.6f));
            g.drawLine(pos.x, pos.y, pos.x, yl, 2.0f);
            g.fillEllipse(pos.x - 3.0f, yl - 3.0f, 6.0f, 6.0f);
        }
        g.setColour(juce::Colours::black.withAlpha(0.5f));
        g.fillEllipse(pos.x - r + 0.8f, pos.y - r + 1.5f, r * 2, r * 2);
        if (s.on) {
            juce::ColourGradient ng(col.brighter(0.35f), pos.x - r * 0.4f, pos.y - r * 0.6f, col.darker(0.45f), pos.x + r, pos.y + r, true);
            g.setGradientFill(ng);
            g.fillEllipse(pos.x - r, pos.y - r, r * 2, r * 2);
            g.setColour(juce::Colours::white.withAlpha(0.55f));
            g.drawEllipse(pos.x - r, pos.y - r, r * 2, r * 2, b == selected ? 1.6f : 0.8f);
            g.setColour(juce::Colour(0xff15120e));
        } else {
            g.setColour(juce::Colour(0xff1b1d1f));
            g.fillEllipse(pos.x - r, pos.y - r, r * 2, r * 2);
            g.setColour(col.withAlpha(0.55f));
            g.drawEllipse(pos.x - r, pos.y - r, r * 2, r * 2, 1.0f);
        }
        g.setFont(font(10.5f, true));
        g.drawText(juce::String(b + 1), juce::Rectangle<float>(pos.x - r, pos.y - r, r * 2, r * 2).toNearestInt(), juce::Justification::centred);
        if (listening == b) drawEar(g, { pos.x + r + 2, pos.y - r - 12, 12, 14 }, colours::accent);
    }

    // value bubble for the node being dragged or hovered
    const int show = drag >= 0 ? drag : hover;
    if (show >= 0) {
        const auto& s = p.bands[(size_t) show];
        juce::String t = hz(s.freq);
        if (typeUsesGain(s.type)) t << "   " << db(s.gain);
        t << "   Q " << juce::String(s.q, 2);
        const auto pos = nodePos(show);
        g.setFont(font(11.5f));
        const float w = juce::GlyphArrangement::getStringWidth(font(11.5f), t) + 14;
        auto br = juce::Rectangle<float>(pos.x - w * 0.5f, pos.y - 34, w, 18).constrainedWithin(plot);
        g.setColour(juce::Colour(0xe0202224));
        g.fillRoundedRectangle(br, 4);
        g.setColour(colours::band(show).withAlpha(0.8f));
        g.drawRoundedRectangle(br, 4, 1);
        g.setColour(colours::text);
        g.drawText(t, br.toNearestInt(), juce::Justification::centred);
    }
}

// ============================================================================ mouse
void EqDisplay::mouseMove(const juce::MouseEvent& e) {
    const int h = proc.earsMode ? -1 : hitNode(e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor(h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::CrosshairCursor);
}
void EqDisplay::mouseExit(const juce::MouseEvent&) { hover = -1; repaint(); }

void EqDisplay::mouseDown(const juce::MouseEvent& e) {
    if (proc.earsMode) { if (e.mods.isPopupMenu()) showScreenMenu(); return; }
    const int b = hitNode(e.position);
    if (e.mods.isPopupMenu()) { if (b >= 0) showBandMenu(b); else showScreenMenu(); return; }
    if (b < 0) return;
    selected = b;
    if (onSelect) onSelect(b);
    if (e.mods.isAltDown()) {
        proc.listenBand = proc.listenBand.load() == b ? -1 : b;
        repaint();
        return;
    }
    drag = b;
    const int type = (int) std::lround(pv(b, "type"));
    dragGain = typeUsesGain(type) && type != FlatTilt;
    dragStart = e.position;
    startFreq = pv(b, "freq");
    startGain = pv(b, "gain");
    if (pv(b, "on") < 0.5f) setPv(b, "on", 1.0f);
    param(b, "freq")->beginChangeGesture();
    if (dragGain) param(b, "gain")->beginChangeGesture();
}

void EqDisplay::mouseDrag(const juce::MouseEvent& e) {
    if (drag < 0) return;
    const float fine = e.mods.isShiftDown() ? 0.15f : 1.0f;
    const float x0 = freqToX(startFreq);
    const float x = x0 + (e.position.x - dragStart.x) * fine;
    setPv(drag, "freq", juce::jlimit(kFMin, kFMax, xToFreq(x)));
    if (dragGain) {
        const int type = (int) std::lround(pv(drag, "type"));
        const float k = type == Tilt ? 2.0f : 1.0f;
        const float y0 = dbToY(type == Tilt ? 0.5f * startGain : startGain);
        const float y = y0 + (e.position.y - dragStart.y) * fine;
        setPv(drag, "gain", juce::jlimit(-24.0f, 24.0f, yToDb(y) * k));
    }
    repaint();
}

void EqDisplay::mouseUp(const juce::MouseEvent&) {
    if (drag < 0) return;
    param(drag, "freq")->endChangeGesture();
    if (dragGain) param(drag, "gain")->endChangeGesture();
    drag = -1;
}

void EqDisplay::mouseDoubleClick(const juce::MouseEvent& e) {
    if (proc.earsMode) return;
    const int b = hitNode(e.position);
    if (b >= 0) {
        auto* gp = param(b, "gain");
        gp->beginChangeGesture(); gp->setValueNotifyingHost(gp->convertTo0to1(0.0f)); gp->endChangeGesture();
        auto* qp = param(b, "q");
        qp->beginChangeGesture(); qp->setValueNotifyingHost(qp->convertTo0to1(0.71f)); qp->endChangeGesture();
        return;
    }
    // a new point: the first band that is switched off
    for (int i = 0; i < kNumBands; ++i) {
        if (pv(i, "on") > 0.5f) continue;
        const float f = xToFreq(e.position.x);
        const int type = f < 35.0f ? LowCut : f > 16000.0f ? HighCut : Bell;
        setPv(i, "type", (float) type);
        setPv(i, "freq", f);
        setPv(i, "gain", type == Bell ? juce::jlimit(-24.0f, 24.0f, yToDb(e.position.y)) : 0.0f);
        setPv(i, "q", 0.71f);
        setPv(i, "on", 1.0f);
        selected = i;
        if (onSelect) onSelect(i);
        return;
    }
}

void EqDisplay::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) {
    const int b = hitNode(e.position);
    if (b < 0) return;
    auto* qp = param(b, "q");
    const float q = pv(b, "q") * std::pow(1.18f, w.deltaY > 0 ? 1.0f : -1.0f);
    qp->beginChangeGesture();
    qp->setValueNotifyingHost(qp->convertTo0to1(juce::jlimit(0.1f, 30.0f, q)));
    qp->endChangeGesture();
}

void EqDisplay::showBandMenu(int b) {
    juce::PopupMenu m, types, places, dyn;
    const juce::String typeNames[] = { tr(T::TBell), tr(T::TLowShelf), tr(T::THighShelf), tr(T::TLowCut), tr(T::THighCut),
                                       tr(T::TNotch), tr(T::TBandPass), tr(T::TTilt), tr(T::TFlatTilt), tr(T::TAllPass) };
    const int type = (int) std::lround(pv(b, "type"));
    for (int i = 0; i < kNumTypes; ++i) types.addItem(100 + i, typeNames[i], true, i == type);
    const int place = (int) std::lround(pv(b, "place"));
    places.addItem(200, tr(T::PStereo), true, place == 0);
    places.addItem(201, tr(T::PMid), true, place == 1);
    places.addItem(202, tr(T::PSide), true, place == 2);
    const float d = pv(b, "dyn");
    for (int i = 0; i <= 4; ++i) dyn.addItem(300 + i, juce::String(i * 25) + " %", typeUsesDyn(type), std::abs(d - (float) i * 25.0f) < 1.0f);
    m.addSectionHeader(tr(T::Band) + " " + juce::String(b + 1));
    m.addSubMenu(tr(T::MenuType), types);
    m.addSubMenu(tr(T::MenuPlace), places);
    m.addSubMenu(tr(T::MenuDyn), dyn);
    m.addItem(400, tr(T::Listen), true, proc.listenBand.load() == b);
    m.addSeparator();
    m.addItem(401, tr(T::MenuReset));
    m.addItem(402, tr(T::MenuOff), pv(b, "on") > 0.5f);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this, b](int r) {
        auto gesture = [&](const char* what, float v) {
            if (auto* p = param(b, what)) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(v)); p->endChangeGesture(); }
        };
        if (r >= 100 && r < 100 + kNumTypes) { gesture("type", (float) (r - 100)); gesture("on", 1.0f); }
        else if (r >= 200 && r <= 202) gesture("place", (float) (r - 200));
        else if (r >= 300 && r <= 304) gesture("dyn", (float) (r - 300) * 25.0f);
        else if (r == 400) proc.listenBand = proc.listenBand.load() == b ? -1 : b;
        else if (r == 401) { gesture("gain", 0.0f); gesture("q", 0.71f); gesture("dyn", 0.0f); gesture("place", 0.0f); }
        else if (r == 402) gesture("on", 0.0f);
        repaint();
    });
}

void EqDisplay::showScreenMenu() {
    juce::PopupMenu m;
    for (int i = 0; i < 4; ++i) {
        const float rng[] = { 6.0f, 12.0f, 18.0f, 30.0f };
        m.addItem(10 + i, juce::String::fromUTF8("± ") + juce::String((int) rng[i]) + " dB", true, std::abs(dbRange - rng[i]) < 0.1f);
    }
    m.addSeparator();
    m.addItem(20, tr(T::AnOff), true, proc.analyserMode == 0);
    m.addItem(21, tr(T::AnAfter), true, proc.analyserMode == 1);
    m.addItem(22, tr(T::AnBoth), true, proc.analyserMode == 2);
    m.addSeparator();
    m.addItem(30, tr(T::Zones), true, proc.showZones);
    m.addItem(31, tr(T::Ears), true, proc.earsMode);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(this).withMousePosition(), [this](int r) {
        const float rng[] = { 6.0f, 12.0f, 18.0f, 30.0f };
        if (r >= 10 && r <= 13) dbRange = rng[r - 10];
        else if (r >= 20 && r <= 22) proc.analyserMode = r - 20;
        else if (r == 30) proc.showZones = ! proc.showZones;
        else if (r == 31) proc.earsMode = ! proc.earsMode;
        repaint();
    });
}

} // namespace cellal::ui
