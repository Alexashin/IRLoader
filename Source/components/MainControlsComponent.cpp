#include "MainControlsComponent.h"
#include "../PluginEditor.h"
MainControlsComponent::MainControlsComponent(GuitarImpulseLoaderAudioProcessor& processor,
    CustomLookAndFeel* lookAndFeelPtr)
    : audioProcessor(processor)
    , customLookAndFeel(lookAndFeelPtr)
{
    setupControls();
    applyCustomLookAndFeel();
}
MainControlsComponent::~MainControlsComponent()
{
    if (customLookAndFeel)
        for (auto* c : getChildren())
            c->setLookAndFeel(nullptr);
}
void MainControlsComponent::setupControls()
{
    gainSlider.setSliderStyle(juce::Slider::Rotary);
    gainSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 80, 25);
    gainSlider.setRange(LayoutConstants::GAIN_DB_MIN, LayoutConstants::GAIN_DB_MAX, 0.1);
    gainSlider.setSkewFactorFromMidPoint(-6.0);
    gainSlider.setValue(juce::Decibels::gainToDecibels(audioProcessor.getGlobalGain()),
        juce::dontSendNotification);
    gainSlider.onValueChange = [this]
        {
            audioProcessor.setGlobalGain(
                juce::Decibels::decibelsToGain((float)gainSlider.getValue()));
            updateGainValueDisplay();
        };
    addAndMakeVisible(gainSlider);
    gainLabel.setText("MAIN GAIN", juce::dontSendNotification);
    gainLabel.setJustificationType(juce::Justification::centred);
    gainLabel.setFont(juce::Font(LayoutConstants::HEADER_FONT_SIZE, juce::Font::bold));
    addAndMakeVisible(gainLabel);
    gainValueLabel.setJustificationType(juce::Justification::centred);
    gainValueLabel.setFont(juce::Font(LayoutConstants::LABEL_FONT_SIZE));
    addAndMakeVisible(gainValueLabel);
    updateGainValueDisplay();
    autoPhaseButton.setButtonText("AUTO PHASE");
    autoPhaseButton.setToggleState(audioProcessor.getAutoPhaseEnabled(), juce::dontSendNotification);
    autoPhaseButton.onClick = [this]
        {
            audioProcessor.setAutoPhaseEnabled(autoPhaseButton.getToggleState());
        };
    addAndMakeVisible(autoPhaseButton);
    auto updatePhaseDirText = [this]
        {
            phaseDirectionButton.setButtonText(
                audioProcessor.getAutoPhasePositive() ? "NORMAL" : "INVERTED");
        };
    updatePhaseDirText();
    phaseDirectionButton.onClick = [this, updatePhaseDirText]
        {
            audioProcessor.setAutoPhasePositive(!audioProcessor.getAutoPhasePositive());
            updatePhaseDirText();
        };
    addAndMakeVisible(phaseDirectionButton);
    irFolderEditor.setReadOnly(false);
    irFolderEditor.setText(audioProcessor.getGlobalIRFolder().getFullPathName());
    irFolderEditor.onTextChange = [this]
        {
            juce::File f(irFolderEditor.getText());
            if (f.isDirectory())
                audioProcessor.setGlobalIRFolder(f);
        };
    addAndMakeVisible(irFolderEditor);
    irFolderBrowseButton.onClick = [this]
        {
            irFolderChooser = std::make_unique<juce::FileChooser>(
                "Select IR folder",
                audioProcessor.getLastBrowsedDirectory(),
                "*", true);
            irFolderChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [this](const juce::FileChooser& fc)
                {
                    auto result = fc.getResult();
                    if (result.isDirectory())
                        audioProcessor.setLastBrowsedDirectory(result);
                    if (result.isDirectory())
                    {
                        irFolderEditor.setText(result.getFullPathName());
                        audioProcessor.setGlobalIRFolder(result);
                    }
                    irFolderChooser.reset();
                });
        };
    addAndMakeVisible(irFolderBrowseButton);
    exportButton.setTooltip("Export the current summed impulse response as a WAV file");
    exportButton.onClick = [this] { audioProcessor.exportSummedImpulse(); };
    addAndMakeVisible(exportButton);
    savePresetButton.onClick = [this]
        {
            presetChooser = std::make_unique<juce::FileChooser>(
                "Save Preset",
                GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder(),
                "*.xml");
            presetChooser->launchAsync(
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [this](const juce::FileChooser& fc)
                {
                    auto file = fc.getResult().withFileExtension("xml");
                    if (file != juce::File{})
                    {
                        if (!audioProcessor.savePreset(file))
                            juce::AlertWindow::showMessageBoxAsync(
                                juce::AlertWindow::WarningIcon,
                                "Save Preset",
                                "Failed to save preset to:\n" + file.getFullPathName());
                    }
                    presetChooser.reset();
                });
        };
    addAndMakeVisible(savePresetButton);
    loadPresetButton.onClick = [this]
        {
            presetChooser = std::make_unique<juce::FileChooser>(
                "Load Preset",
                GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder(),
                "*.xml");
            presetChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [this](const juce::FileChooser& fc)
                {
                    auto file = fc.getResult();
                    if (file.existsAsFile())
                    {
                        if (audioProcessor.loadPreset(file))
                        {
                            if (auto* editor = dynamic_cast<GuitarImpulseLoaderAudioProcessorEditor*> (
                                audioProcessor.getActiveEditor()))
                                editor->refreshAllComponents();
                            else
                                refreshFromProcessor();
                        }
                        else
                        {
                            juce::AlertWindow::showMessageBoxAsync(
                                juce::AlertWindow::WarningIcon,
                                "Load Preset",
                                "Failed to load preset:\n" + file.getFullPathName()
                                + "\n\nMake sure the file is a valid IRLoader preset.");
                        }
                    }
                    presetChooser.reset();
                });
        };
    addAndMakeVisible(loadPresetButton);
}
void MainControlsComponent::applyCustomLookAndFeel()
{
    if (customLookAndFeel)
        for (auto* c : getChildren())
            c->setLookAndFeel(customLookAndFeel);
}
void MainControlsComponent::resized()
{
    auto area = getLocalBounds().reduced(LayoutConstants::PADDING);
    auto phaseArea = area.removeFromLeft(LayoutConstants::PHASE_CONTROLS_WIDTH);
    autoPhaseButton.setBounds(phaseArea.removeFromTop(LayoutConstants::COMPONENT_HEIGHT).reduced(LayoutConstants::PADDING));
    phaseDirectionButton.setBounds(phaseArea.removeFromTop(LayoutConstants::COMPONENT_HEIGHT).reduced(LayoutConstants::PADDING));
    auto gainArea = area.removeFromRight(LayoutConstants::GAIN_CONTROL_WIDTH);
    gainSlider.setBounds(gainArea.removeFromTop(100).reduced(LayoutConstants::PADDING));
    gainLabel.setBounds(gainArea.removeFromTop(40));
    gainValueLabel.setBounds(gainArea.removeFromTop(LayoutConstants::COMPONENT_HEIGHT).reduced(2));
    auto folderRow = area.removeFromTop(LayoutConstants::COMPONENT_HEIGHT);
    irFolderEditor.setBounds(folderRow.removeFromLeft(folderRow.getWidth() - 40).reduced(2));
    irFolderBrowseButton.setBounds(folderRow.reduced(2));
    auto presetRow = area.removeFromTop(LayoutConstants::COMPONENT_HEIGHT);
    const int btnW = presetRow.getWidth() / 3;
    savePresetButton.setBounds(presetRow.removeFromLeft(btnW).reduced(LayoutConstants::PADDING));
    loadPresetButton.setBounds(presetRow.removeFromLeft(btnW).reduced(LayoutConstants::PADDING));
    exportButton.setBounds(presetRow.reduced(LayoutConstants::PADDING));
}
void MainControlsComponent::updateGainValueDisplay()
{
    const double db = gainSlider.getValue();
    gainValueLabel.setText(juce::String(db, 1) + " dB", juce::dontSendNotification);
}
void MainControlsComponent::refreshFromProcessor()
{
    gainSlider.setValue(juce::Decibels::gainToDecibels(audioProcessor.getGlobalGain()),
        juce::dontSendNotification);
    updateGainValueDisplay();
    autoPhaseButton.setToggleState(audioProcessor.getAutoPhaseEnabled(), juce::dontSendNotification);
    phaseDirectionButton.setButtonText(audioProcessor.getAutoPhasePositive() ? "NORMAL" : "INVERTED");
    irFolderEditor.setText(audioProcessor.getGlobalIRFolder().getFullPathName(),
        juce::dontSendNotification);
}
