#include "MissingFilesWindow.h"
MissingFilesWindow::MissingFilesWindow(const juce::StringArray& missingFilesList,
                                       const juce::StringArray& slotNames,
                                       const juce::Array<int>& slotIndices)
{
    setSize(600, 500);
    setOpaque(true);
    for (int i = 0; i < missingFilesList.size(); ++i)
    {
        auto file = juce::File(missingFilesList[i]);
        const int actualIndex = (i < slotIndices.size() ? slotIndices[i] : i);
        auto slotName = i < slotNames.size() ? slotNames[i] : ("Slot " + juce::String(actualIndex + 1));
        missingFiles.add(MissingFileInfo(file, actualIndex, slotName));
    }
    setupComponents();
    updateCurrentFileDisplay();
    updateFileListDisplay();
}
MissingFilesWindow::~MissingFilesWindow()
{
    locateNextButton.removeListener(this);
    skipAllButton.removeListener(this);
}
void MissingFilesWindow::setupComponents()
{
    titleLabel.setText("Missing Impulse Response Files", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(LayoutConstants::TITLE_FONT_SIZE, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    titleLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(titleLabel);
    descriptionLabel.setText("Some impulse response files could not be found. You can locate them or skip all.", juce::dontSendNotification);
    descriptionLabel.setFont(juce::Font(LayoutConstants::LABEL_FONT_SIZE));
    descriptionLabel.setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    descriptionLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(descriptionLabel);
    currentFileLabel.setText("Current File:", juce::dontSendNotification);
    currentFileLabel.setFont(juce::Font(LayoutConstants::HEADER_FONT_SIZE, juce::Font::bold));
    currentFileLabel.setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    addAndMakeVisible(currentFileLabel);
    filePathEditor.setReadOnly(true);
    filePathEditor.setMultiLine(false);
    filePathEditor.setFont(juce::Font(LayoutConstants::LABEL_FONT_SIZE));
    filePathEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff2a2a2a));
    filePathEditor.setColour(juce::TextEditor::textColourId, LayoutConstants::TEXT_COLOR);
    filePathEditor.setColour(juce::TextEditor::highlightColourId, LayoutConstants::ACCENT_COLOR);
    addAndMakeVisible(filePathEditor);
    fileListEditor.setReadOnly(true);
    fileListEditor.setMultiLine(true);
    fileListEditor.setFont(juce::Font(LayoutConstants::SMALL_FONT_SIZE));
    fileListEditor.setColour(juce::TextEditor::backgroundColourId, juce::Colour(0xff2a2a2a));
    fileListEditor.setColour(juce::TextEditor::textColourId, LayoutConstants::TEXT_COLOR);
    addAndMakeVisible(fileListEditor);
    locateNextButton.setButtonText("Locate Next");
    locateNextButton.addListener(this);
    addAndMakeVisible(locateNextButton);
    skipAllButton.setButtonText("Skip All");
    skipAllButton.addListener(this);
    addAndMakeVisible(skipAllButton);
    progressLabel.setText("", juce::dontSendNotification);
    progressLabel.setFont(juce::Font(LayoutConstants::SMALL_FONT_SIZE));
    progressLabel.setColour(juce::Label::textColourId, LayoutConstants::TEXT_COLOR);
    progressLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(progressLabel);
}
void MissingFilesWindow::paint(juce::Graphics& g)
{
    g.fillAll(LayoutConstants::BACKGROUND_COLOR);
    g.setColour(LayoutConstants::SLOT_BORDER_COLOR);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 8.0f, 2.0f);
    auto contentArea = getLocalBounds().reduced(20);
    g.setColour(juce::Colour(0xff2a2a2a));
    g.fillRoundedRectangle(contentArea.toFloat(), 6.0f);
}
void MissingFilesWindow::resized()
{
    auto bounds = getLocalBounds().reduced(20);
    titleLabel.setBounds(bounds.removeFromTop(40));
    bounds.removeFromTop(10);
    descriptionLabel.setBounds(bounds.removeFromTop(30));
    bounds.removeFromTop(20);
    auto currentFileArea = bounds.removeFromTop(80);
    currentFileLabel.setBounds(currentFileArea.removeFromTop(25));
    filePathEditor.setBounds(currentFileArea.removeFromTop(30).reduced(2));
    progressLabel.setBounds(currentFileArea.removeFromTop(20));
    auto buttonRow = bounds.removeFromTop(40);
    locateNextButton.setBounds(buttonRow.removeFromLeft(150).reduced(2));
    auto listArea = bounds.removeFromTop(200);
    fileListEditor.setBounds(listArea.reduced(2));
    auto bottomArea = bounds.removeFromTop(40);
    skipAllButton.setBounds(bottomArea.removeFromRight(150).reduced(2));
}
void MissingFilesWindow::buttonClicked(juce::Button* button)
{
    if (button == &locateNextButton)
    {
        showFileChooserForCurrentFile();
    }
    else if (button == &skipAllButton)
    {
        if (onSkipAll) onSkipAll();
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed();
    }
}
void MissingFilesWindow::updateCurrentFileDisplay()
{
    if (currentFileIndex < missingFiles.size())
    {
        auto& fileInfo = missingFiles.getReference(currentFileIndex);
        filePathEditor.setText(formatFilePath(fileInfo.originalFile));
        updateProgress();
    }
    else
    {
        filePathEditor.setText("All files processed");
        locateNextButton.setEnabled(false);
    }
}
void MissingFilesWindow::updateProgress()
{
    int resolvedCount = 0;
    for (const auto& fileInfo : missingFiles)
        if (fileInfo.isResolved) ++resolvedCount;
    progressLabel.setText("Progress: " + juce::String(resolvedCount) + " / " + juce::String(missingFiles.size()) + " files processed", juce::dontSendNotification);
}
void MissingFilesWindow::showFileChooserForCurrentFile()
{
    if (currentFileIndex >= missingFiles.size())
        return;
    auto& fileInfo = missingFiles.getReference(currentFileIndex);
    fileChooser = std::make_unique<juce::FileChooser>(
        "Locate file for " + fileInfo.slotName + ": " + fileInfo.originalFile.getFileName(),
        fileInfo.originalFile.getParentDirectory(),
        "*.wav;*.aif;*.aiff;*.mp3;*.flac",
        true);
    int fileSlotIndex = fileInfo.slotIndex;
    int fileItemIndex = currentFileIndex;
    fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, fileSlotIndex, fileItemIndex](const juce::FileChooser& chooser)
        {
            auto result = chooser.getResult();
            if (result.existsAsFile())
            {
                if (fileItemIndex >= 0 && fileItemIndex < missingFiles.size())
                    missingFiles.getReference(fileItemIndex).isResolved = true;
                if (onLocateNext) onLocateNext(fileSlotIndex, result);
                updateFileListDisplay();
                moveToNextFile();
            }
            fileChooser.reset();
        });
}
void MissingFilesWindow::moveToNextFile()
{
    for (int i = currentFileIndex + 1; i < missingFiles.size(); ++i)
    {
        if (!missingFiles[i].isResolved)
        {
            currentFileIndex = i;
            updateCurrentFileDisplay();
            return;
        }
    }
    if (areAllFilesProcessed())
    {
        if (onSkipAll) onSkipAll();
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>()) w->closeButtonPressed();
    }
    else
    {
        currentFileIndex++;
        updateCurrentFileDisplay();
    }
}
bool MissingFilesWindow::areAllFilesProcessed() const
{
    for (const auto& fileInfo : missingFiles)
        if (!fileInfo.isResolved) return false;
    return true;
}
void MissingFilesWindow::updateFileListDisplay()
{
    juce::String listText;
    for (int i = 0; i < missingFiles.size(); ++i)
    {
        const auto& fileInfo = missingFiles[i];
        auto status = fileInfo.isResolved ? "[RESOLVED]" : "[MISSING]";
        auto slotInfo = " (" + fileInfo.slotName + ")";
        listText += juce::String(status) + " " + fileInfo.originalFile.getFileName() + slotInfo + "\n";
        listText += "    Path: " + fileInfo.originalFile.getFullPathName() + "\n\n";
    }
    fileListEditor.setText(listText);
}
juce::String MissingFilesWindow::formatFilePath(const juce::File& file)
{
    return file.getFileName() + "\n" + file.getFullPathName();
}
