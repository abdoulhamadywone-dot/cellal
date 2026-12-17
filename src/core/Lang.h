// CELLAL — interface languages: Français, English, Pulaar, العربية
#pragma once
#include <juce_core/juce_core.h>
#include <initializer_list>
#include <utility>

namespace cellal::lang {

#include "Strings.inc"

enum Language { French = 0, English, Pulaar, Arabic, kNumLanguages };

void setLanguage(int lang);           // also remembers it for the next sessions
int language();
void loadSavedLanguage();
juce::String tr(T key);
juce::String tr(T key, std::initializer_list<std::pair<const char*, juce::String>> values);
juce::StringArray languageNames();
juce::String hz(float f);             // "320 Hz", "6.8 kHz"
juce::String db(float g);             // "+2.5 dB"

} // namespace cellal::lang
