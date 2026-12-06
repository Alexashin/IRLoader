#include "SlotComponent.h"
SlotComponent::SlotComponent(GuitarImpulseLoaderAudioProcessor& processor,
    int slotIdx,
    CustomLookAndFeel* lookAndFeelPtr)
    : audioProcessor(processor)
    , slotIndex(slotIdx)
    , customLookAndFeel(lookAndFeelPtr)
{
    jassert(juce::isPositiveAndBelow(slotIndex, GuitarImpulseLoaderAudioProcessor::NUM_SLOTS));
    setupControls();
    applyCustomLookAndFeel();
    auto& state = audioProcessor.getParameters();
    const auto id = [this](juce::StringRef key)
    {
        return GuitarImpulseLoaderAudioProcessor::slotParameterID(slotIndex, key);
    };
    bypassAttachment.emplace(state, id("bypass"), bypassButton);
    phaseAttachment.emplace(state, id("phase"), phaseButton);
    volumeAttachment.emplace(state, id("volume"), volumeSlider);
    lowCutAttachment.emplace(state, id("lowcut"), lowCutSlider);
    highCutAttachment.emplace(state, id("highcut"), highCutSlider);
    delayAttachment.emplace(state, id("delay"), delaySlider);
    updateControls();
    setAutomaticPhase(audioProcessor.getAutoPhaseEnabled());
}
SlotComponent::~SlotComponent()
{
    fileChooser.reset();
    if (customLookAndFeel)
        for (auto* c : getChildren())
            c->setLookAndFeel(nullptr);
}
void SlotComponent::setupControls()
{
    loadButton.setButtonText("LOAD IR " + juce::String(slotIndex + 1));
    loadButton.onClick = [this] { loadImpulse(); };
    addAndMakeVisible(loadButton);
    clearButton.setButtonText("CLEAR");
    clearButton.onClick = [this] { clearImpulse(); };
    clearButton.setEnabled(false);
    addAndMakeVisible(clearButton);
    bypassButton.setButtonText("Bypass");
    addAndMakeVisible(bypassButton);
    soloButton.setButtonText("Solo");
    soloButton.setClickingTogglesState(false);
    soloButton.onClick = [this] { audioProcessor.soloSlot(slotIndex); };
    addAndMakeVisible(soloButton);
    phaseButton.setButtonText("Phase");
    phaseButton.setTooltip("Invert the slot phase");
    addAndMakeVisible(phaseButton);
    prevIRButton.onClick = [this] { stepIR(-1); };
    nextIRButton.onClick = [this] { stepIR(+1); };
    addAndMakeVisible(prevIRButton);
    addAndMakeVisible(nextIRButton);
    recentButton.onClick = [this] { showRecentMenu(); };
    addAndMakeVisible(recentButton);
    volumeSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    volumeSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    volumeLabel.setText("VOLUME (dB)", juce::dontSendNotification);
    volumeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(volumeSlider);
    addAndMakeVisible(volumeLabel);
    delaySlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    delaySlider.setTextValueSuffix(" ms");
    delaySlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    delayLabel.setText("Offset", juce::dontSendNotification);
    delayLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(delaySlider);
    addAndMakeVisible(delayLabel);
    lowCutSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    lowCutSlider.setTextValueSuffix(" Hz");
    lowCutSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    lowCutLabel.setText("LOW CUT", juce::dontSendNotification);
    lowCutLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lowCutSlider);
    addAndMakeVisible(lowCutLabel);
    highCutSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    highCutSlider.setTextValueSuffix(" Hz");
    highCutSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    highCutLabel.setText("HIGH CUT", juce::dontSendNotification);
    highCutLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(highCutSlider);
    addAndMakeVisible(highCutLabel);
    fileLabel.setText("No file loaded", juce::dontSendNotification);
    fileLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(fileLabel);
    irDropdownLabel.setText("Folder:", juce::dontSendNotification);
    irDropdownLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(irDropdownLabel);
    irDropdown.onChange = [this]
    {
        const int index = irDropdown.getSelectedId() - 1;
        if (juce::isPositiveAndBelow(index, folderFiles.size()))
        {
            audioProcessor.loadImpulse(slotIndex, folderFiles[index]);
            updateFileLabel();
        }
    };
    addAndMakeVisible(irDropdown);
}
void SlotComponent::applyCustomLookAndFeel()
{
    if (customLookAndFeel)
        for (auto* c : getChildren())
            c->setLookAndFeel(customLookAndFeel);
}
void SlotComponent::resized()
{
    auto bounds = getLocalBounds().reduced(LayoutConstants::SLOT_PADDING);
    loadButton.setBounds(bounds.removeFromTop(LayoutConstants::SLOT_BUTTON_HEIGHT).reduced(2));
    auto row1 = bounds.removeFromTop(LayoutConstants::SLOT_CHECKBOX_HEIGHT);
    const int third = row1.getWidth() / 3;
    bypassButton.setBounds(row1.removeFromLeft(third).reduced(2));
    soloButton.setBounds(row1.removeFromLeft(third).reduced(2));
    phaseButton.setBounds(row1.reduced(2));
    auto firstSliderRow = bounds.removeFromTop(LayoutConstants::SLOT_ROW_HEIGHT);
    auto volumeArea = firstSliderRow.removeFromLeft(firstSliderRow.getWidth() / 2);
    volumeSlider.setBounds(volumeArea.removeFromTop(LayoutConstants::SLOT_ROTARY_HEIGHT).reduced(3));
    volumeLabel.setBounds(volumeArea.removeFromTop(LayoutConstants::SLOT_LABEL_HEIGHT).reduced(1));
    delaySlider.setBounds(firstSliderRow.removeFromTop(LayoutConstants::SLOT_ROTARY_HEIGHT).reduced(3));
    delayLabel.setBounds(firstSliderRow.removeFromTop(LayoutConstants::SLOT_LABEL_HEIGHT).reduced(1));
    auto secondSliderRow = bounds.removeFromTop(LayoutConstants::SLOT_ROW_HEIGHT);
    auto lowCutArea = secondSliderRow.removeFromLeft(secondSliderRow.getWidth() / 2);
    lowCutSlider.setBounds(lowCutArea.removeFromTop(LayoutConstants::SLOT_ROTARY_HEIGHT).reduced(3));
    lowCutLabel.setBounds(lowCutArea.removeFromTop(LayoutConstants::SLOT_LABEL_HEIGHT).reduced(1));
    highCutSlider.setBounds(secondSliderRow.removeFromTop(LayoutConstants::SLOT_ROTARY_HEIGHT).reduced(3));
    highCutLabel.setBounds(secondSliderRow.removeFromTop(LayoutConstants::SLOT_LABEL_HEIGHT).reduced(1));
    fileLabel.setBounds(bounds.removeFromTop(LayoutConstants::SLOT_FILE_LABEL_HEIGHT).reduced(2));
    auto navRow = bounds.removeFromTop(LayoutConstants::SLOT_CLEAR_BUTTON_HEIGHT);
    const int navBtn = navRow.getWidth() / 5;
    prevIRButton.setBounds(navRow.removeFromLeft(navBtn).reduced(2));
    nextIRButton.setBounds(navRow.removeFromLeft(navBtn).reduced(2));
    recentButton.setBounds(navRow.reduced(2));
    auto dropdownRow = bounds.removeFromTop(LayoutConstants::SLOT_CLEAR_BUTTON_HEIGHT);
    irDropdownLabel.setBounds(dropdownRow.removeFromLeft(55).reduced(2));
    irDropdown.setBounds(dropdownRow.reduced(2));
    clearButton.setBounds(bounds.removeFromTop(LayoutConstants::SLOT_CLEAR_BUTTON_HEIGHT).reduced(2));
}
void SlotComponent::paint(juce::Graphics& g)
{
    if (audioProcessor.getSoloedSlot() == slotIndex)
    {
        g.setColour(LayoutConstants::ACCENT_COLOR.withAlpha(0.15f));
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
    }
    g.setColour(audioProcessor.getSoloedSlot() == slotIndex
        ? LayoutConstants::ACCENT_COLOR
        : LayoutConstants::SLOT_BORDER_COLOR);
    g.drawRoundedRectangle(getLocalBounds().toFloat(), 5.0f, 2.0f);
}
void SlotComponent::updateFileLabel()
{
    const auto file = audioProcessor.getSlot(slotIndex).impulseFile;
    const bool hasFile = file != juce::File();
    fileLabel.setText(hasFile ? file.getFileName() : "File is not selected", juce::dontSendNotification);
    fileLabel.setTooltip(hasFile ? file.getFullPathName() : "Click 'Load IR' to select impulse file");
    clearButton.setEnabled(hasFile);
    irDropdown.setSelectedId(folderFiles.indexOf(file) + 1, juce::dontSendNotification);
}

void SlotComponent::loadImpulse()
{
    fileChooser = std::make_unique<juce::FileChooser>(
        "Select Impulse File", audioProcessor.getLastBrowsedDirectory(), "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    const SafePointer<SlotComponent> component(this);
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [component](const juce::FileChooser& chooser)
        {
            if (component == nullptr)
                return;
            const auto file = chooser.getResult();
            component->fileChooser.reset();
            if (file.existsAsFile())
            {
                component->audioProcessor.setLastBrowsedDirectory(file.getParentDirectory());
                if (component->audioProcessor.loadImpulse(component->slotIndex, file))
                    component->updateFileLabel();
            }
        });
}

void SlotComponent::clearImpulse()
{
    audioProcessor.clearImpulse(slotIndex);
    updateFileLabel();
}

void SlotComponent::updateControls()
{
    auto files = audioProcessor.getIRFilesInGlobalFolder();
    if (files != folderFiles)
    {
        folderFiles = std::move(files);
        irDropdown.clear(juce::dontSendNotification);
        for (int i = 0; i < folderFiles.size(); ++i)
            irDropdown.addItem(folderFiles[i].getFileName(), i + 1);
    }
    irDropdown.setEnabled(!folderFiles.isEmpty());
    prevIRButton.setEnabled(folderFiles.size() > 1);
    nextIRButton.setEnabled(folderFiles.size() > 1);
    soloButton.setToggleState(audioProcessor.getSoloedSlot() == slotIndex, juce::dontSendNotification);
    updateFileLabel();
    repaint();
}

void SlotComponent::setAutomaticPhase(bool enabled)
{
    if (phaseButton.isEnabled() != enabled)
        return;

    phaseButton.setEnabled(!enabled);
    phaseButton.setButtonText(enabled ? "Auto" : "Phase");
    phaseButton.setTooltip(enabled ? "Phase is controlled by Auto Phase" : "Invert the slot phase");
}

void SlotComponent::stepIR(int delta)
{
    if (folderFiles.isEmpty())
        return;

    const int size = folderFiles.size();
    const int current = irDropdown.getSelectedId() - 1;
    const int next = current >= 0 ? (current + delta + size) % size : (delta > 0 ? 0 : size - 1);
    audioProcessor.loadImpulse(slotIndex, folderFiles[next]);
    updateFileLabel();
}

void SlotComponent::showRecentMenu()
{
    auto recents = audioProcessor.getRecentIRs(slotIndex);
    if (recents.isEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::InfoIcon, "Recent IRs", "No recent files for this slot yet.");
        return;
    }
    juce::PopupMenu menu;
    menu.addSectionHeader("Recent IRs - Slot " + juce::String(slotIndex + 1));
    for (int i = 0; i < recents.size(); ++i)
        menu.addItem(i + 1, recents[i].getFileName());

    const SafePointer<SlotComponent> component(this);
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(recentButton),
        [component, recents = std::move(recents)](int result)
        {
            if (component == nullptr || result <= 0 || result > recents.size())
                return;
            const auto& file = recents[result - 1];
            if (component->audioProcessor.loadImpulse(component->slotIndex, file))
                component->updateFileLabel();
            else
                juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Recent IRs",
                    "Could not load:\n" + file.getFullPathName());
        });
}
