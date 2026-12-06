#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "SlotParams.h"
#include "components/MissingFilesWindow.h"
class GuitarImpulseLoaderAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int    NUM_SLOTS = 4;
    static constexpr double MAX_IMPULSE_SECONDS = 0.1;
    static constexpr int    MAX_IMPULSE_SAMPLES = 262144;
    static constexpr float  MAX_DELAY_SECONDS = 1.0f;
    GuitarImpulseLoaderAudioProcessor();
    ~GuitarImpulseLoaderAudioProcessor() override;
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override;
    bool  acceptsMidi()  const override { return false; }
    bool  producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int  getNumPrograms()  override { return 1; }
    int  getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;
    bool loadImpulse(int slotIndex, const juce::File& file);
    void clearImpulse(int slotIndex);
    void updateConvolution();
    void exportSummedImpulse();
    const SlotParams& getSlot(int i) const noexcept { return slots[i]; }
    void setSlotBypassed(int i, bool v);
    void setSlotVolume(int i, float gainLinear);
    void setSlotPhaseInverted(int i, bool v);
    void setSlotLowCut(int i, float hz);
    void setSlotHighCut(int i, float hz);
    void setSlotDelay(int i, float seconds);
    void soloSlot(int i);
    void clearSolo();
    int  getSoloedSlot() const noexcept { return soloedSlot; }
    void addRecentIR(int slotIndex, const juce::File& file);
    juce::Array<juce::File> getRecentIRs(int slotIndex) const;
    float getGlobalGain()       const noexcept { return globalGain; }
    void  setGlobalGain(float g);
    bool  getAutoPhaseEnabled()  const noexcept { return autoPhaseEnabled; }
    void  setAutoPhaseEnabled(bool v);
    bool  getAutoPhasePositive() const noexcept { return autoPhasePositive; }
    void  setAutoPhasePositive(bool v);
    void              setGlobalIRFolder(const juce::File& directory);
    juce::File        getGlobalIRFolder() const;
    juce::Array<juce::File> getIRFilesInGlobalFolder() const;
    void addGlobalIRFolderListener(juce::ChangeListener* l);
    void removeGlobalIRFolderListener(juce::ChangeListener* l);
    void       setLastBrowsedDirectory(const juce::File& dir);
    juce::File getLastBrowsedDirectory() const;
    void checkAndReloadMissingFiles(std::function<void()> completionCallback = nullptr);
    bool savePreset(const juce::File& file) const;
    bool loadPreset(const juce::File& file);
    static juce::File getDefaultPresetsFolder();
private:
    struct SlotEngine
    {
        juce::dsp::Convolution convolution;
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
            juce::dsp::IIR::Coefficients<float>> lowCutFilter;
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
            juce::dsp::IIR::Coefficients<float>> highCutFilter;
        juce::dsp::DelayLine<float> delayLine;
        juce::AudioBuffer<float> scratchBuffer;
        bool detectedPositivePolarity = true;
    };
    juce::File lastBrowsedDirectory;
    std::array<SlotEngine, NUM_SLOTS> slotEngines;
    juce::AudioBuffer<float> mixBuffer;
    SlotParams slots[NUM_SLOTS];
    int soloedSlot = -1;
    float globalGain = juce::Decibels::decibelsToGain(-13.0f);
    bool  autoPhaseEnabled = true;
    bool  autoPhasePositive = true;
    bool isLoading = false;
    std::function<void()> missingFilesCompletionCallback;
    std::unique_ptr<juce::FileChooser> exportFileChooser;
    juce::File globalIRFolder;
    mutable juce::CriticalSection globalIRMutex;
    juce::ListenerList<juce::ChangeListener> globalIRListeners;
    juce::ValueTree state{ "PluginState" };
    void updateState();
    void loadFromState();
    void loadAvailableImpulses();
    void loadSlotConvolution(int slotIndex);
    void refreshSlotEngineParams(int slotIndex);
    void applySlotProcessing(juce::AudioBuffer<float>& buffer,
        double sampleRate,
        const SlotParams& params) const;
    bool detectImpulsePolarity(const juce::AudioBuffer<float>& buffer) const;
    juce::AudioBuffer<float> buildProcessedSummedImpulse() const;
    void showMissingFilesDialog(const juce::StringArray& missingFiles,
        const juce::StringArray& slotNames,
        const juce::Array<int>& slotIndices,
        std::function<void()>    completionCallback);
    static juce::File getPreferencesFile();
    mutable std::unique_ptr<juce::PropertiesFile> prefs;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GuitarImpulseLoaderAudioProcessor)
};
