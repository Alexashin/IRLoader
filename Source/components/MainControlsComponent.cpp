#include "MainControlsComponent.h"
MainControlsComponent::MainControlsComponent(GuitarImpulseLoaderAudioProcessor& processor,
    CustomLookAndFeel* lookAndFeelPtr)
    : audioProcessor(processor)
    , customLookAndFeel(lookAndFeelPtr)
{
    setupControls();
    applyCustomLookAndFeel();
    auto& state = audioProcessor.getParameters();
    gainAttachment.emplace(state, "gain", gainSlider);
    autoPhaseAttachment.emplace(state, "autoPhase", autoPhaseButton);
    phaseDirectionAttachment.emplace(state, "autoPhasePositive", phaseDirectionButton);
    updateGainValueDisplay();
    refreshPhaseDirection();
    refreshFolder();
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
    gainSlider.onValueChange = [this] { updateGainValueDisplay(); };
    addAndMakeVisible(gainSlider);
    gainLabel.setText("MAIN GAIN", juce::dontSendNotification);
    gainLabel.setJustificationType(juce::Justification::centred);
    gainLabel.setFont(juce::Font(juce::FontOptions(LayoutConstants::HEADER_FONT_SIZE, juce::Font::bold)));
    addAndMakeVisible(gainLabel);
    gainValueLabel.setJustificationType(juce::Justification::centred);
    gainValueLabel.setFont(juce::Font(juce::FontOptions(LayoutConstants::LABEL_FONT_SIZE)));
    addAndMakeVisible(gainValueLabel);
    autoPhaseButton.setButtonText("AUTO PHASE");
    addAndMakeVisible(autoPhaseButton);
    phaseDirectionButton.onStateChange = [this] { refreshPhaseDirection(); };
    addAndMakeVisible(phaseDirectionButton);
    irFolderEditor.onReturnKey = [this] { applyFolderText(); };
    irFolderEditor.onFocusLost = [this] { applyFolderText(); };
    addAndMakeVisible(irFolderEditor);
    const SafePointer<MainControlsComponent> component(this);
    irFolderBrowseButton.onClick = [this, component]
        {
            irFolderChooser = std::make_unique<juce::FileChooser>(
                "Select IR folder",
                audioProcessor.getLastBrowsedDirectory(),
                "*", true);
            irFolderChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                [component](const juce::FileChooser& chooser)
                {
                    if (component == nullptr)
                        return;
                    const auto directory = chooser.getResult();
                    component->irFolderChooser.reset();
                    if (directory.isDirectory())
                    {
                        component->audioProcessor.setLastBrowsedDirectory(directory);
                        component->audioProcessor.setGlobalIRFolder(directory);
                        component->refreshFolder();
                    }
                });
        };
    addAndMakeVisible(irFolderBrowseButton);
    exportButton.setTooltip("Export the current summed impulse response as a WAV file");
    exportButton.onClick = [this] { audioProcessor.exportSummedImpulse(); };
    addAndMakeVisible(exportButton);
    savePresetButton.onClick = [this, component]
        {
            presetChooser = std::make_unique<juce::FileChooser>(
                "Save Preset",
                GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder(),
                "*.xml");
            presetChooser->launchAsync(
                juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                    | juce::FileBrowserComponent::warnAboutOverwriting,
                [component](const juce::FileChooser& chooser)
                {
                    if (component == nullptr)
                        return;
                    const auto result = chooser.getResult();
                    component->presetChooser.reset();
                    if (result == juce::File())
                        return;
                    const auto file = result.withFileExtension("xml");
                    if (!component->audioProcessor.savePreset(file))
                        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                            "Save Preset", "Failed to save preset to:\n" + file.getFullPathName());
                });
        };
    addAndMakeVisible(savePresetButton);
    loadPresetButton.onClick = [this, component]
        {
            presetChooser = std::make_unique<juce::FileChooser>(
                "Load Preset",
                GuitarImpulseLoaderAudioProcessor::getDefaultPresetsFolder(),
                "*.xml");
            presetChooser->launchAsync(
                juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                [component](const juce::FileChooser& chooser)
                {
                    if (component == nullptr)
                        return;
                    const auto file = chooser.getResult();
                    component->presetChooser.reset();
                    if (file != juce::File() && !component->audioProcessor.loadPreset(file))
                        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                            "Load Preset", "Failed to load preset:\n" + file.getFullPathName()
                            + "\n\nMake sure the file is a valid IRLoader preset.");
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
void MainControlsComponent::refreshFolder()
{
    const auto folder = audioProcessor.getGlobalIRFolder();
    if (folder != displayedFolder)
    {
        displayedFolder = folder;
        irFolderEditor.setText(folder.getFullPathName(), juce::dontSendNotification);
    }
}

void MainControlsComponent::refreshPhaseDirection()
{
    phaseDirectionButton.setButtonText(phaseDirectionButton.getToggleState() ? "NORMAL" : "INVERTED");
}

void MainControlsComponent::applyFolderText()
{
    const auto path = irFolderEditor.getText().trim();
    if (!juce::File::isAbsolutePath(path))
        return;

    const juce::File folder(path);
    if (folder.isDirectory() && folder != displayedFolder)
    {
        audioProcessor.setGlobalIRFolder(folder);
        refreshFolder();
    }
}
