// CELLAL — factory presets (the starting points; the ears decide the rest)
#pragma once
#include "Params.h"
#include <functional>

namespace cellal::presets {

constexpr int kCount = 13;

struct Band { int b; int type; float freq; float gain; float q; int slope = 1; float dyn = 0; int place = 0; };

struct Preset {
    const char* nameFr;
    int character = 0;
    float colour = 0, magic = 0, smooth = 0, unmask = 0;
    std::vector<Band> bands;
};

inline const std::vector<Preset>& all() {
    using namespace cellal::dsp;
    static const std::vector<Preset> p {
        { "Neutre (tout à plat)", Modern, 0, 0, 0, 0, {} },
        { "Voix chantée — propre", Modern, 0, 0, 20, 0, {
            { 0, LowCut, 80, 0, 0.71f, 2 }, { 2, Bell, 300, -2, 1.2f }, { 4, Bell, 3200, 1.5f, 0.9f },
            { 5, Bell, 6500, -4, 2.5f, 1, 100 }, { 6, HighShelf, 11000, 2.5f, 0.71f } } },
        { "Voix rap — en avant", PunchA, 25, 0, 15, 0, {
            { 0, LowCut, 90, 0, 0.71f, 2 }, { 1, LowShelf, 160, -1.5f, 0.71f }, { 2, Bell, 350, -2.5f, 1.1f },
            { 3, Bell, 900, -1.5f, 1.6f }, { 4, Bell, 3500, 2.5f, 0.9f }, { 5, Bell, 7000, -5, 2.5f, 1, 100 },
            { 6, HighShelf, 10000, 2, 0.71f } } },
        { "Voix afro / mélodique — chaude", WarmN, 30, 25, 0, 0, {
            { 0, LowCut, 75, 0, 0.71f, 2 }, { 1, LowShelf, 180, 1, 0.71f }, { 2, Bell, 400, -1.5f, 1.0f },
            { 4, Bell, 2800, 1.5f, 0.8f }, { 5, Bell, 6000, -3.5f, 2.5f, 1, 100 }, { 6, HighShelf, 12000, 2.5f, 0.71f } } },
        { "Voix parlée / podcast", PrecisionE, 10, 0, 15, 0, {
            { 0, LowCut, 100, 0, 0.71f, 3 }, { 2, Bell, 250, -2, 1.0f }, { 3, Bell, 1000, -1, 1.4f },
            { 4, Bell, 3000, 2, 1.0f }, { 5, Bell, 6500, -4, 2.5f, 1, 100 }, { 7, HighCut, 16000, 0, 0.71f, 1 } } },
        { "Chœurs — doux, en arrière", SoftP, 30, 0, 10, 0, {
            { 0, LowCut, 150, 0, 0.71f, 2 }, { 2, Bell, 400, -2, 1.0f }, { 4, Bell, 3000, -2, 0.8f },
            { 6, HighShelf, 10000, 1.5f, 0.71f } } },
        { "Beat — place pour la voix", Modern, 0, 0, 0, 60, {
            { 0, LowCut, 25, 0, 0.71f, 3 }, { 4, Bell, 2500, -1.5f, 0.8f } } },
        { "Kick — clic et poids", PunchA, 20, 0, 0, 0, {
            { 0, LowCut, 30, 0, 0.71f, 3 }, { 1, Bell, 70, 3, 1.2f }, { 2, Bell, 350, -4, 1.4f },
            { 5, Bell, 4000, 3, 1.2f } } },
        { "Basse — ronde, laisse le kick", SoftP, 20, 0, 0, 0, {
            { 0, LowCut, 70, 0, 0.71f, 1 }, { 1, LowShelf, 110, 2, 1.15f }, { 2, Bell, 250, -2.5f, 1.0f },
            { 3, Bell, 800, 1.5f, 1.2f } } },
        { "Caisse claire — résonance 476 Hz", Modern, 0, 0, 0, 0, {
            { 0, LowCut, 80, 0, 0.71f, 1 }, { 1, Bell, 200, 2, 1.2f }, { 2, Bell, 476, -6, 8.0f },
            { 4, Bell, 5000, 2, 1.0f } } },
        { "Guitare acoustique — bas-médiums", Modern, 0, 0, 10, 0, {
            { 0, LowCut, 90, 0, 0.71f, 2 }, { 2, Bell, 250, -3, 1.2f }, { 5, Bell, 5000, 1.5f, 1.0f },
            { 6, HighShelf, 12000, 2, 0.71f } } },
        { "Master — vernis doux", SoftP, 20, 0, 0, 0, {
            { 0, LowCut, 20, 0, 0.71f, 3 }, { 1, LowShelf, 60, 1.5f, 1.15f }, { 6, HighShelf, 12000, 1.5f, 0.71f } } },
        { "Magie — voix soyeuse", WarmN, 20, 60, 35, 0, {
            { 0, LowCut, 80, 0, 0.71f, 2 } } },
    };
    return p;
}

// Sets every parameter of the preset (all others back to their defaults).
inline void apply(juce::AudioProcessorValueTreeState& s, int index) {
    const auto& list = all();
    const auto& pr = list[(size_t) std::clamp(index, 0, (int) list.size() - 1)];
    auto set = [&](const juce::String& id, float v) {
        if (auto* p = s.getParameter(id)) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(v));
            p->endChangeGesture();
        }
    };
    for (int b = 0; b < dsp::kNumBands; ++b) {
        const auto d = params::bandDefault(b);
        set(params::bandId(b, "on"), d.on ? 1.0f : 0.0f);
        set(params::bandId(b, "type"), (float) d.type);
        set(params::bandId(b, "freq"), d.freq);
        set(params::bandId(b, "gain"), 0.0f);
        set(params::bandId(b, "q"), 0.71f);
        set(params::bandId(b, "slope"), (float) d.slope);
        set(params::bandId(b, "dyn"), 0.0f);
        set(params::bandId(b, "place"), 0.0f);
    }
    for (const auto& b : pr.bands) {
        set(params::bandId(b.b, "on"), 1.0f);
        set(params::bandId(b.b, "type"), (float) b.type);
        set(params::bandId(b.b, "freq"), b.freq);
        set(params::bandId(b.b, "gain"), b.gain);
        set(params::bandId(b.b, "q"), b.q);
        set(params::bandId(b.b, "slope"), (float) b.slope);
        set(params::bandId(b.b, "dyn"), b.dyn);
        set(params::bandId(b.b, "place"), (float) b.place);
    }
    set(params::kCharacter, (float) pr.character);
    set(params::kColour, pr.colour);
    set(params::kMagic, pr.magic);
    set(params::kSmooth, pr.smooth);
    set(params::kUnmask, pr.unmask);
    set(params::kOutput, 0.0f);
}

} // namespace cellal::presets
