#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "components/SlotComponent.h"
#include "components/MainControlsComponent.h"
#include "components/CustomLookAndFeel.h"
#include "components/LayoutConstants.h"
class GuitarImpulseLoaderAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit GuitarImpulseLoaderAudioProcessorEditor(GuitarImpulseLoaderAudioProcessor&);
    ~GuitarImpulseLoaderAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    CustomLookAndFeel* getCustomLookAndFeel() { return &customLookAndFeel; }
    MainControlsComponent* getMainControlsComponent() { return mainControls.get(); }
    std::array<SlotComponent*, 4> getSlotComponents();
    void refreshAllComponents();
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    CustomLookAndFeel customLookAndFeel;
    std::array<std::unique_ptr<SlotComponent>, 4> slotComponents;
    std::unique_ptr<MainControlsComponent>         mainControls;
    std::unique_ptr<juce::Label> organizationLabel;
    std::unique_ptr<juce::Label> emailLabel;
    void initializeComponents();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GuitarImpulseLoaderAudioProcessorEditor)
};
