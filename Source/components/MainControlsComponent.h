#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "LayoutConstants.h"
#include "CustomLookAndFeel.h"
class MainControlsComponent : public juce::Component
{
public:
    MainControlsComponent(GuitarImpulseLoaderAudioProcessor& processor,
        CustomLookAndFeel* lookAndFeel = nullptr);
    ~MainControlsComponent() override;
    void resized() override;
    void refreshFolder();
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
    juce::File displayedFolder;
    std::optional<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::optional<juce::AudioProcessorValueTreeState::ButtonAttachment> autoPhaseAttachment, phaseDirectionAttachment;
    void updateGainValueDisplay();
    void refreshPhaseDirection();
    void applyFolderText();
    void setupControls();
    void applyCustomLookAndFeel();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainControlsComponent)
};
