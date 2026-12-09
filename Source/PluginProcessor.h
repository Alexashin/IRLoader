#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "SlotParams.h"

class GuitarImpulseLoaderAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int NUM_SLOTS = 4;
    // Сколько от начала импульса идёт в свёртку: значение выбирает пользователь.
    static constexpr std::array<int, 3> IMPULSE_LENGTHS_MS { 100, 200, 400 };
    static constexpr int DEFAULT_IMPULSE_MS = IMPULSE_LENGTHS_MS.front();
    static constexpr int MAX_IMPULSE_SAMPLES = 262144;
    static constexpr float MAX_DELAY_MILLISECONDS = 5.0f;

    GuitarImpulseLoaderAudioProcessor();
    ~GuitarImpulseLoaderAudioProcessor() override;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState& getParameters() noexcept { return parameters; }
    static juce::String slotParameterID(int slot, juce::StringRef name);
    bool loadImpulse(int slotIndex, const juce::File&);
    void clearImpulse(int slotIndex);
    int getImpulseLengthMs() const noexcept { return impulseLengthMs.load(); }
    void setImpulseLengthMs(int milliseconds);
    SlotParams getSlot(int i) const;
    void setSlotBypassed(int i, bool);
    void setSlotVolume(int i, float gainLinear);
    void setSlotPhaseInverted(int i, bool);
    void setSlotLowCut(int i, float hz);
    void setSlotHighCut(int i, float hz);
    void setSlotDelay(int i, float seconds);
    void soloSlot(int i);
    void clearSolo();
    int getSoloedSlot() const noexcept { return soloedSlot.load(); }
    unsigned getStateVersion() const noexcept { return stateVersion.load(); }
    float getGlobalGain() const noexcept;
    void setGlobalGain(float gainLinear);
    bool getAutoPhaseEnabled() const noexcept { return autoPhase->load() >= 0.5f; }
    void setAutoPhaseEnabled(bool);
    bool getAutoPhasePositive() const noexcept { return autoPhasePositive->load() >= 0.5f; }
    void setAutoPhasePositive(bool);

    void setGlobalIRFolder(const juce::File&);
    juce::File getGlobalIRFolder() const;
    juce::Array<juce::File> getIRFilesInGlobalFolder() const;
    void setLastBrowsedDirectory(const juce::File&);
    juce::File getLastBrowsedDirectory() const;
    juce::Array<juce::File> getRecentIRs(int slotIndex) const;

    using MissingFiles = std::array<juce::File, NUM_SLOTS>;
    MissingFiles getMissingFiles() const;
    bool locateMissingFile(int slotIndex, const juce::File& original, const juce::File& replacement);
    void skipMissingFiles(const MissingFiles&);
    bool savePreset(const juce::File&) const;
    bool loadPreset(const juce::File&);
    static juce::File getDefaultPresetsFolder();
    void exportSummedImpulse(juce::Component* dialogParent = nullptr);
    bool exportSummedImpulse(const juce::File&) const;

private:
    struct Preferences
    {
        Preferences();
        juce::InterProcessLock processLock { "studio600.GuitarImpulseLoader.settings" };
        juce::ApplicationProperties properties;
    };

    struct Impulse
    {
        juce::AudioBuffer<float> samples;
        double sampleRate = 0.0;
        bool positive = true;
    };

    using Filter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                  juce::dsp::IIR::Coefficients<float>>;

    struct SlotEngine
    {
        explicit SlotEngine(juce::dsp::ConvolutionMessageQueue& queue) : convolution(queue) {}
        ~SlotEngine();
        void publish(const Impulse&, int lengthMs);
        void reset();

        juce::dsp::Convolution convolution;
        Filter lowCutFilter, highCutFilter;
        juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delayLine;
        juce::AudioBuffer<float> scratchBuffer;
        juce::SmoothedValue<float> gain, lowCut, highCut, delay;
        bool lowEngaged = false, highEngaged = false;
        float lastLowCut = 0.0f, lastHighCut = 0.0f;
        std::atomic<bool> hasIR { false };
        std::atomic<bool> positive { true };
        bool wasActive = false;
    };

    struct SlotParameters
    {
        const std::atomic<float>* bypass;
        const std::atomic<float>* volume;
        const std::atomic<float>* phase;
        const std::atomic<float>* lowCut;
        const std::atomic<float>* highCut;
        const std::atomic<float>* delay;
    };

    using APVTS = juce::AudioProcessorValueTreeState;
    static APVTS::ParameterLayout createParameterLayout();
    template <size_t... Indices>
    auto createEngines(std::index_sequence<Indices...>)
    {
        return std::array<SlotEngine, NUM_SLOTS> { { ((void) Indices, SlotEngine(convolutionQueue))... } };
    }
    void setParameter(const juce::String& id, float value);
    void setSlotParameter(int i, juce::StringRef id, float value);
    void resetSlotParameters(int i);
    float signedGain(int i, bool positive, float global, bool automatic, bool targetPositive) const;

    static Impulse readImpulse(const juce::File&);
    static int supportedImpulseLength(int milliseconds);
    static int usedSamples(const Impulse&, int lengthMs);
    void installImpulse(int i, const juce::File&, Impulse);
    void addRecentIR(int i, const juce::File&);
    void updateFolder(const juce::File&);
    juce::ValueTree migrateLegacyState(const juce::ValueTree&, bool isPreset);
    void restoreState(juce::ValueTree);
    juce::AudioBuffer<float> buildProcessedSummedImpulse(double sampleRate) const;
    static bool writeImpulse(const juce::File&, const juce::AudioBuffer<float>&, double sampleRate);

    APVTS parameters;
    std::array<SlotParameters, NUM_SLOTS> slotParameters {};
    const std::atomic<float>* globalGain = parameters.getRawParameterValue("gain");
    const std::atomic<float>* autoPhase = parameters.getRawParameterValue("autoPhase");
    const std::atomic<float>* autoPhasePositive = parameters.getRawParameterValue("autoPhasePositive");
    std::atomic<int> soloedSlot { -1 };
    std::atomic<unsigned> stateVersion { 0 };
    std::atomic<int> impulseLengthMs { DEFAULT_IMPULSE_MS };

    juce::dsp::ConvolutionMessageQueue convolutionQueue;
    std::array<SlotEngine, NUM_SLOTS> slotEngines;
    juce::AudioBuffer<float> mixBuffer;
    double processingRate = 0.0;
    std::atomic<double> exportRate { 0.0 };

    juce::SharedResourcePointer<Preferences> prefs;
    mutable juce::CriticalSection controlLock;
    juce::ValueTree paths { "IRPaths" };
    std::array<Impulse, NUM_SLOTS> impulses;
    juce::Array<juce::File> folderFiles;
    std::unique_ptr<juce::FileChooser> exportFileChooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GuitarImpulseLoaderAudioProcessor)
};
