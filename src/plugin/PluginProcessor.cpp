#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../core/Presets.h"
#include "../core/HostSafe.h"

using namespace cellal;

CellalProcessor::CellalProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)
                         .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts(*this, nullptr, "CELLAL", params::createLayout()) {
    static const char* what[8] = { "on", "type", "freq", "gain", "q", "slope", "dyn", "place" };
    for (int b = 0; b < dsp::kNumBands; ++b)
        for (int k = 0; k < 8; ++k) bandPtr[(size_t) b][(size_t) k] = apvts.getRawParameterValue(params::bandId(b, what[k]));
    pCharacter = apvts.getRawParameterValue(params::kCharacter);
    pColour = apvts.getRawParameterValue(params::kColour);
    pMagic = apvts.getRawParameterValue(params::kMagic);
    pSmooth = apvts.getRawParameterValue(params::kSmooth);
    pUnmask = apvts.getRawParameterValue(params::kUnmask);
    pOutput = apvts.getRawParameterValue(params::kOutput);
    pAuto = apvts.getRawParameterValue(params::kAutoGain);
    pIntensity = apvts.getRawParameterValue(params::kIntensity);
    pSource = apvts.getRawParameterValue(params::kSource);
    apvts.addParameterListener(params::kIntensity, this);
}

CellalProcessor::~CellalProcessor() {
    apvts.removeParameterListener(params::kIntensity, this);
    cancelPendingUpdate();
    pool.removeAllJobs(true, 4000);
}

bool CellalProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    if (out != mono && out != stereo) return false;
    if (in != mono && in != stereo) return false;
    if (in.size() > out.size()) return false;
    if (layouts.inputBuses.size() > 1) {
        const auto sc = layouts.getChannelSet(true, 1);
        if (! sc.isDisabled() && sc != mono && sc != stereo) return false;
    }
    return true;
}

void CellalProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    sampleRateNow = sampleRate;
    engine.prepare(sampleRate, samplesPerBlock);
    const size_t chunk = (size_t) juce::jmax(512, samplesPerBlock);
    scratchPre.assign(chunk, 0.0f);
    scratchPost.assign(chunk, 0.0f);
    scratchSc.assign(chunk, 0.0f);
    const size_t cap = (size_t) (12.0 * sampleRate);
    if (capture.size() != cap) capture.assign(cap, 0.0f);
    setLatencySamples(0);
}

cellal::dsp::EngineParams CellalProcessor::currentParams() const {
    dsp::EngineParams p;
    for (int b = 0; b < dsp::kNumBands; ++b) {
        const auto& q = bandPtr[(size_t) b];
        auto& s = p.bands[(size_t) b];
        s.on = q[0]->load() > 0.5f;
        s.type = juce::jlimit(0, dsp::kNumTypes - 1, (int) std::lround(q[1]->load()));
        s.freq = q[2]->load();
        s.gain = q[3]->load();
        s.q = q[4]->load();
        s.slope = juce::jlimit(0, dsp::kNumSlopes - 1, (int) std::lround(q[5]->load()));
        s.dyn = q[6]->load() * 0.01f;
        s.place = juce::jlimit(0, 2, (int) std::lround(q[7]->load()));
    }
    p.character = juce::jlimit(0, dsp::kNumCharacters - 1, (int) std::lround(pCharacter->load()));
    p.colour = pColour->load() * 0.01f;
    p.magic = pMagic->load() * 0.01f;
    p.smooth = pSmooth->load() * 0.01f;
    p.unmask = pUnmask->load() * 0.01f;
    p.outputDb = pOutput->load();
    p.autoGain = pAuto->load() > 0.5f;
    p.listenBand = listenBand.load();
    return p;
}

void CellalProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    auto mainIn = getBusBuffer(buffer, true, 0);
    auto mainOut = getBusBuffer(buffer, false, 0);
    const int inCh = mainIn.getNumChannels(), outCh = mainOut.getNumChannels();
    if (n <= 0 || outCh <= 0) return;
    if (inCh == 0) { mainOut.clear(); return; }

    bool scOn = false;
    juce::AudioBuffer<float> scBuf;
    if (getBusCount(true) > 1) {
        if (auto* bus = getBus(true, 1); bus != nullptr && bus->isEnabled() && bus->getNumberOfChannels() > 0) {
            scBuf = getBusBuffer(buffer, true, 1);
            scOn = scBuf.getNumChannels() > 0;
        }
    }
    sidechainActive.store(scOn, std::memory_order_relaxed);

    const auto p = currentParams();
    const int chunk = (int) scratchPre.size();
    float inPk = 0, outPk = 0;
    const bool listening = assistState.load() == AssistantState::Listening;

    for (int off = 0; off < n; off += chunk) {
        const int len = juce::jmin(chunk, n - off);
        float* c0 = mainOut.getWritePointer(0, off);
        float* c1 = (inCh > 1 && outCh > 1) ? mainOut.getWritePointer(1, off) : nullptr;
        const float* i0 = mainIn.getReadPointer(0, off);
        const float* i1 = inCh > 1 ? mainIn.getReadPointer(1, off) : nullptr;
        for (int i = 0; i < len; ++i) {
            const float m = i1 != nullptr ? 0.5f * (i0[i] + i1[i]) : i0[i];
            scratchPre[(size_t) i] = m;
            inPk = juce::jmax(inPk, std::abs(i0[i]), i1 != nullptr ? std::abs(i1[i]) : 0.0f);
        }
        const float* sc = nullptr;
        if (scOn) {   // read the side-chain before the outputs overwrite shared channels
            const int sch = scBuf.getNumChannels();
            for (int i = 0; i < len; ++i) {
                float s = 0;
                for (int c = 0; c < sch; ++c) s += scBuf.getSample(c, off + i);
                scratchSc[(size_t) i] = s / (float) sch;
            }
            sc = scratchSc.data();
            scRing.push(sc, len);
        }
        if (c0 != i0) std::copy(i0, i0 + len, c0);
        if (c1 != nullptr && c1 != i1) std::copy(i1, i1 + len, c1);
        float* io[2] = { c0, c1 };
        engine.process(io, c1 != nullptr ? 2 : 1, len, sc, p);
        if (c1 == nullptr && outCh > 1) std::copy(c0, c0 + len, mainOut.getWritePointer(1, off));
        for (int c = 2; c < outCh; ++c) juce::FloatVectorOperations::clear(mainOut.getWritePointer(c, off), len);
        const float* o1 = outCh > 1 ? mainOut.getReadPointer(1, off) : nullptr;
        for (int i = 0; i < len; ++i) {
            scratchPost[(size_t) i] = o1 != nullptr ? 0.5f * (c0[i] + o1[i]) : c0[i];
            outPk = juce::jmax(outPk, std::abs(c0[i]), o1 != nullptr ? std::abs(o1[i]) : 0.0f);
        }
        preRing.push(scratchPre.data(), len);
        postRing.push(scratchPost.data(), len);

        if (listening && ! capture.empty()) {
            // record what the track plays (digital silence is skipped, so the transport may start late)
            float pk = 0;
            for (int i = 0; i < len; ++i) pk = juce::jmax(pk, std::abs(scratchPre[(size_t) i]));
            if (pk > 1.0e-4f || captureStarted.load()) {
                if (pk > 1.0e-4f) captureStarted.store(true);
                int w = captureWrite.load();
                const int target = juce::jmin(captureTarget.load(), (int) capture.size());
                const int take = juce::jmin(len, target - w);
                if (pk > 1.0e-5f && take > 0) {
                    std::copy(scratchPre.data(), scratchPre.data() + take, capture.data() + w);
                    w += take;
                    captureWrite.store(w);
                }
                if (w >= target) {
                    assistState.store(AssistantState::Analysing);
                    triggerAsyncUpdate();
                }
            }
        }
    }
    inPeak.store(juce::jmax(inPeak.load(std::memory_order_relaxed), inPk), std::memory_order_relaxed);
    outPeak.store(juce::jmax(outPeak.load(std::memory_order_relaxed), outPk), std::memory_order_relaxed);
}

// ---------------------------------------------------------------- Assistant Perfect
void CellalProcessor::startAssistant() {
    if (capture.empty()) capture.assign((size_t) (12.0 * sampleRateNow.load()), 0.0f);
    captureWrite = 0;
    captureTarget = (int) juce::jmin((double) capture.size(), 8.0 * sampleRateNow.load());
    captureStarted = false;
    assistState = AssistantState::Listening;
}

void CellalProcessor::cancelAssistant() {
    if (assistState.load() == AssistantState::Listening) assistState = AssistantState::Idle;
}

float CellalProcessor::assistantProgress() const {
    const int t = captureTarget.load();
    return t > 0 ? juce::jlimit(0.0f, 1.0f, (float) captureWrite.load() / (float) t) : 0.0f;
}

void CellalProcessor::runAnalysis() {
    const int n = captureWrite.load();
    std::vector<float> copy(capture.begin(), capture.begin() + juce::jmin(n, (int) capture.size()));
    const auto src = (assist::Source) juce::jlimit(0, (int) assist::Source::kCount - 1, (int) std::lround(pSource->load()));
    auto d = assist::analyse(copy.data(), (int) copy.size(), sampleRateNow.load(), src);
    {
        std::lock_guard<std::mutex> l(diagLock);
        diagnosis = d;
    }
    if (d.notEnough || ! d.valid) {
        assistState = AssistantState::NotEnough;
    } else {
        pendingApply = true;
    }
    triggerAsyncUpdate();
}

void CellalProcessor::handleAsyncUpdate() {
    if (assistState.load() == AssistantState::Analysing && ! pendingApply.load()) {
        if (! analysisRunning.exchange(true)) pool.addJob([this] { runAnalysis(); analysisRunning = false; });
    }
    if (pendingApply.exchange(false)) {
        undoState = apvts.copyState();
        assist::Diagnosis d;
        { std::lock_guard<std::mutex> l(diagLock); d = diagnosis; }
        applyDiagnosis(d, pIntensity->load());
        diagApplied = true;
        assistState = AssistantState::Done;
        ++diagnosisSerial;
    }
    if (pendingReapply.exchange(false) && diagApplied.load()) {
        assist::Diagnosis d;
        { std::lock_guard<std::mutex> l(diagLock); d = diagnosis; }
        applyDiagnosis(d, pIntensity->load());
    }
}

void CellalProcessor::parameterChanged(const juce::String& id, float) {
    if (id == params::kIntensity && diagApplied.load() && ! applyingDiagnosis) {
        pendingReapply = true;
        triggerAsyncUpdate();
    }
}

void CellalProcessor::applyDiagnosis(const assist::Diagnosis& d, float intensity) {
    applyingDiagnosis = true;
    const float scale = juce::jlimit(0.0f, 1.5f, intensity / 70.0f);
    auto set = [&](const juce::String& id, float v) {
        if (auto* p = apvts.getParameter(id)) {
            const float nv = p->convertTo0to1(v);
            if (std::abs(p->getValue() - nv) < 1e-6f) return;
            p->beginChangeGesture();
            p->setValueNotifyingHost(nv);
            p->endChangeGesture();
        }
    };
    for (int b = 0; b < dsp::kNumBands; ++b) {
        const auto& pb = d.bands[(size_t) b];
        if (pb.on) {
            set(params::bandId(b, "type"), (float) pb.type);
            set(params::bandId(b, "freq"), pb.freq);
            set(params::bandId(b, "gain"), pb.scalesWithIntensity ? pb.gain * scale : pb.gain * juce::jmin(1.0f, juce::jmax(scale, 0.6f)));
            set(params::bandId(b, "q"), pb.q);
            set(params::bandId(b, "slope"), (float) pb.slope);
            set(params::bandId(b, "dyn"), pb.dyn * 100.0f);
            set(params::bandId(b, "place"), 0.0f);
            set(params::bandId(b, "on"), 1.0f);
        } else {
            const auto def = params::bandDefault(b);
            set(params::bandId(b, "type"), (float) def.type);
            set(params::bandId(b, "freq"), def.freq);
            set(params::bandId(b, "gain"), 0.0f);
            set(params::bandId(b, "q"), 0.71f);
            set(params::bandId(b, "slope"), (float) def.slope);
            set(params::bandId(b, "dyn"), 0.0f);
            set(params::bandId(b, "place"), 0.0f);
            set(params::bandId(b, "on"), def.on ? 1.0f : 0.0f);
        }
    }
    if (d.smoothSuggestion > 0.0f)
        set(params::kSmooth, juce::jmax(pSmooth->load(), d.smoothSuggestion * 100.0f * juce::jmin(1.0f, scale)));
    applyingDiagnosis = false;
}

void CellalProcessor::undoAssistant() {
    if (! undoState.isValid()) return;
    const auto ui = juce::ValueTree(undoState);
    applyingDiagnosis = true;
    // restore every parameter as it was before the diagnosis (the intensity stays where it is)
    for (auto* p : getParameters()) {
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            if (rp->getParameterID() == params::kIntensity || rp->getParameterID() == params::kSource) continue;
            const auto child = ui.getChildWithProperty("id", rp->getParameterID());
            if (child.isValid()) {
                const float v = (float) child.getProperty("value");
                rp->beginChangeGesture();
                rp->setValueNotifyingHost(rp->convertTo0to1(v));
                rp->endChangeGesture();
            }
        }
    }
    applyingDiagnosis = false;
    undoState = {};
    diagApplied = false;
    assistState = AssistantState::Idle;
    ++diagnosisSerial;
}

// ---------------------------------------------------------------- A / B
void CellalProcessor::selectSlot(int slot) {
    slot = juce::jlimit(0, 1, slot);
    if (slot == activeSlot) return;
    slots[(size_t) activeSlot] = apvts.copyState();
    activeSlot = slot;
    if (slots[(size_t) slot].isValid()) {
        const auto t = slots[(size_t) slot];
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) {
                const auto child = t.getChildWithProperty("id", rp->getParameterID());
                if (child.isValid()) rp->setValueNotifyingHost(rp->convertTo0to1((float) child.getProperty("value")));
            }
    }
}

void CellalProcessor::copyToOtherSlot() { slots[(size_t) (1 - activeSlot)] = apvts.copyState(); }

// ---------------------------------------------------------------- programs & state
int CellalProcessor::getNumPrograms() { return presets::kCount; }

void CellalProcessor::setCurrentProgram(int index) {
    index = juce::jlimit(0, presets::kCount - 1, index);
    currentProgram = index;
    presets::apply(apvts, index);
}

const juce::String CellalProcessor::getProgramName(int index) {
    const auto& all = presets::all();
    return juce::String::fromUTF8(all[(size_t) juce::jlimit(0, (int) all.size() - 1, index)].nameFr);
}

void CellalProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto state = apvts.copyState();
    state.setProperty("uiScale", uiScale, nullptr);
    state.setProperty("analyserMode", analyserMode, nullptr);
    state.setProperty("earsMode", earsMode, nullptr);
    state.setProperty("showZones", showZones, nullptr);
    state.setProperty("program", currentProgram, nullptr);
    state.setProperty("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary(*xml, destData);
}

void CellalProcessor::setStateInformation(const void* data, int sizeInBytes) {
    if (auto xml = getXmlFromBinary(data, sizeInBytes)) {
        auto tree = juce::ValueTree::fromXml(*xml);
        if (! tree.hasType(apvts.state.getType())) return;
        uiScale = (float) tree.getProperty("uiScale", uiScale);
        analyserMode = (int) tree.getProperty("analyserMode", analyserMode);
        earsMode = (bool) tree.getProperty("earsMode", earsMode);
        showZones = (bool) tree.getProperty("showZones", showZones);
        currentProgram = (int) tree.getProperty("program", currentProgram);
        apvts.replaceState(tree);
    }
}

juce::AudioProcessorEditor* CellalProcessor::createEditor() { return new CellalEditor(*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    dm::keepModuleLoaded();         // see HostSafe.h
    return new CellalProcessor();
}
