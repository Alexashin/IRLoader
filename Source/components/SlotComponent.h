#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "../ui/Controls.h"
#include "../ui/Knob.h"
#include "LayoutConstants.h"

class SlotComponent : public juce::Component
{
public:
    SlotComponent(GuitarImpulseLoaderAudioProcessor& processor, int slotIndex);
    ~SlotComponent() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void updateControls();
    void setAutomaticPhase(bool enabled);
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    const int slotIndex;
    juce::TextButton loadButton;
    ui::LedButton bypassButton{ "Bypass" };
    ui::LedButton soloButton{ "Solo" };
    ui::LedButton phaseButton{ juce::String() };
    juce::TextButton clearButton;
    juce::TextButton prevIRButton;
    juce::TextButton nextIRButton;
    juce::TextButton recentButton;
    ui::Knob volumeKnob, delayKnob, lowCutKnob, highCutKnob;
    juce::ComboBox irDropdown;
    juce::Array<juce::File> folderFiles;
    std::unique_ptr<juce::FileChooser> fileChooser;
    std::optional<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment, phaseAttachment;
    std::optional<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttachment,
        lowCutAttachment, highCutAttachment, delayAttachment;
    juce::Rectangle<int> captionArea;
    int dividerY = 0;
    void setupControls();
    void updateFileLabel();
    void updateBypassLook();
    void loadImpulse();
    void clearImpulse();
    void stepIR(int delta);
    void showRecentMenu();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlotComponent)
};
