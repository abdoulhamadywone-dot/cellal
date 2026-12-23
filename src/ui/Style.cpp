#include "Style.h"

namespace cellal::ui {

juce::Font font(float size, bool bold) {
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}
juce::Font spaced(float size, float kerning, bool bold) { return font(size, bold).withExtraKerningFactor(kerning); }

const juce::Image& brushedTexture() {
    static const juce::Image img = [] {
        juce::Image im(juce::Image::ARGB, 96, 12, true, juce::SoftwareImageType());
        juce::Random rnd(1234);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < im.getWidth(); ++x) {
                const bool lightRow = (y % 3) == 0;
                const auto a = (juce::uint8) ((lightRow ? 5 : 3) + (int) (rnd.nextFloat() * 5.0f));
                im.setPixelAt(x, y, lightRow ? juce::Colour::fromRGBA(255, 255, 255, a) : juce::Colour::fromRGBA(0, 0, 0, a));
            }
        return im;
    }();
    return img;
}

void drawScrew(juce::Graphics& g, juce::Point<float> c, float r, float angle) {
    g.setColour(juce::Colours::black.withAlpha(0.55f));
    g.fillEllipse(c.x - r - 0.5f, c.y - r + 0.8f, 2 * r + 1, 2 * r + 1);
    juce::ColourGradient grad(juce::Colour(0xffa7a197), c.x - r * 0.5f, c.y - r * 0.6f, juce::Colour(0xff3b3a37), c.x + r, c.y + r, true);
    g.setGradientFill(grad);
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(juce::Colour(0xff1c1c1b));
    g.drawEllipse(c.x - r, c.y - r, 2 * r, 2 * r, 0.6f);
    const juce::Point<float> d(std::cos(angle) * r * 0.72f, std::sin(angle) * r * 0.72f);
    g.setColour(juce::Colour(0xff201f1d));
    g.drawLine({ c - d, c + d }, 1.1f);
    g.setColour(juce::Colours::white.withAlpha(0.18f));
    g.drawLine({ c - d + juce::Point<float>(0.4f, 0.6f), c + d + juce::Point<float>(0.4f, 0.6f) }, 0.5f);
}

void drawMotifBand(juce::Graphics& g, juce::Rectangle<float> r, float alpha) {
    const float h = r.getHeight(), cy = r.getCentreY();
    const float step = h * 1.25f;
    juce::Path lozenges, chevrons;
    for (float x = r.getX() - step; x < r.getRight() + step; x += step) {
        const float cx = x + step * 0.5f, dh = h * 0.30f, dw = step * 0.36f;
        lozenges.startNewSubPath(cx - dw, cy); lozenges.lineTo(cx, cy - dh); lozenges.lineTo(cx + dw, cy); lozenges.lineTo(cx, cy + dh); lozenges.closeSubPath();
        chevrons.startNewSubPath(cx - dw * 0.7f, r.getY() + h * 0.14f); chevrons.lineTo(cx, r.getY() + h * 0.02f); chevrons.lineTo(cx + dw * 0.7f, r.getY() + h * 0.14f);
        chevrons.startNewSubPath(cx - dw * 0.7f, r.getBottom() - h * 0.14f); chevrons.lineTo(cx, r.getBottom() - h * 0.02f); chevrons.lineTo(cx + dw * 0.7f, r.getBottom() - h * 0.14f);
    }
    g.setColour(colours::accent.withAlpha(alpha));
    g.strokePath(lozenges, juce::PathStrokeType(1.0f));
    g.setColour(colours::accent2.withAlpha(alpha * 0.8f));
    g.strokePath(chevrons, juce::PathStrokeType(0.9f));
    g.setColour(colours::accent.withAlpha(std::min(1.0f, alpha * 1.3f)));
    for (float x = r.getX() - step; x < r.getRight() + step; x += step) {
        g.fillEllipse(x + step * 0.5f - 1.2f, cy - 1.2f, 2.4f, 2.4f);
        g.fillEllipse(x - 0.9f, cy - 0.9f, 1.8f, 1.8f);
    }
}

void drawSwitch(juce::Graphics& g, juce::Rectangle<float> t, bool on, bool hi) {
    const float rr = t.getHeight() * 0.5f;
    juce::ColourGradient track(on ? juce::Colour(0xff493c2b) : juce::Colour(0xff262829), t.getX(), t.getY(),
                               on ? juce::Colour(0xff79603a) : juce::Colour(0xff50504d), t.getX(), t.getBottom(), false);
    g.setGradientFill(track);
    g.fillRoundedRectangle(t, rr);
    g.setColour(juce::Colours::black.withAlpha(0.45f));
    g.drawRoundedRectangle(t.reduced(1.0f).translated(0, 0.5f), rr - 1, 1.0f);
    g.setColour(on ? juce::Colour(0xffbd8a45) : (hi ? juce::Colour(0xffa58b67) : juce::Colour(0xff79736a)));
    g.drawRoundedRectangle(t, rr, 1.0f);
    const float br = t.getHeight() * 0.62f;
    const float bx = on ? t.getRight() - br - (t.getHeight() - br) * 0.5f : t.getX() + (t.getHeight() - br) * 0.5f;
    const juce::Rectangle<float> ball(bx, t.getCentreY() - br * 0.5f, br, br);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.fillEllipse(ball.translated(0, 1.0f));
    juce::ColourGradient bgr(on ? juce::Colour(0xffffe0a0) : juce::Colour(0xffeee6d4), ball.getX() + br * 0.35f, ball.getY() + br * 0.25f,
                             on ? juce::Colour(0xff6c4621) : juce::Colour(0xff5d5a54), ball.getRight(), ball.getBottom(), true);
    bgr.addColour(0.65, on ? juce::Colour(0xffd79339) : juce::Colour(0xff999386));
    g.setGradientFill(bgr);
    g.fillEllipse(ball);
    if (on) {
        g.setColour(colours::accent.withAlpha(0.18f));
        g.fillEllipse(ball.expanded(2.5f));
    }
}

void drawLed(juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, bool lit) {
    if (lit) {
        g.setColour(col.withAlpha(0.22f));
        g.fillEllipse(c.x - r * 2.2f, c.y - r * 2.2f, r * 4.4f, r * 4.4f);
        g.setColour(col);
    } else {
        g.setColour(juce::Colour(0xff57544e));
    }
    g.fillEllipse(c.x - r, c.y - r, 2 * r, 2 * r);
    g.setColour(juce::Colours::white.withAlpha(lit ? 0.5f : 0.15f));
    g.fillEllipse(c.x - r * 0.45f, c.y - r * 0.6f, r * 0.7f, r * 0.55f);
}

void drawPlate(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, const juce::String& eyebrow,
               int titleH, float seed, bool selected) {
    r = r.reduced(0.5f);
    const float rad = 10.0f;
    g.setColour(juce::Colours::black.withAlpha(0.35f));
    g.fillRoundedRectangle(r.translated(0, 2.0f), rad);
    juce::ColourGradient gr(juce::Colour(0xff393b3c), r.getX(), r.getY(), juce::Colour(0xff2c2d2e), r.getRight(), r.getBottom(), false);
    gr.addColour(0.09, juce::Colour(0xff2a2c2e));
    gr.addColour(0.60, juce::Colour(0xff222426));
    g.setGradientFill(gr);
    g.fillRoundedRectangle(r, rad);
    g.setTiledImageFill(brushedTexture(), 0, 0, 1.0f);
    g.fillRoundedRectangle(r, rad);
    g.setColour(colours::bevel.withAlpha(0.9f));
    g.drawLine(r.getX() + rad, r.getY() + 1.0f, r.getRight() - rad, r.getY() + 1.0f, 1.0f);
    g.setColour(juce::Colour(0xff141516));
    g.drawLine(r.getX() + rad, r.getBottom() - 1.0f, r.getRight() - rad, r.getBottom() - 1.0f, 1.0f);
    g.setColour(selected ? colours::accent.withAlpha(0.85f) : colours::border);
    g.drawRoundedRectangle(r, rad, selected ? 1.6f : 1.0f);

    if (titleH > 0) {
        const float ty = r.getY() + (float) titleH * 0.5f + 1.0f;
        const float x0 = r.getX();
        juce::ColourGradient bar(juce::Colour(0xffffce78), x0 + 12, ty - 8, juce::Colour(0xffaf682e), x0 + 12, ty + 8, false);
        g.setColour(colours::accent.withAlpha(0.18f));
        g.fillRoundedRectangle(x0 + 10.5f, ty - 9.5f, 6.0f, 19.0f, 3.0f);
        g.setGradientFill(bar);
        g.fillRoundedRectangle(x0 + 12.0f, ty - 8.0f, 3.0f, 16.0f, 1.5f);
        g.setFont(font(14.0f, true));
        const int titleW = juce::roundToInt(juce::GlyphArrangement::getStringWidth(font(14.0f, true), title)) + 4;
        g.setColour(juce::Colours::black.withAlpha(0.7f));
        g.drawText(title, (int) x0 + 23, (int) r.getY() + 1, titleW, titleH, juce::Justification::centredLeft, true);
        g.setColour(colours::text);
        g.drawText(title, (int) x0 + 22, (int) r.getY(), titleW, titleH, juce::Justification::centredLeft, true);
        if (eyebrow.isNotEmpty()) {
            g.setColour(juce::Colour(0xffb4ad9e).withAlpha(0.85f));
            g.setFont(spaced(9.5f, 0.11f));
            g.drawText(eyebrow, (int) x0 + 22 + titleW + 8, (int) r.getY(), (int) r.getWidth() - titleW - 44, titleH,
                       juce::Justification::centredRight, true);
        }
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.drawLine(r.getX() + 10.0f, r.getY() + (float) titleH - 1.0f, r.getRight() - 10.0f, r.getY() + (float) titleH - 1.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.045f));
        g.drawLine(r.getX() + 10.0f, r.getY() + (float) titleH, r.getRight() - 10.0f, r.getY() + (float) titleH, 1.0f);
    }
    const float s = 3.2f, m = 7.0f;
    drawScrew(g, { r.getX() + m, r.getBottom() - m }, s, seed + 0.4f);
    drawScrew(g, { r.getRight() - m, r.getBottom() - m }, s, seed + 1.7f);
}

void drawScreen(juce::Graphics& g, juce::Rectangle<float> r) {
    const float rad = 9.0f;
    // bezel
    juce::ColourGradient bez(juce::Colour(0xff4a4845), r.getX(), r.getY(), juce::Colour(0xff1c1d1e), r.getX(), r.getBottom(), false);
    g.setGradientFill(bez);
    g.fillRoundedRectangle(r, rad);
    g.setTiledImageFill(brushedTexture(), 0, 0, 1.0f);
    g.fillRoundedRectangle(r, rad);
    g.setColour(juce::Colour(0xff6c6860));
    g.drawRoundedRectangle(r.reduced(0.5f), rad, 1.0f);
    const auto glass = r.reduced(6.0f);
    juce::ColourGradient gl(juce::Colour(0xff15191a), glass.getX(), glass.getY(), juce::Colour(0xff0b0d0e), glass.getX(), glass.getBottom(), false);
    g.setGradientFill(gl);
    g.fillRoundedRectangle(glass, rad - 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.8f));
    g.drawRoundedRectangle(glass, rad - 4.0f, 1.4f);
}

void drawBrandMark(juce::Graphics& g, juce::Rectangle<float> r) {
    const float x = r.getX(), w = r.getWidth(), y = r.getCentreY() + r.getHeight() * 0.12f, h = r.getHeight();
    juce::Path p;
    p.startNewSubPath(x, y);
    p.lineTo(x + w * 0.16f, y);
    p.quadraticTo(x + w * 0.20f, y - h * 0.16f, x + w * 0.24f, y);       // P wave
    p.lineTo(x + w * 0.30f, y);
    p.lineTo(x + w * 0.335f, y + h * 0.18f);                              // Q
    p.lineTo(x + w * 0.38f, y - h * 0.55f);                               // R
    p.lineTo(x + w * 0.43f, y + h * 0.30f);                               // S
    p.lineTo(x + w * 0.47f, y);
    p.lineTo(x + w * 0.55f, y);
    p.cubicTo(x + w * 0.66f, y, x + w * 0.68f, y - h * 0.42f, x + w * 0.76f, y - h * 0.42f);   // the EQ bell
    p.cubicTo(x + w * 0.84f, y - h * 0.42f, x + w * 0.86f, y, x + w * 0.97f, y);
    p.lineTo(x + w, y);
    g.setColour(colours::accent.withAlpha(0.22f));
    g.strokePath(p, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient gr(colours::accent2, x, y, juce::Colour(0xffffd98e), x + w, y, false);
    g.setGradientFill(gr);
    g.strokePath(p, juce::PathStrokeType(1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void drawEar(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c) {
    const auto b = r.withSizeKeepingCentre(std::min(r.getWidth(), r.getHeight()) * 0.75f, std::min(r.getWidth(), r.getHeight()));
    juce::Path p;
    const float x = b.getX(), y = b.getY(), w = b.getWidth(), h = b.getHeight();
    p.startNewSubPath(x + w * 0.25f, y + h * 0.42f);
    p.cubicTo(x + w * 0.20f, y + h * 0.05f, x + w * 0.95f, y + h * 0.02f, x + w * 0.88f, y + h * 0.45f);
    p.cubicTo(x + w * 0.84f, y + h * 0.66f, x + w * 0.58f, y + h * 0.66f, x + w * 0.58f, y + h * 0.82f);
    p.cubicTo(x + w * 0.58f, y + h * 1.0f, x + w * 0.32f, y + h * 0.98f, x + w * 0.30f, y + h * 0.86f);
    juce::Path in;
    in.startNewSubPath(x + w * 0.45f, y + h * 0.48f);
    in.cubicTo(x + w * 0.40f, y + h * 0.25f, x + w * 0.72f, y + h * 0.22f, x + w * 0.70f, y + h * 0.42f);
    g.setColour(c);
    g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.strokePath(in, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

// ============================================================================ LookAndFeel
LookAndFeel::LookAndFeel() {
    setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
    setColour(juce::Slider::rotarySliderFillColourId, colours::accent);
    setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffc0b8aa));
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, colours::text);
    setColour(juce::ComboBox::backgroundColourId, colours::panel);
    setColour(juce::ComboBox::outlineColourId, colours::border);
    setColour(juce::ComboBox::textColourId, colours::text);
    setColour(juce::ComboBox::arrowColourId, colours::accent);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff222426));
    setColour(juce::PopupMenu::textColourId, colours::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.85f));
    setColour(juce::PopupMenu::highlightedTextColourId, colours::bg);
    setColour(juce::PopupMenu::headerTextColourId, colours::accent);
    setColour(juce::TextButton::buttonColourId, colours::panelHi);
    setColour(juce::TextButton::textColourOffId, colours::text);
    setColour(juce::TextButton::textColourOnId, colours::bg);
    setColour(juce::ToggleButton::textColourId, colours::muted);
    setColour(juce::TextEditor::backgroundColourId, colours::panel);
    setColour(juce::TextEditor::textColourId, colours::text);
    setColour(juce::TextEditor::highlightColourId, colours::accent.withAlpha(0.4f));
    setColour(juce::CaretComponent::caretColourId, colours::accent);
    setColour(juce::TooltipWindow::textColourId, colours::text);
}

void LookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end,
                                   juce::Slider& s) {
    const auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h);
    const float r = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f - 1.0f;
    if (r < 6) return;
    const auto c = bounds.getCentre();
    const bool enabled = s.isEnabled();
    const juce::Colour acc = s.findColour(juce::Slider::rotarySliderFillColourId);

    // ---- value ring: dark track, coloured arc (from the centre when the range is bipolar)
    const float ringR = r * 0.90f, ringW = std::max(2.0f, r * 0.12f);
    juce::Path track;
    track.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, start, end, true);
    g.setColour(juce::Colour(0xff3a3a37));
    g.strokePath(track, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    const auto range = s.getRange();
    const bool bipolar = range.getStart() < 0 && range.getEnd() > 0;
    const float from = bipolar ? start + (end - start) * (float) s.valueToProportionOfLength(0.0) : start;
    const float to = start + pos * (end - start);
    if (std::abs(to - from) > 0.001f) {
        juce::Path val;
        val.addCentredArc(c.x, c.y, ringR, ringR, 0.0f, std::min(from, to), std::max(from, to), true);
        const auto col = enabled ? acc : acc.withSaturation(0.1f).withAlpha(0.4f);
        g.setColour(col.withAlpha(0.25f));
        g.strokePath(val, juce::PathStrokeType(ringW + 3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        g.setColour(col);
        g.strokePath(val, juce::PathStrokeType(ringW, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }
    // scale dots between the ring and the knob
    g.setColour(juce::Colour(0xffb7a88b).withAlpha(enabled ? 0.45f : 0.2f));
    const int ticks = r > 20 ? 10 : 6;
    for (int i = 0; i <= ticks; ++i) {
        const float a = start + (end - start) * (float) i / (float) ticks;
        const auto p = c.getPointOnCircumference(r * 0.80f, a);
        g.fillEllipse(p.x - 0.8f, p.y - 0.8f, 1.6f, 1.6f);
    }

    // ---- raised machined knob
    const float rb = r * 0.70f;
    const float lift = rb * 0.10f;                         // the knob stands out of the panel
    // cast shadow, soft
    for (int i = 0; i < 4; ++i) {
        const float e = rb * (1.0f + 0.05f * (float) i);
        g.setColour(juce::Colours::black.withAlpha(0.16f - 0.03f * (float) i));
        g.fillEllipse(c.x - e + rb * 0.10f, c.y - e + rb * 0.20f + (float) i, e * 2, e * 2);
    }
    // side wall (the cylinder), knurled
    const juce::Point<float> wc(c.x, c.y + lift * 0.5f);
    juce::ColourGradient wall(juce::Colour(0xff55534f), wc.x, wc.y - rb, juce::Colour(0xff101112), wc.x, wc.y + rb, false);
    wall.addColour(0.55, juce::Colour(0xff26272a));
    g.setGradientFill(wall);
    g.fillEllipse(wc.x - rb, wc.y - rb, rb * 2, rb * 2);
    {
        const int teeth = r > 20 ? 48 : 32;
        for (int i = 0; i < teeth; ++i) {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) teeth;
            const auto p1 = wc.getPointOnCircumference(rb * 0.88f, a), p2 = wc.getPointOnCircumference(rb * 0.995f, a);
            const float light = 0.5f + 0.5f * std::cos(a + 0.9f);          // light comes from the top left
            g.setColour(juce::Colours::black.withAlpha(0.45f));
            g.drawLine({ p1, p2 }, 1.0f);
            g.setColour(juce::Colours::white.withAlpha(0.05f + 0.12f * light));
            g.drawLine({ p1.translated(0.6f, 0.0f), p2.translated(0.6f, 0.0f) }, 0.6f);
        }
    }
    g.setColour(juce::Colour(0xff0a0b0c));
    g.drawEllipse(wc.x - rb, wc.y - rb, rb * 2, rb * 2, 1.0f);
    // top face
    const juce::Point<float> tc(c.x, c.y - lift * 0.6f);
    const float rt = rb * 0.84f;
    juce::ColourGradient top(juce::Colour(0xff77746d), tc.x - rt * 0.40f, tc.y - rt * 0.55f, juce::Colour(0xff17181a), tc.x + rt * 0.8f, tc.y + rt * 1.0f, true);
    top.addColour(0.30, juce::Colour(0xff464541));
    top.addColour(0.70, juce::Colour(0xff26282a));
    g.setGradientFill(top);
    g.fillEllipse(tc.x - rt, tc.y - rt, rt * 2, rt * 2);
    // machined rings
    for (int k = 1; k <= 6; ++k) {
        const float rr = rt * (float) k / 7.0f;
        g.setColour(juce::Colours::white.withAlpha(k % 2 ? 0.030f : 0.018f));
        g.drawEllipse(tc.x - rr, tc.y - rr, rr * 2, rr * 2, 0.7f);
    }
    // rim: bright on top, dark below
    juce::ColourGradient rim(juce::Colours::white.withAlpha(0.42f), tc.x, tc.y - rt, juce::Colours::black.withAlpha(0.6f), tc.x, tc.y + rt, false);
    g.setGradientFill(rim);
    g.drawEllipse(tc.x - rt, tc.y - rt, rt * 2, rt * 2, std::max(1.0f, r * 0.035f));
    // specular highlight
    juce::ColourGradient spec(juce::Colours::white.withAlpha(0.20f), tc.x - rt * 0.25f, tc.y - rt * 0.55f,
                              juce::Colours::white.withAlpha(0.0f), tc.x - rt * 0.25f, tc.y + rt * 0.05f, false);
    g.setGradientFill(spec);
    g.fillEllipse(tc.x - rt * 0.72f, tc.y - rt * 0.88f, rt * 1.2f, rt * 0.72f);

    // pointer: cream line with its shadow, and a coloured dot at its tip
    const float ang = start + pos * (end - start);
    const auto p1 = tc.getPointOnCircumference(rt * 0.30f, ang), p2 = tc.getPointOnCircumference(rt * 0.90f, ang);
    const float pw = std::max(2.0f, r * 0.075f);
    g.setColour(juce::Colours::black.withAlpha(0.65f));
    g.drawLine({ p1.translated(0.7f, 1.0f), p2.translated(0.7f, 1.0f) }, pw + 0.8f);
    g.setColour(enabled ? colours::cream : juce::Colour(0xff8c877c));
    g.drawLine({ p1, p2 }, pw);
    if (enabled) {
        const auto tip = tc.getPointOnCircumference(rt * 0.90f, ang);
        g.setColour(acc.withAlpha(0.9f));
        g.fillEllipse(tip.x - pw * 0.55f, tip.y - pw * 0.55f, pw * 1.1f, pw * 1.1f);
    } else {
        g.setColour(colours::bg.withAlpha(0.45f));
        g.fillEllipse(c.x - r, c.y - r, r * 2, r * 2);
    }
}

void LookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool hi, bool) {
    const auto style = b.getProperties()["style"].toString();
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();
    if (style == "chip" || style == "ear") {
        r = r.reduced(0.5f);
        const auto lit = b.getProperties().contains("colour") ? juce::Colour((juce::uint32) (juce::int64) b.getProperties()["colour"]) : colours::accent;
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillRoundedRectangle(r.translated(0, 1.2f), 6.0f);
        juce::ColourGradient gr(on ? juce::Colour(0xff3a3226) : juce::Colour(0xff2e3032), r.getX(), r.getY(),
                                on ? juce::Colour(0xff241f19) : juce::Colour(0xff1d1f21), r.getX(), r.getBottom(), false);
        g.setGradientFill(gr);
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(on ? lit.withAlpha(0.65f) : (hi ? juce::Colour(0xffa58b67) : colours::line));
        g.drawRoundedRectangle(r, 6.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawLine(r.getX() + 6, r.getY() + 1.0f, r.getRight() - 6, r.getY() + 1.0f, 1.0f);
        float textX = r.getX() + 22.0f;
        if (style == "ear") {
            drawEar(g, { r.getX() + 5.0f, r.getY() + 3.0f, 14.0f, r.getHeight() - 6.0f }, on ? lit : colours::dim);
        } else {
            drawLed(g, { r.getX() + 11.0f, r.getCentreY() }, 3.4f, lit, on);
        }
        g.setColour(on ? lit.brighter(0.35f) : colours::muted);
        g.setFont(font(r.getHeight() > 22 ? 12.5f : 11.5f));
        g.drawFittedText(b.getButtonText(), r.withLeft(textX).withTrimmedRight(4).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        return;
    }
    const float th = std::min(r.getHeight() - 4.0f, style == "power" ? 15.0f : 16.0f);
    const juce::Rectangle<float> t(r.getX() + 1.0f, r.getCentreY() - th * 0.5f, th * 1.85f, th);
    drawSwitch(g, t, on, hi);
    if (b.getButtonText().isNotEmpty()) {
        g.setColour(on ? colours::muted : colours::dim);
        g.setFont(font(11.5f));
        g.drawText(b.getButtonText(), r.withTrimmedLeft(t.getWidth() + 6.0f), juce::Justification::centredLeft, true);
    }
}

void LookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down) {
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool primary = b.getProperties()["primary"];
    const float rad = 5.0f;
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.fillRoundedRectangle(r.translated(0, down ? 0.6f : 1.6f), rad);
    if (down) r = r.translated(0, 0.8f);
    if (b.getToggleState()) {
        juce::ColourGradient gr(colours::accent.brighter(hi ? 0.25f : 0.1f), r.getX(), r.getY(), colours::accent2, r.getX(), r.getBottom(), false);
        g.setGradientFill(gr);
        g.fillRoundedRectangle(r, rad);
        g.setColour(juce::Colour(0xffffd48a));
        g.drawRoundedRectangle(r, rad, 1.0f);
        return;
    }
    juce::ColourGradient gr;
    if (primary) {
        gr = juce::ColourGradient(hi ? juce::Colour(0xff8a6a3e) : juce::Colour(0xff6e5433), r.getX(), r.getY(),
                                  hi ? juce::Colour(0xff4b3924) : juce::Colour(0xff33291f), r.getX(), r.getBottom(), false);
        gr.addColour(0.55, hi ? juce::Colour(0xff5a4429) : juce::Colour(0xff433523));
    } else {
        gr = juce::ColourGradient(hi ? juce::Colour(0xff5a5041) : juce::Colour(0xff4a4b4b), r.getX(), r.getY(),
                                  hi ? juce::Colour(0xff302c26) : juce::Colour(0xff202122), r.getX(), r.getBottom(), false);
        gr.addColour(0.54, hi ? juce::Colour(0xff3a352e) : juce::Colour(0xff282a2b));
    }
    g.setGradientFill(gr);
    g.fillRoundedRectangle(r, rad);
    g.setColour(primary ? juce::Colour(0xffd8a865).withAlpha(0.85f) : juce::Colour(0xff7a786f).withAlpha(0.8f));
    g.drawLine(r.getX() + rad, r.getY() + 1.0f, r.getRight() - rad, r.getY() + 1.0f, 1.0f);
    g.setColour(primary ? juce::Colour(0xffa9793d) : (hi ? juce::Colour(0xffa58b67) : juce::Colour(0xff57564f)));
    g.drawRoundedRectangle(r, rad, 1.0f);
}

void LookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool down) {
    const bool primary = b.getProperties()["primary"];
    juce::Colour c = b.getToggleState() ? colours::bg : (primary ? juce::Colour(0xfff6d39c) : juce::Colour(0xffe5e0d7));
    if (! b.isEnabled()) c = c.withAlpha(0.4f);
    const float size = b.getProperties().contains("fontSize") ? (float) b.getProperties()["fontSize"] : 12.5f;
    g.setFont(font(size, primary || b.getToggleState()));
    auto r = b.getLocalBounds().translated(0, down ? 1 : 0);
    g.setColour(juce::Colours::black.withAlpha(0.6f));
    g.drawText(b.getButtonText(), r.translated(0, 1), juce::Justification::centred, true);
    g.setColour(c);
    g.drawText(b.getButtonText(), r, juce::Justification::centred, true);
}

void LookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) {
    auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    juce::ColourGradient gr(juce::Colour(0xff1d1f20), 0, 0, juce::Colour(0xff2f3132), 0, (float) h, false);
    g.setGradientFill(gr);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(juce::Colours::black.withAlpha(0.5f));
    g.drawLine(r.getX() + 4, r.getY() + 1.5f, r.getRight() - 4, r.getY() + 1.5f, 1.5f);
    g.setColour(box.hasKeyboardFocus(true) || box.isPopupActive() ? juce::Colour(0xffa58b67) : juce::Colour(0xff55534d));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    g.setColour(juce::Colours::white.withAlpha(0.06f));
    g.drawLine(r.getX() + 4, r.getBottom() + 0.5f, r.getRight() - 4, r.getBottom() + 0.5f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 10.0f, ay = (float) h * 0.5f;
    arrow.startNewSubPath(ax - 3.5f, ay - 1.8f); arrow.lineTo(ax, ay + 1.8f); arrow.lineTo(ax + 3.5f, ay - 1.8f);
    g.setColour(box.isEnabled() ? colours::muted : colours::dim.withAlpha(0.5f));
    g.strokePath(arrow, juce::PathStrokeType(1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font LookAndFeel::getComboBoxFont(juce::ComboBox& b) { return font(b.getHeight() < 22 ? 11.0f : 12.0f); }

void LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    label.setBounds(3, 0, box.getWidth() - 18, box.getHeight());
    label.setFont(getComboBoxFont(box));
    label.setColour(juce::Label::textColourId, box.isEnabled() ? colours::text : colours::dim.withAlpha(0.6f));
}

juce::Label* LookAndFeel::createSliderTextBox(juce::Slider& s) {
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(font(11.0f));
    l->setColour(juce::Label::textColourId, juce::Colour(0xffc9c1b2));
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour(juce::TextEditor::backgroundColourId, colours::panel);
    return l;
}

juce::Rectangle<int> LookAndFeel::getTooltipBounds(const juce::String& tipText, juce::Point<int> pos, juce::Rectangle<int> parent) {
    juce::AttributedString s;
    s.append(tipText, font(13.0f), colours::text);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths(s, 360.0f);
    const int w = (int) std::ceil(tl.getWidth()) + 24, h = (int) std::ceil(tl.getHeight()) + 12;
    return juce::Rectangle<int>(pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 12,
                                pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin(parent);
}

void LookAndFeel::drawTooltip(juce::Graphics& g, const juce::String& text, int width, int height) {
    auto r = juce::Rectangle<float>(0, 0, (float) width, (float) height);
    g.setColour(juce::Colour(0xff2a2c2e));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(juce::Colour(0xff7a6136));
    g.drawRoundedRectangle(r.reduced(0.5f), 5.0f, 1.0f);
    juce::AttributedString s;
    s.append(text, font(13.0f), colours::text);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths(s, (float) width - 18.0f);
    tl.draw(g, r.reduced(9, 5));
}

void LookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    g.fillAll(juce::Colour(0xff222426));
    g.setColour(juce::Colour(0xff57534b));
    g.drawRect(0, 0, width, height);
}

void relabel(juce::ComboBox& box, const juce::StringArray& names) {
    const int id = box.getSelectedId();          // read before the texts change (JUCE compares the shown text)
    for (int i = 0; i < names.size() && i < box.getNumItems(); ++i) box.changeItemText(box.getItemId(i), names[i]);
    if (id != 0) box.setSelectedId(id, juce::dontSendNotification);
}

// ============================================================================ Knob
Knob::Knob(Size s) : size(s) {
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 90, size == Big ? 15 : 14);
    slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity(size == Big ? 220 : 180);
    slider.setVelocityBasedMode(false);
    slider.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    slider.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xffc9c1b2));
    label.setJustificationType(juce::Justification::centred);
    label.setFont(font(size == Big ? 12.0f : 11.0f));
    label.setColour(juce::Label::textColourId, colours::muted);
    label.setInterceptsMouseClicks(false, false);
    addAndMakeVisible(slider);
    addAndMakeVisible(label);
}

void Knob::attach(juce::AudioProcessorValueTreeState& st, const juce::String& id) {
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(st, id, slider);
    if (auto* p = st.getParameter(id)) slider.setDoubleClickReturnValue(true, p->convertFrom0to1(p->getDefaultValue()));
}

void Knob::resized() {
    auto r = getLocalBounds();
    label.setBounds(r.removeFromTop(size == Big ? 15 : 14));
    slider.setBounds(r);
}

} // namespace cellal::ui
