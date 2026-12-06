#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "LayoutConstants.h"
#include "CustomLookAndFeel.h"
class SlotComponent : public juce::Component
{
public:
    SlotComponent(GuitarImpulseLoaderAudioProcessor& processor,
        int slotIndex,
        CustomLookAndFeel* lookAndFeel = nullptr);
    ~SlotComponent() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void updateControls();
    void setAutomaticPhase(bool enabled);
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    const int          slotIndex;
    CustomLookAndFeel* customLookAndFeel;
    juce::TextButton   loadButton;
    juce::ToggleButton bypassButton;
    juce::ToggleButton soloButton;
    juce::ToggleButton phaseButton;
    juce::TextButton   clearButton;
    juce::TextButton prevIRButton{ "<" };
    juce::TextButton nextIRButton{ ">" };
    juce::TextButton recentButton{ "Recent" };
    juce::Slider volumeSlider;
    juce::Slider lowCutSlider;
    juce::Slider highCutSlider;
    juce::Slider delaySlider;
    juce::Label fileLabel;
    juce::Label volumeLabel;
    juce::Label lowCutLabel;
    juce::Label highCutLabel;
    juce::Label delayLabel;
    juce::ComboBox irDropdown;
    juce::Label    irDropdownLabel;
    juce::Array<juce::File> folderFiles;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::optional<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment, phaseAttachment;
    std::optional<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttachment,
        lowCutAttachment, highCutAttachment, delayAttachment;
    void setupControls();
    void updateFileLabel();
    void loadImpulse();
    void clearImpulse();
    void applyCustomLookAndFeel();
    void stepIR(int delta);
    void showRecentMenu();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlotComponent)
};
