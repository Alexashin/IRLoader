#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "LayoutConstants.h"
#include "CustomLookAndFeel.h"
class GuitarImpulseLoaderAudioProcessorEditor;
class MainControlsComponent : public juce::Component
{
public:
    MainControlsComponent(GuitarImpulseLoaderAudioProcessor& processor,
        CustomLookAndFeel* lookAndFeel = nullptr);
    ~MainControlsComponent() override;
    void resized() override;
    void updateGainValueDisplay();
    juce::TextEditor& getIRFolderEditor() { return irFolderEditor; }
    juce::TextButton& getIRFolderBrowseButton() { return irFolderBrowseButton; }
    juce::Slider& getGainSlider() { return gainSlider; }
    juce::Label& getGainLabel() { return gainLabel; }
    juce::Label& getGainValueLabel() { return gainValueLabel; }
    void refreshFromProcessor();
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    CustomLookAndFeel* customLookAndFeel;
    juce::Slider gainSlider;
    juce::Label  gainLabel;
    juce::Label  gainValueLabel;
    juce::ToggleButton autoPhaseButton;
    juce::ToggleButton phaseDirectionButton;
    juce::TextEditor irFolderEditor;
    juce::TextButton irFolderBrowseButton{ "..." };
    juce::TextButton exportButton{ "EXPORT IR" };
    std::unique_ptr<juce::FileChooser> irFolderChooser;
    juce::TextButton savePresetButton{ "Save Preset" };
    juce::TextButton loadPresetButton{ "Load Preset" };
    std::unique_ptr<juce::FileChooser> presetChooser;
    void setupControls();
    void applyCustomLookAndFeel();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainControlsComponent)
};
