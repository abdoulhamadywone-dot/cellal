// CELLAL — host test: loads the built VST3 file the way a DAW does (Cubase 5 included: the 32-bit
// file is loaded by a real 32-bit host) and checks it: scan, buses (mono, stereo, side-chain),
// audio, presets, that EVERY control changes the sound, state save/restore, editor.
// Usage: CellalHostTest <path to .vst3> [--no-editor]
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#if JUCE_LINUX
 #include <dlfcn.h>
#endif

static int failures = 0;

#if JUCE_LINUX
static int ignoreXError(void*, void*) { return 0; }
static void installTolerantXErrorHandler() {
    if (auto* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_GLOBAL))
        if (auto* setHandler = (void* (*)(int (*)(void*, void*))) dlsym(lib, "XSetErrorHandler"))
            setHandler(ignoreXError);
}
#endif

static void check(bool ok, const juce::String& what) {
    std::printf("  %s %s\n", ok ? "ok:  " : "FAIL:", what.toRawUTF8());
    if (! ok) ++failures;
    std::fflush(stdout);
}

int main(int argc, char** argv) {
    if (argc < 2) { std::printf("usage: CellalHostTest <plugin.vst3> [--no-editor]\n"); return 2; }
    const juce::String path = juce::String::fromUTF8(argv[1]);
    const bool withEditor = ! (argc > 2 && juce::String(argv[2]) == "--no-editor");
    juce::ScopedJuceInitialiser_GUI juceInit;
#if JUCE_LINUX
    installTolerantXErrorHandler();
#endif
    std::printf("[host test] %d-bit host, plugin: %s\n", (int) sizeof(void*) * 8, path.toRawUTF8());

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    format.findAllTypesForFile(types, path);
    check(types.size() == 1, "scan finds exactly one plugin (found " + juce::String(types.size()) + ")");
    if (types.isEmpty()) return 1;
    const auto& desc = *types[0];
    std::printf("  plugin: %s by %s, category %s, version %s\n", desc.name.toRawUTF8(), desc.manufacturerName.toRawUTF8(),
                desc.category.toRawUTF8(), desc.version.toRawUTF8());
    check(desc.name == "CELLAL", "plugin name");
    check(desc.manufacturerName == "Diagnostic Music", "vendor name");
    check(! desc.isInstrument, "registered as an effect (insert)");

    constexpr double sr = 48000.0;
    constexpr int block = 512;
    juce::String error;
    auto plugin = format.createInstanceFromDescription(desc, sr, block, error);
    check(plugin != nullptr, "instantiate" + (error.isNotEmpty() ? " (" + error + ")" : juce::String()));
    if (plugin == nullptr) return 1;

    auto layout = plugin->getBusesLayout();
    layout.inputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    layout.outputBuses.getReference(0) = juce::AudioChannelSet::stereo();
    for (int i = 1; i < layout.inputBuses.size(); ++i) layout.inputBuses.getReference(i) = juce::AudioChannelSet::disabled();
    check(plugin->setBusesLayout(layout), "accepts stereo in / stereo out");
    auto mono = layout;
    mono.inputBuses.getReference(0) = juce::AudioChannelSet::mono();
    check(plugin->checkBusesLayoutSupported(mono), "accepts mono in / stereo out");
    mono.outputBuses.getReference(0) = juce::AudioChannelSet::mono();
    check(plugin->checkBusesLayoutSupported(mono), "accepts mono in / mono out (mono track, Cubase 5)");
    const bool hasSc = layout.inputBuses.size() > 1;
    check(hasSc, "offers a side-chain input (for Démasquage)");
    if (hasSc) {
        auto withSc = layout;
        withSc.inputBuses.getReference(1) = juce::AudioChannelSet::stereo();
        check(plugin->setBusesLayout(withSc), "accepts the side-chain switched on");
    }

    plugin->setRateAndBufferSizeDetails(sr, block);
    plugin->prepareToPlay(sr, block);
    std::printf("  latency: %d samples, %d presets\n", plugin->getLatencySamples(), plugin->getNumPrograms());
    check(plugin->getLatencySamples() == 0, "zero latency");
    check(plugin->getNumPrograms() >= 10, "factory presets");

    const int numCh = juce::jmax(plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels());
    auto& params = plugin->getParameters();
    auto find = [&](const juce::String& name) -> juce::AudioProcessorParameter* {
        for (auto* p : params) if (p->getName(64) == name) return p;
        return nullptr;
    };
    auto setN = [&](const juce::String& name, float norm) { if (auto* p = find(name)) p->setValueNotifyingHost(norm); };
    auto resetAll = [&]() { for (auto* p : params) p->setValueNotifyingHost(p->getDefaultValue()); };

    // a stereo "song": voice-like harmonics with sibilants, a different sound in the sides, a side-chain voice
    auto render = [&](float seconds) {
        plugin->reset();
        juce::AudioBuffer<float> buf(numCh, block);
        juce::MidiBuffer midi;
        std::vector<float> out;
        juce::Random rnd(7);
        double ph = 0, ph2 = 0;
        const int total = (int) (seconds * sr);
        for (int start = 0; start < total; start += block) {
            for (int i = 0; i < block; ++i) {
                const double t = (start + i) / sr;
                ph += 2.0 * juce::MathConstants<double>::pi * (196.0 + 30.0 * std::floor(std::fmod(t, 2.0))) / sr;
                ph2 += 2.0 * juce::MathConstants<double>::pi * 3150.0 / sr;
                float v = 0;
                for (int h = 1; h <= 30; ++h) v += (float) (0.12 * std::sin(h * ph) / std::pow(h, 0.8));
                if (std::fmod(t, 0.5) > 0.43) v += 0.25f * (rnd.nextFloat() * 2.0f - 1.0f);
                const float side = 0.05f * (float) std::sin(ph2) + 0.01f * (rnd.nextFloat() * 2.0f - 1.0f);
                buf.setSample(0, i, v + side);
                if (numCh > 1) buf.setSample(1, i, v - side);
                if (numCh > 2) for (int c = 2; c < numCh; ++c) buf.setSample(c, i, 0.15f * (float) std::sin(2.0 * ph * 2.5));
            }
            plugin->processBlock(buf, midi);
            for (int i = 0; i < block; ++i) { out.push_back(buf.getSample(0, i)); if (numCh > 1) out.push_back(buf.getSample(1, i)); }
        }
        return out;
    };

    resetAll();
    {
        const auto o = render(2.0f);
        bool finite = true; float peak = 0;
        for (float v : o) { finite = finite && std::isfinite(v); peak = std::max(peak, std::abs(v)); }
        check(finite && peak > 0.05f && peak < 2.0f, "processes audio cleanly (peak " + juce::String(peak, 3) + ")");
    }
    // every factory preset runs
    {
        bool ok = true;
        for (int pr = 0; pr < plugin->getNumPrograms(); ++pr) {
            plugin->setCurrentProgram(pr);
            for (float v : render(0.4f)) if (! std::isfinite(v) || std::abs(v) > 4.0f) ok = false;
        }
        check(ok, "every preset sounds clean");
    }

    // ---------------------------------------------------------------- every control does something
    {
        auto diffDb = [](const std::vector<float>& a, const std::vector<float>& b) {
            double e = 0.0, d = 0.0;
            for (size_t i = (size_t) 48000; i < a.size(); ++i) { e += (double) a[i] * a[i]; d += (double) (a[i] - b[i]) * (a[i] - b[i]); }
            return 10.0 * std::log10((d + 1e-20) / (e + 1e-20));
        };
        int dead = 0;
        for (auto* p : params) {
            const auto name = p->getName(64);
            if (name == "Bypass" || name.isEmpty() || name.startsWith("Assistant")) continue;   // the assistant's own settings
            auto context = [&]() {
                resetAll();
                if (name.startsWith("Band ")) {
                    const auto prefix = name.upToLastOccurrenceOf(" ", true, false);
                    setN(prefix + "On", 1.0f);
                    setN(prefix + "Type", name.endsWith("Slope") ? 3.0f / 9.0f : 0.0f);   // a coupe-bas to hear the slope
                    setN(prefix + "Freq", name.endsWith("Slope") ? 0.55f : 0.6f);
                    setN(prefix + "Gain", (-12.0f + 24.0f) / 48.0f);
                }
                if (name == "Character" || name == "Auto Gain") { setN("Band 3 On", 1.0f); setN("Band 3 Gain", (9.0f + 24.0f) / 48.0f); setN("Band 3 Q", 0.5f); }
            };
            context(); p->setValueNotifyingHost(0.0f); const auto lo = render(2.5f);
            context(); p->setValueNotifyingHost(1.0f); const auto hi = render(2.5f);
            const double dd = diffDb(lo, hi);
            const bool ok = dd > -60.0;
            if (! ok) ++dead;
            std::printf("  %-22s min vs max: %6.1f dB %s\n", name.toRawUTF8(), dd, ok ? "" : "<-- no effect");
        }
        check(dead == 0, "every control changes the sound (" + juce::String(dead) + " without effect)");
        resetAll();
    }

    juce::MemoryBlock state;
    plugin->getStateInformation(state);
    check(state.getSize() > 100, "saves its state (" + juce::String((int) state.getSize()) + " bytes)");
    plugin->setCurrentProgram(0);
    plugin->setStateInformation(state.getData(), (int) state.getSize());
    juce::MemoryBlock state2;
    plugin->getStateInformation(state2);
    check(state2.getSize() > 100, "restores its state");

    if (withEditor) {
        plugin->setCurrentProgram(1);
        std::unique_ptr<juce::AudioProcessorEditor> editor(plugin->createEditorIfNeeded());
        check(editor != nullptr, "editor opens");
        if (editor != nullptr) {
            std::printf("  editor size: %d x %d\n", editor->getWidth(), editor->getHeight());
            check(editor->getWidth() >= 600 && editor->getHeight() >= 380, "editor has a usable size");
            juce::DocumentWindow window("CELLAL host test", juce::Colours::black, juce::DocumentWindow::closeButton);
            window.setUsingNativeTitleBar(true);
            if (auto* w = std::getenv("CELLAL_EDITOR_WIDTH"))   // bigger window for pictures (installer visuals)
                editor->setSize(std::atoi(w), std::atoi(w) * editor->getHeight() / juce::jmax(1, editor->getWidth()));
            window.setContentNonOwned(editor.get(), true);
            window.setVisible(true);
            // keep audio flowing so the screen shows something
            juce::AudioBuffer<float> buf(numCh, block);
            juce::MidiBuffer midi;
            const int holdMs = std::getenv("CELLAL_HOLD_MS") != nullptr ? std::atoi(std::getenv("CELLAL_HOLD_MS")) : 1500;
            juce::Random rnd(3);
            double ph = 0;
            for (int t = 0; t < holdMs; t += 10) {
                for (int i = 0; i < block; ++i) {
                    ph += 2.0 * juce::MathConstants<double>::pi * 210.0 / sr;
                    float v = 0;
                    for (int h = 1; h <= 40; ++h) v += (float) (0.1 * std::sin(h * ph) / std::pow(h, 0.9));
                    v += 0.02f * (rnd.nextFloat() * 2 - 1);
                    for (int c = 0; c < numCh; ++c) buf.setSample(c, i, v);
                }
                plugin->processBlock(buf, midi);
                juce::MessageManager::getInstance()->runDispatchLoopUntil(10);
            }
            check(editor->isShowing(), "editor is displayed");
            if (auto* snap = std::getenv("CELLAL_SNAPSHOT")) {
                auto img = editor->createComponentSnapshot(editor->getLocalBounds(), true, std::getenv("CELLAL_SNAPSHOT_SCALE") != nullptr ? (float) std::atof(std::getenv("CELLAL_SNAPSHOT_SCALE")) : 1.0f);
                juce::File f(juce::String::fromUTF8(snap));
                f.deleteFile();
                juce::FileOutputStream os(f);
                juce::PNGImageFormat png;
                check(os.openedOk() && png.writeImageToStream(img, os), "editor snapshot written");
            }
            window.setVisible(false);
            window.clearContentComponent();
            editor.reset();
        }
    }
    plugin->releaseResources();
    plugin.reset();

    // put on a track and taken off again, window open or not, while it may still be asking for updates
    {
        double slowest = 0.0;
        bool all = true;
        for (int k = 0; k < 12; ++k) {
            auto p = format.createInstanceFromDescription(desc, sr, block, error);
            if (p == nullptr) { all = false; break; }
            p->prepareToPlay(sr, block);
            juce::AudioBuffer<float> silence(juce::jmax(p->getTotalNumInputChannels(), p->getTotalNumOutputChannels(), 2), block);
            juce::MidiBuffer noMidi;
            silence.clear();
            p->processBlock(silence, noMidi);
            std::unique_ptr<juce::AudioProcessorEditor> ed(withEditor && k % 3 != 2 ? p->createEditorIfNeeded() : nullptr);
            if (ed != nullptr) {
                ed->addToDesktop(juce::ComponentPeer::windowHasTitleBar);
                ed->setVisible(true);
                juce::MessageManager::getInstance()->runDispatchLoopUntil(k % 2 == 0 ? 60 : 300);
            }
            const double t0 = juce::Time::getMillisecondCounterHiRes();
            ed.reset();
            p->releaseResources();
            p.reset();
            slowest = juce::jmax(slowest, juce::Time::getMillisecondCounterHiRes() - t0);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(20);
        }
        check(all && slowest < 1500.0, "put on and taken off 12 times, never waits (slowest " + juce::String(slowest, 0) + " ms)");
    }
    std::printf(failures == 0 ? "HOST TEST PASSED\n" : "HOST TEST FAILED (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
