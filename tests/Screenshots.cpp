// CELLAL — renders the interface for checking the design by eye and for the installer pictures.
// Usage: CELLAL_SHOTS=/some/folder CELLAL_SHOTS_SCALE=2.5 CellalShots
#include "../src/plugin/PluginProcessor.h"
#include "../src/plugin/PluginEditor.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#if JUCE_LINUX
 #include <dlfcn.h>
static int ignoreXError(void*, void*) { return 0; }
#endif

int main() {
    juce::ScopedJuceInitialiser_GUI init;
#if JUCE_LINUX
    if (auto* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_GLOBAL))
        if (auto* setHandler = (void* (*)(int (*)(void*, void*))) dlsym(lib, "XSetErrorHandler")) setHandler(ignoreXError);
#endif
    const char* dirEnv = std::getenv("CELLAL_SHOTS");
    const juce::File dir(dirEnv != nullptr ? juce::String::fromUTF8(dirEnv) : juce::String("/tmp"));
    dir.createDirectory();
    const float scale = std::getenv("CELLAL_SHOTS_SCALE") != nullptr ? (float) std::atof(std::getenv("CELLAL_SHOTS_SCALE")) : 1.0f;
    CellalProcessor p;
    const double sr = 48000.0;
    const int block = 512;
    p.setRateAndBufferSizeDetails(sr, block);
    p.prepareToPlay(sr, block);
    juce::AudioBuffer<float> buf(2, block);
    juce::MidiBuffer midi;
    std::mt19937 rng(3);
    std::normal_distribution<float> nd(0.0f, 1.0f);
    long pos = 0;
    float lp = 0;
    auto play = [&](double seconds) {
        for (int k = 0; k < (int) (seconds * sr / block); ++k) {
            for (int i = 0; i < block; ++i, ++pos) {
                const double t = (double) pos / sr, pi2 = 2.0 * juce::MathConstants<double>::pi;
                lp = 0.97f * lp + 0.03f * nd(rng);
                double v = 0.25 * std::sin(pi2 * 110.0 * t) + 0.12 * std::sin(pi2 * 220.0 * t) + 0.6 * lp;
                for (int h = 1; h <= 8; ++h) v += 0.05 * std::sin(pi2 * 330.0 * h * t) / h;
                v += 0.02 * nd(rng);
                buf.setSample(0, i, (float) v);
                buf.setSample(1, i, (float) (0.95 * v));
            }
            p.processBlock(buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(8);
        }
    };
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    juce::DocumentWindow window("CELLAL", juce::Colours::black, juce::DocumentWindow::closeButton);
    window.setUsingNativeTitleBar(true);
    window.setContentNonOwned(ed.get(), true);
    window.setVisible(true);
    play(4.0);
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    const auto f = dir.getChildFile("cellal.png");
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    window.setVisible(false);
    window.clearContentComponent();
    ed.reset();
    return 0;
}
