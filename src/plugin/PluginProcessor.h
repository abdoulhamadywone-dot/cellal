// CELLAL — égaliseur intelligent. Made By Diagnostic Music (Khus)
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../core/Params.h"
#include "../dsp/CellalEngine.h"
#include "../assistant/VoiceDoctor.h"
#include <atomic>
#include <mutex>

// Lock-free single-producer / single-consumer sample ring for the analyser
struct SampleRing {
    explicit SampleRing(int size = 1 << 15) : fifo(size), data((size_t) size, 0.0f) {}
    void push(const float* x, int n) {
        int s1, n1, s2, n2;
        fifo.prepareToWrite(n, s1, n1, s2, n2);
        if (n1 > 0) std::copy(x, x + n1, data.begin() + s1);
        if (n2 > 0) std::copy(x + n1, x + n1 + n2, data.begin() + s2);
        fifo.finishedWrite(n1 + n2);
    }
    int pull(float* out, int maxN) {
        int s1, n1, s2, n2;
        fifo.prepareToRead(maxN, s1, n1, s2, n2);
        if (n1 > 0) std::copy(data.begin() + s1, data.begin() + s1 + n1, out);
        if (n2 > 0) std::copy(data.begin() + s2, data.begin() + s2 + n2, out + n1);
        fifo.finishedRead(n1 + n2);
        return n1 + n2;
    }
    juce::AbstractFifo fifo;
    std::vector<float> data;
};

class CellalProcessor : public juce::AudioProcessor,
                        private juce::AsyncUpdater,
                        private juce::AudioProcessorValueTreeState::Listener {
public:
    CellalProcessor();
    ~CellalProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CELLAL"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ------------------------------------------------------------ UI services
    SampleRing preRing, postRing, scRing;
    std::atomic<float> inPeak { 0.0f }, outPeak { 0.0f };
    std::atomic<int> listenBand { -1 };
    std::atomic<bool> sidechainActive { false };
    const cellal::dsp::CellalEngine& getEngine() const { return engine; }
    double currentSampleRate() const { return sampleRateNow.load(); }
    cellal::dsp::EngineParams currentParams() const;

    // Assistant Perfect
    enum class AssistantState { Idle, Listening, Analysing, Done, NotEnough };
    void startAssistant();
    void cancelAssistant();
    AssistantState assistantState() const { return assistState.load(); }
    float assistantProgress() const;
    bool captureHasStarted() const { return captureStarted.load(); }
    cellal::assist::Diagnosis lastDiagnosis() const { std::lock_guard<std::mutex> l(diagLock); return diagnosis; }
    bool hasDiagnosis() const { return diagApplied.load(); }
    bool canUndoAssistant() const { return undoState.isValid(); }
    void undoAssistant();
    std::atomic<int> diagnosisSerial { 0 };   // bumps whenever a new diagnosis is applied or undone

    // A / B comparison
    int abSlot() const { return activeSlot; }
    void selectSlot(int slot);
    void copyToOtherSlot();

    // editor settings saved with the project
    float uiScale = 0.85f;
    int analyserMode = 2;     // 0 off, 1 after, 2 before + after
    bool earsMode = false;    // hide the screen and mix with the ears
    bool showZones = true;

private:
    void handleAsyncUpdate() override;
    void parameterChanged(const juce::String& id, float v) override;
    void applyDiagnosis(const cellal::assist::Diagnosis& d, float intensity);
    void runAnalysis();

    cellal::dsp::CellalEngine engine;
    std::array<std::array<std::atomic<float>*, 8>, cellal::dsp::kNumBands> bandPtr {};
    std::atomic<float>* pCharacter = nullptr, *pColour = nullptr, *pMagic = nullptr, *pSmooth = nullptr,
                      * pUnmask = nullptr, *pOutput = nullptr, *pAuto = nullptr, *pIntensity = nullptr, *pSource = nullptr;
    std::atomic<double> sampleRateNow { 48000.0 };
    std::vector<float> scratchPre, scratchPost, scratchSc;
    int currentProgram = 0;

    // capture for the assistant
    std::vector<float> capture;
    std::atomic<int> captureWrite { 0 }, captureTarget { 0 };
    std::atomic<AssistantState> assistState { AssistantState::Idle };
    std::atomic<bool> captureStarted { false }, analysisRunning { false };
    juce::ThreadPool pool { 1 };
    mutable std::mutex diagLock;
    cellal::assist::Diagnosis diagnosis;
    std::atomic<bool> diagApplied { false }, pendingApply { false }, pendingReapply { false };
    juce::ValueTree undoState;
    bool applyingDiagnosis = false;

    std::array<juce::ValueTree, 2> slots;
    int activeSlot = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CellalProcessor)
};
