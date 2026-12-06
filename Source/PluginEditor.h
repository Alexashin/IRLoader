#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "components/SlotComponent.h"
#include "components/MainControlsComponent.h"
#include "components/CustomLookAndFeel.h"
#include "components/LayoutConstants.h"
class GuitarImpulseLoaderAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GuitarImpulseLoaderAudioProcessorEditor(GuitarImpulseLoaderAudioProcessor&);
    ~GuitarImpulseLoaderAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    CustomLookAndFeel customLookAndFeel;
    std::array<std::unique_ptr<SlotComponent>, GuitarImpulseLoaderAudioProcessor::NUM_SLOTS> slotComponents;
    std::unique_ptr<MainControlsComponent>         mainControls;
    std::unique_ptr<juce::Label> organizationLabel;
    std::unique_ptr<juce::Label> emailLabel;
    juce::TooltipWindow tooltipWindow { this, LayoutConstants::TOOLTIP_DELAY_MS };
    std::unique_ptr<juce::DialogWindow> missingFilesDialog;
    GuitarImpulseLoaderAudioProcessor::MissingFiles displayedMissing;
    unsigned displayedVersion = 0;
    bool initialSync = true;
    bool needsMissingFilesSync = true;

    void initializeComponents();
    void timerCallback() override;
    void updateMissingFilesDialog();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GuitarImpulseLoaderAudioProcessorEditor)
};
