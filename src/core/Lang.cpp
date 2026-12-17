#include "Lang.h"
#include <array>

namespace cellal::lang {

namespace {
int current = French;
std::array<juce::String, (size_t) T::kCount> table;
bool loaded = false;

juce::File settingsFile() {
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Diagnostic Music").getChildFile("CELLAL").getChildFile("settings.json");
}
const char* code(int l) { static const char* c[] = { "fr", "en", "ff", "ar" }; return c[juce::jlimit(0, 3, l)]; }

void build() {
    for (int i = 0; i < (int) T::kCount; ++i) {
        const char* s = kTexts[i][current];
        if (s == nullptr || *s == 0) s = kTexts[i][French];
        table[(size_t) i] = juce::String::fromUTF8(s);
    }
    // corrections written by the user (installed copies of the texts, editable)
    for (auto dir : { juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory),
                      juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory) }) {
        const auto f = dir.getChildFile("Diagnostic Music").getChildFile("CELLAL").getChildFile("i18n")
                           .getChildFile(juce::String(code(current)) + ".json");
        if (! f.existsAsFile()) continue;
        const auto v = juce::JSON::parse(f);
        if (auto* obj = v.getDynamicObject()) {
            for (int i = 0; i < (int) T::kCount; ++i) {
                const auto& key = juce::Identifier(kKeys[i]);
                if (obj->hasProperty(key) && obj->getProperty(key).toString().isNotEmpty())
                    table[(size_t) i] = obj->getProperty(key).toString();
            }
        }
    }
    loaded = true;
}
} // namespace

void loadSavedLanguage() {
    const auto v = juce::JSON::parse(settingsFile());
    if (auto* obj = v.getDynamicObject()) current = juce::jlimit(0, kNumLanguages - 1, (int) obj->getProperty("language"));
    build();
}

void setLanguage(int lang) {
    current = juce::jlimit(0, kNumLanguages - 1, lang);
    build();
    auto obj = std::make_unique<juce::DynamicObject>();
    obj->setProperty("language", current);
    const auto f = settingsFile();
    f.getParentDirectory().createDirectory();
    f.replaceWithText(juce::JSON::toString(juce::var(obj.release())));
}

int language() { return current; }

juce::String tr(T key) {
    if (! loaded) build();
    return table[(size_t) key];
}

juce::String tr(T key, std::initializer_list<std::pair<const char*, juce::String>> values) {
    auto s = tr(key);
    for (const auto& kv : values) s = s.replace("{" + juce::String(kv.first) + "}", kv.second);
    return s;
}

juce::StringArray languageNames() { return { "Français", "English", "Pulaar", juce::String::fromUTF8("العربية") }; }

juce::String hz(float f) {
    if (f >= 1000.0f) return juce::String(f / 1000.0f, f >= 10000.0f ? 1 : 2) + " kHz";
    return juce::String(juce::roundToInt(f)) + " Hz";
}
juce::String db(float g) { return (g > 0.05f ? "+" : "") + juce::String(g, 1) + " dB"; }

} // namespace cellal::lang
