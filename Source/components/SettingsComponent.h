#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "LayoutConstants.h"
#include "CustomLookAndFeel.h"
class SettingsComponent : public juce::Component
{
public:
    SettingsComponent(GuitarImpulseLoaderAudioProcessor& processor,
                      CustomLookAndFeel* lookAndFeel = nullptr)
        : audioProcessor(processor), customLookAndFeel(lookAndFeel)
    {
        setOpaque(true);
        autoPhaseButton.setButtonText("AUTO PHASE");
        autoPhaseButton.setToggleState(audioProcessor.autoPhaseEnabled, juce::dontSendNotification);
        autoPhaseButton.onClick = [this]
        {
            audioProcessor.autoPhaseEnabled = autoPhaseButton.getToggleState();
            audioProcessor.updateConvolution();
            audioProcessor.updateState();
        };
        addAndMakeVisible(autoPhaseButton);
        phaseDirectionButton.setButtonText(audioProcessor.autoPhasePositive ? "NORMAL" : "INVERTED");
        phaseDirectionButton.onClick = [this]
        {
            audioProcessor.autoPhasePositive = !audioProcessor.autoPhasePositive;
            phaseDirectionButton.setButtonText(audioProcessor.autoPhasePositive ? "NORMAL" : "INVERTED");
            if (audioProcessor.autoPhaseEnabled)
            {
                audioProcessor.updateConvolution();
                audioProcessor.updateState();
            }
        };
        addAndMakeVisible(phaseDirectionButton);
        if (customLookAndFeel)
        {
            autoPhaseButton.setLookAndFeel(customLookAndFeel);
            phaseDirectionButton.setLookAndFeel(customLookAndFeel);
        }
    }
    ~SettingsComponent() override
    {
        if (customLookAndFeel)
        {
            autoPhaseButton.setLookAndFeel(nullptr);
            phaseDirectionButton.setLookAndFeel(nullptr);
        }
    }
    void paint(juce::Graphics& g) override
    {
        g.fillAll(LayoutConstants::BACKGROUND_COLOR);
        g.setColour(LayoutConstants::SLOT_BORDER_COLOR);
        g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(2.0f), 6.0f, 1.0f);
    }
    void resized() override
    {
        auto bounds = getLocalBounds().reduced(10);
        autoPhaseButton.setBounds(bounds.removeFromTop(LayoutConstants::COMPONENT_HEIGHT));
        bounds.removeFromTop(8);
        phaseDirectionButton.setBounds(bounds.removeFromTop(LayoutConstants::COMPONENT_HEIGHT));
    }
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    CustomLookAndFeel* customLookAndFeel;
    juce::ToggleButton autoPhaseButton;
    juce::ToggleButton phaseDirectionButton;
};
