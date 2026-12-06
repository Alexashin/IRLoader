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
    updateUIFromParameters();
    audioProcessor.addGlobalIRFolderListener(this);
}
SlotComponent::~SlotComponent()
{
    fileChooser.reset();
    audioProcessor.removeGlobalIRFolderListener(this);
    if (customLookAndFeel)
        for (auto* c : getChildren())
            c->setLookAndFeel(nullptr);
}
void SlotComponent::setupControls()
{
    const auto& slot = audioProcessor.getSlot(slotIndex);
    loadButton.setButtonText("LOAD IR " + juce::String(slotIndex + 1));
    loadButton.onClick = [this] { loadImpulse(); };
    addAndMakeVisible(loadButton);
    clearButton.setButtonText("CLEAR");
    clearButton.onClick = [this] { clearImpulse(); };
    clearButton.setEnabled(false);
    addAndMakeVisible(clearButton);
    bypassButton.setButtonText("Bypass");
    bypassButton.setToggleState(slot.bypassed, juce::dontSendNotification);
    bypassButton.setClickingTogglesState(true);
    bypassButton.onClick = [this]
        {
            audioProcessor.setSlotBypassed(slotIndex, bypassButton.getToggleState());
        };
    addAndMakeVisible(bypassButton);
    soloButton.setButtonText("Solo");
    soloButton.setClickingTogglesState(false);
    soloButton.onClick = [this]
        {
            audioProcessor.soloSlot(slotIndex);
            if (auto* editor = audioProcessor.getActiveEditor())
                if (auto* e = dynamic_cast<juce::AudioProcessorEditor*> (editor))
                    for (auto* c : e->getChildren())
                        if (auto* sc = dynamic_cast<SlotComponent*> (c))
                            sc->updateControls();
        };
    addAndMakeVisible(soloButton);
    phaseButton.setButtonText("Phase");
    phaseButton.setToggleState(slot.phaseInverted, juce::dontSendNotification);
    phaseButton.setClickingTogglesState(true);
    phaseButton.onClick = [this]
        {
            audioProcessor.setSlotPhaseInverted(slotIndex, phaseButton.getToggleState());
        };
    addAndMakeVisible(phaseButton);
    prevIRButton.onClick = [this] { stepIR(-1); };
    nextIRButton.onClick = [this] { stepIR(+1); };
    addAndMakeVisible(prevIRButton);
    addAndMakeVisible(nextIRButton);
    recentButton.onClick = [this] { showRecentMenu(); };
    addAndMakeVisible(recentButton);
    volumeSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    volumeSlider.setRange(LayoutConstants::GAIN_DB_MIN, LayoutConstants::GAIN_DB_MAX, 0.1);
    volumeSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    volumeSlider.setSkewFactorFromMidPoint(-6.0);
    volumeSlider.setValue(juce::Decibels::gainToDecibels(slot.volume), juce::dontSendNotification);
    volumeSlider.onValueChange = [this]
        {
            audioProcessor.setSlotVolume(slotIndex,
                juce::Decibels::decibelsToGain((float)volumeSlider.getValue()));
        };
    volumeLabel.setText("VOLUME (dB)", juce::dontSendNotification);
    volumeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(volumeSlider);
    addAndMakeVisible(volumeLabel);
    delaySlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    delaySlider.setRange(LayoutConstants::DELAY_MIN * 1000.0,
        LayoutConstants::DELAY_MAX * 1000.0, 0.01);
    delaySlider.setTextValueSuffix(" ms");
    delaySlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    delaySlider.setValue(slot.delayTime * 1000.0f, juce::dontSendNotification);
    delaySlider.onValueChange = [this]
        {
            audioProcessor.setSlotDelay(slotIndex,
                juce::jlimit(LayoutConstants::DELAY_MIN, LayoutConstants::DELAY_MAX,
                    (float)delaySlider.getValue() / 1000.0f));
        };
    delayLabel.setText("Offset", juce::dontSendNotification);
    delayLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(delaySlider);
    addAndMakeVisible(delayLabel);
    lowCutSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    lowCutSlider.setRange(LayoutConstants::FREQ_MIN, 1000.0, 1.0);
    lowCutSlider.setTextValueSuffix(" Hz");
    lowCutSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    lowCutSlider.setValue(slot.lowCutFreq, juce::dontSendNotification);
    lowCutSlider.onValueChange = [this]
        {
            audioProcessor.setSlotLowCut(slotIndex, (float)lowCutSlider.getValue());
        };
    lowCutLabel.setText("LOW CUT", juce::dontSendNotification);
    lowCutLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(lowCutSlider);
    addAndMakeVisible(lowCutLabel);
    highCutSlider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
    highCutSlider.setRange(1000.0, LayoutConstants::FREQ_MAX, 1.0);
    highCutSlider.setTextValueSuffix(" Hz");
    highCutSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 20);
    highCutSlider.setValue(slot.highCutFreq, juce::dontSendNotification);
    highCutSlider.onValueChange = [this]
        {
            audioProcessor.setSlotHighCut(slotIndex, (float)highCutSlider.getValue());
        };
    highCutLabel.setText("HIGH CUT", juce::dontSendNotification);
    highCutLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(highCutSlider);
    addAndMakeVisible(highCutLabel);
    fileLabel.setText("No file loaded", juce::dontSendNotification);
    fileLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(fileLabel);
    updateFileLabel();
    irDropdownLabel.setText("Folder:", juce::dontSendNotification);
    irDropdownLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(irDropdownLabel);
    irDropdown.onChange = [this]
        {
            const int id = irDropdown.getSelectedId();
            if (id > 0)
            {
                auto files = audioProcessor.getIRFilesInGlobalFolder();
                const int idx = id - 1;
                if (juce::isPositiveAndBelow(idx, files.size()))
                {
                    audioProcessor.loadImpulse(slotIndex, files[idx]);
                    updateFileLabel();
                    updateUIFromParameters();
                    repaint();
                }
            }
        };
    addAndMakeVisible(irDropdown);
    refreshIRDropdown();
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
    const auto& file = audioProcessor.getSlot(slotIndex).impulseFile;
    if (file.existsAsFile())
    {
        fileLabel.setText(file.getFileName(), juce::dontSendNotification);
        fileLabel.setTooltip(file.getFullPathName());
        clearButton.setEnabled(true);
    }
    else
    {
        fileLabel.setText("File is not selected", juce::dontSendNotification);
        fileLabel.setTooltip("Click 'Load IR' to select impulse file");
        clearButton.setEnabled(false);
    }
    auto files = audioProcessor.getIRFilesInGlobalFolder();
    prevIRButton.setEnabled(files.size() > 1);
    nextIRButton.setEnabled(files.size() > 1);
}
void SlotComponent::loadImpulse()
{
    fileChooser = std::make_unique<juce::FileChooser>(
        "Select Impulse File",
        audioProcessor.getLastBrowsedDirectory(),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3");
    fileChooser->launchAsync(
        juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file.existsAsFile())
            {
                audioProcessor.setLastBrowsedDirectory(
                    file.getParentDirectory());
                if (audioProcessor.loadImpulse(slotIndex, file))
                {
                    updateFileLabel();
                    updateUIFromParameters();
                    repaint();
                }
            }
            fileChooser.reset();
        });
}
void SlotComponent::clearImpulse()
{
    audioProcessor.clearImpulse(slotIndex);
    irDropdown.setSelectedId(0, juce::dontSendNotification);
    updateFileLabel();
    updateUIFromParameters();
    clearButton.setEnabled(false);
    repaint();
}
void SlotComponent::updateControls()
{
    updateUIFromParameters();
    updateFileLabel();
    repaint();
}
void SlotComponent::changeListenerCallback(juce::ChangeBroadcaster*)
{
    refreshIRDropdown();
    updateFileLabel();
}
void SlotComponent::refreshIRDropdown()
{
    irDropdown.clear(juce::dontSendNotification);
    auto files = audioProcessor.getIRFilesInGlobalFolder();
    for (int i = 0; i < files.size(); ++i)
        irDropdown.addItem(files[i].getFileName(), i + 1);
    irDropdown.setEnabled(files.size() > 0);
}
void SlotComponent::stepIR(int delta)
{
    auto files = audioProcessor.getIRFilesInGlobalFolder();
    if (files.isEmpty()) return;
    const auto& current = audioProcessor.getSlot(slotIndex).impulseFile;
    int currentIdx = -1;
    for (int i = 0; i < files.size(); ++i)
        if (files[i] == current) { currentIdx = i; break; }
    int nextIdx;
    if (currentIdx == -1)
        nextIdx = (delta > 0) ? 0 : files.size() - 1;
    else
        nextIdx = (currentIdx + delta + files.size()) % files.size();
    audioProcessor.loadImpulse(slotIndex, files[nextIdx]);
    updateFileLabel();
    irDropdown.setSelectedId(nextIdx + 1, juce::dontSendNotification);
    repaint();
}
void SlotComponent::showRecentMenu()
{
    auto recents = audioProcessor.getRecentIRs(slotIndex);
    if (recents.isEmpty())
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::InfoIcon, "Recent IRs",
            "No recent files for this slot yet.");
        return;
    }
    juce::PopupMenu menu;
    menu.addSectionHeader("Recent IRs - Slot " + juce::String(slotIndex + 1));
    for (int i = 0; i < recents.size(); ++i)
        menu.addItem(i + 1, recents[i].getFileName());
    menu.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(recentButton),
        [this, recents](int result)
        {
            if (result > 0 && result <= recents.size())
            {
                const auto& file = recents[result - 1];
                if (file.existsAsFile())
                {
                    audioProcessor.loadImpulse(slotIndex, file);
                    updateFileLabel();
                    updateUIFromParameters();
                    repaint();
                }
                else
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon, "Recent IRs",
                        "File no longer exists:\n" + file.getFullPathName());
                }
            }
        });
}
void SlotComponent::updateUIFromParameters()
{
    const auto& slot = audioProcessor.getSlot(slotIndex);
    bypassButton.setToggleState(slot.bypassed, juce::dontSendNotification);
    phaseButton.setToggleState(slot.phaseInverted, juce::dontSendNotification);
    soloButton.setToggleState(audioProcessor.getSoloedSlot() == slotIndex,
        juce::dontSendNotification);
    volumeSlider.setValue(juce::Decibels::gainToDecibels(slot.volume), juce::dontSendNotification);
    delaySlider.setValue(slot.delayTime * 1000.0f, juce::dontSendNotification);
    lowCutSlider.setValue(slot.lowCutFreq, juce::dontSendNotification);
    highCutSlider.setValue(slot.highCutFreq, juce::dontSendNotification);
}
