#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "LayoutConstants.h"
#include "CustomLookAndFeel.h"
class SlotComponent : public juce::Component,
    public juce::ChangeListener
{
public:
    SlotComponent(GuitarImpulseLoaderAudioProcessor& processor,
        int slotIndex,
        CustomLookAndFeel* lookAndFeel = nullptr);
    ~SlotComponent() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    void updateFileLabel();
    void loadImpulse();
    void clearImpulse();
    void updateControls();
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    juce::TextButton& getLoadButton()    noexcept { return loadButton; }
    juce::ToggleButton& getBypassButton()  noexcept { return bypassButton; }
    juce::ToggleButton& getPhaseButton()   noexcept { return phaseButton; }
    juce::TextButton& getClearButton()   noexcept { return clearButton; }
    juce::Slider& getVolumeSlider()  noexcept { return volumeSlider; }
    juce::Slider& getLowCutSlider()  noexcept { return lowCutSlider; }
    juce::Slider& getHighCutSlider() noexcept { return highCutSlider; }
    juce::Slider& getDelaySlider()   noexcept { return delaySlider; }
    juce::Label& getFileLabel()     noexcept { return fileLabel; }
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
    std::unique_ptr<juce::FileChooser> fileChooser;
    void setupControls();
    void refreshIRDropdown();
    void applyCustomLookAndFeel();
    void updateUIFromParameters();
    void stepIR(int delta);
    void showRecentMenu();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SlotComponent)
};
