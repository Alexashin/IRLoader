#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "../ui/Controls.h"
#include "../ui/Knob.h"
#include "LayoutConstants.h"

// Шапка (знак, название, пресеты, экспорт) и общая полоса (папка IR, автофаза, общий уровень).
class MainControlsComponent : public juce::Component
{
public:
    explicit MainControlsComponent(GuitarImpulseLoaderAudioProcessor& processor);
    void resized() override;
    void paint(juce::Graphics&) override;
    void refreshFolder();
private:
    GuitarImpulseLoaderAudioProcessor& audioProcessor;
    std::unique_ptr<juce::Drawable> mark;
    ui::Knob gainKnob;
    ui::LedButton autoPhaseButton;
    ui::SegmentedControl phaseDirection;
    ui::SegmentedControl lengthSelector;
    juce::TextEditor irFolderEditor;
    juce::TextButton irFolderBrowseButton;
    juce::TextButton exportButton;
    juce::TextButton savePresetButton;
    juce::TextButton loadPresetButton;
    std::unique_ptr<juce::FileChooser> irFolderChooser;
    std::unique_ptr<juce::FileChooser> presetChooser;
    juce::File displayedFolder;
    std::optional<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::optional<juce::AudioProcessorValueTreeState::ButtonAttachment> autoPhaseAttachment;
    std::optional<juce::ParameterAttachment> phaseDirectionAttachment;
    void applyFolderText();
    void setupControls();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainControlsComponent)
};
